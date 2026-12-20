#include "OfflineExport.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <windows.h>

namespace fs = std::filesystem;
using namespace std::chrono_literals;

// The file can contain BWF metadata, padding and other chunks before the PCM.
// Never derive duration from the byte size of the complete RIFF container.
AudioView readPcmWave(const fs::path& path, std::vector<uint8_t>& samples) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Cannot open WAV.");
    const auto length = fs::file_size(path);
    auto u16 = [&]() {
        uint16_t n = 0;
        file.read(reinterpret_cast<char*>(&n), 2);
        return n;
    };
    auto u32 = [&]() {
        uint32_t n = 0;
        file.read(reinterpret_cast<char*>(&n), 4);
        return n;
    };
    auto tag = [&]() {
        char id[4]{};
        file.read(id, 4);
        return std::string(id, 4);
    };

    if (tag() != "RIFF") throw std::runtime_error("Expected a RIFF WAV file.");
    const uint64_t end = uint64_t(u32()) + 8;
    if (tag() != "WAVE" || end > length) throw std::runtime_error("Invalid WAV header.");
    AudioView pcm;
    uint64_t dataOffset = 0, dataBytes = 0;
    uint16_t format = 0;
    for (uint64_t pos = 12; pos + 8 <= end; ) {
        file.seekg(pos);
        const std::string id = tag();
        const uint32_t size = u32();
        pos += 8;
        if (!file || pos + size > end) throw std::runtime_error("Truncated WAV chunk.");
        if (id == "fmt " && size >= 16) {
            format = u16();
            pcm.channels = u16();
            pcm.rate = u32();
            u32(); // average bytes per second
            pcm.stride = u16();
            const int bits = u16();
            if (bits % 8 == 0) pcm.bytes = bits / 8;
            if (format == 0xfffe && size >= 40) {
                file.seekg(pos + 24);
                if (u32() == 1) format = 1; // WAVE_FORMAT_EXTENSIBLE / PCM
            }
        } else if (id == "data" && !dataOffset) {
            dataOffset = pos;
            dataBytes = size;
        }
        pos += size + (size & 1u);
    }
    if (format != 1 || pcm.channels < 1 || pcm.channels > 8 ||
        pcm.rate < 8000 || pcm.rate > 192000 || pcm.bytes < 1 || pcm.bytes > 4 ||
        pcm.stride != pcm.bytes * pcm.channels || !dataBytes || dataBytes % pcm.stride) {
        throw std::runtime_error("Export requires uncompressed integer PCM WAV.");
    }
    samples.resize(static_cast<size_t>(dataBytes));
    file.seekg(dataOffset);
    file.read(reinterpret_cast<char*>(samples.data()), dataBytes);
    if (!file) throw std::runtime_error("Cannot read WAV sample data.");
    pcm.data = samples.data();
    pcm.frames = dataBytes / pcm.stride;
    return pcm;
}

namespace {
void closeHandle(HANDLE& handle) {
    if (handle && handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
    handle = nullptr;
}

std::wstring quoted(const fs::path& path) {
    // Paths are regular Windows file names, passed directly to CreateProcessW.
    if (path.native().find(L'"') != std::wstring::npos) throw std::runtime_error("Invalid path.");
    return L"\"" + path.native() + L"\"";
}

std::wstring ffmpegPath() {
    std::wstring path(32768, L'\0');
    const DWORD size = SearchPathW(nullptr, L"ffmpeg.exe", nullptr, DWORD(path.size()), path.data(), nullptr);
    if (!size || size >= path.size()) throw std::runtime_error("Install FFmpeg or place ffmpeg.exe in bin.");
    path.resize(size);
    return path;
}

HANDLE launch(const std::wstring& exe, const std::wstring& args, HANDLE input, HANDLE log) {
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = input;
    si.hStdOutput = si.hStdError = log;
    PROCESS_INFORMATION process{};
    std::wstring command = L"\"" + exe + L"\" " + args;
    if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                        nullptr, nullptr, &si, &process)) {
        throw std::runtime_error("Cannot start FFmpeg.");
    }
    CloseHandle(process.hThread);
    return process.hProcess;
}

bool supportsNvenc(const std::wstring& exe, const std::wstring& size) {
    SECURITY_ATTRIBUTES inherit{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE nullFile = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, nullptr);
    if (nullFile == INVALID_HANDLE_VALUE) return false;
    HANDLE proc = nullptr;
    try {
        proc = launch(exe, L"-v error -f lavfi -i color=s=" + size +
            L":r=1 -frames:v 1 -c:v h264_nvenc -preset p4 -f null NUL", nullFile, nullFile);
    } catch (...) {
        closeHandle(nullFile);
        throw;
    }
    closeHandle(nullFile);
    if (WaitForSingleObject(proc, 5000) != WAIT_OBJECT_0) TerminateProcess(proc, 1);
    DWORD result = 1;
    GetExitCodeProcess(proc, &result);
    closeHandle(proc);
    return result == 0;
}
}

std::string ExportSettings::format() const {
    return std::to_string(width) + "x" + std::to_string(height) + "  " + std::to_string(fps) + " fps";
}

class OfflineExport::Encoder {
    HANDLE process = nullptr, input = nullptr;
    fs::path temporary, logPath;
    bool keepLog = false;
public:
    ~Encoder() {
        stop();
        closeHandle(input);
        closeHandle(process);
        std::error_code ec;
        if (!temporary.empty()) fs::remove(temporary, ec);
        if (!keepLog && !logPath.empty()) fs::remove(logPath, ec);
    }

    void start(const ExportSettings& s) {
        const auto exe = ffmpegPath();
        const auto size = std::to_wstring(s.width) + L"x" + std::to_wstring(s.height);
        const bool gpu = !s.cpu && supportsNvenc(exe, size);
        const std::wstring codec = gpu ?
            L" -c:v h264_nvenc -preset p4 -tune hq -rc vbr -cq 16 -b:v 0" :
            L" -c:v libx264 -preset veryfast -crf 16";

        fs::path part = s.output;
        part += L"." + std::to_wstring(GetCurrentProcessId()) + L".partial";
        if (fs::exists(part)) throw std::runtime_error("Temporary output already exists.");
        const fs::path logName = part.wstring() + L".log";
        const std::wstring args = L"-hide_banner -loglevel error -nostdin -n -filter_threads 4"
            L" -f rawvideo -pixel_format rgba -video_size " + size + L" -framerate " +
            std::to_wstring(s.fps) + L" -i pipe:0 -i " + quoted(s.input) +
            L" -map 0:v:0 -map 1:a:0 -map_metadata -1" + codec +
            L" -vf scale=out_color_matrix=bt709:out_range=tv -pix_fmt yuv420p"
            L" -colorspace bt709 -color_primaries bt709 -color_trc bt709"
            L" -c:a alac -movflags +faststart -f mp4 " + quoted(part);

        SECURITY_ATTRIBUTES inherit{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
        HANDLE readEnd = nullptr;
        if (!CreatePipe(&readEnd, &input, &inherit, 1024 * 1024) ||
            !SetHandleInformation(input, HANDLE_FLAG_INHERIT, 0)) {
            closeHandle(readEnd);
            throw std::runtime_error("Cannot create FFmpeg pipe.");
        }
        HANDLE log = CreateFileW(logName.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                                  &inherit, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (log == INVALID_HANDLE_VALUE) {
            closeHandle(readEnd);
            throw std::runtime_error("Cannot write to the output directory.");
        }
        logPath = logName;
        try {
            process = launch(exe, args, readEnd, log);
        } catch (...) {
            closeHandle(readEnd);
            closeHandle(log);
            throw;
        }
        closeHandle(readEnd);
        closeHandle(log);
        temporary = part;
        std::cout << "Encoder: " << (gpu ? "h264_nvenc" : "libx264") << " + ALAC" << std::endl;
    }

    bool write(const ofPixels& pixels) const {
        const auto* data = pixels.getData();
        size_t remaining = pixels.size();
        while (remaining) {
            DWORD written = 0;
            if (!WriteFile(input, data, static_cast<DWORD>(remaining), &written, nullptr) || !written)
                return false;
            remaining -= written;
            data += written;
        }
        return true;
    }

    void stop() {
        if (process && WaitForSingleObject(process, 0) == WAIT_TIMEOUT) {
            TerminateProcess(process, 1);
            WaitForSingleObject(process, 5000);
        }
    }

    void fail() {
        keepLog = true;
        std::cerr << "FFmpeg log: " << logPath << std::endl;
        throw std::runtime_error("FFmpeg failed. Check the .partial.log beside the output.");
    }

    bool finish(const fs::path& output) {
        closeHandle(input); // EOF flushes delayed video/audio and the MP4 index.
        if (WaitForSingleObject(process, 5) == WAIT_TIMEOUT) return false;
        DWORD code = 1;
        if (!GetExitCodeProcess(process, &code) || code != 0 || !fs::exists(temporary) ||
            fs::file_size(temporary) == 0) fail();
        if (!MoveFileW(temporary.c_str(), output.c_str()))
            throw std::runtime_error("Cannot publish MP4. Check the output file name.");
        temporary.clear();
        return true;
    }
};

OfflineExport::OfflineExport(ExportSettings settings)
    : config(std::move(settings)), encoder(std::make_unique<Encoder>()) {}

OfflineExport::~OfflineExport() {
    // Closing the reader first also wakes a worker blocked in WriteFile.
    encoder->stop();
    if (writing.valid()) writing.wait();
}

void OfflineExport::start() {
    if (config.width < 64 || config.height < 64 || config.width > 8192 || config.height > 8192 ||
        config.width % 2 || config.height % 2 || config.fps < 1 || config.fps > 240)
        throw std::runtime_error("Use even dimensions (64-8192) and 1-240 fps.");
    if (ofToLower(config.output.extension().string()) != ".mp4" ||
        ofToLower(config.input.extension().string()) != ".wav")
        throw std::runtime_error("Select a WAV input and an MP4 output.");
    if (fs::exists(config.output)) throw std::runtime_error("Output exists. Choose another name.");

    audio = readPcmWave(config.input, samples);
    total = (audio.frames * config.fps + audio.rate - 1) / audio.rate;
    scene.loadTimeline(config.input);
    scene.setTrailDuration(config.trailSeconds);
    scene.reset(config.intensity, config.seed);
    ofFboSettings fbo;
    fbo.width = config.width;
    fbo.height = config.height;
    fbo.internalformat = GL_RGBA8;
    fbo.useDepth = fbo.useStencil = false;
    fbo.numSamples = 4;
    target.allocate(fbo);
    if (!target.isAllocated()) throw std::runtime_error("Could not allocate the output framebuffer.");
    fs::create_directories(config.output.parent_path());
    encoder->start(config);
    std::cout << config.format() << " | " << audio.frames << " samples @ " << audio.rate
              << " Hz | " << total << " frames" << std::endl;
}

void OfflineExport::renderFrame() {
    // t = frame / fps. Always convert the absolute frame index, never sum
    // rounded samples per frame. This also handles e.g. 44.1 kHz at 24 fps.
    const int64_t center = frame * audio.rate / config.fps;
    scene.advance(audio, center, config.intensity, false);
    target.begin();
    scene.draw(config.width, config.height);
    target.end();
    auto& rgba = pixels[frame % 2];
    target.readToPixels(rgba);
    if (rgba.size() != size_t(config.width) * config.height * 4)
        throw std::runtime_error("Unexpected framebuffer readback format.");
    prepared = true;
}

bool OfflineExport::tick() {
    if (!prepared && frame < total) renderFrame();
    if (writing.valid()) {
        if (writing.wait_for(2ms) != std::future_status::ready) return false;
        if (!writing.get()) encoder->fail();
    }
    if (frame == total) {
        closing = true;
        return encoder->finish(config.output);
    }
    const int index = int(frame % 2);
    writing = std::async(std::launch::async, [this, index] { return encoder->write(pixels[index]); });
    ++frame;
    prepared = false;
    if (frame == 1 || frame % (config.fps * 5) == 0 || frame == total) {
        std::cout << progress() << "%  " << frame << "/" << total
                  << "  intensity=" << scene.drive() << std::endl;
    }
    return false;
}

int OfflineExport::progress() const {
    return total ? int(std::min<int64_t>(99, frame * 100 / total)) : 0;
}

void OfflineExport::drawProgress(int width, int height) {
    ofBackground(5, 7, 12);
    const float scale = std::min(float(width) / config.width, float(height) / config.height);
    const float w = config.width * scale, h = config.height * scale;
    ofSetColor(255);
    if (frame > 0) target.draw((width - w) / 2, (height - h) / 2, w, h);
    ofSetColor(6, 10, 19);
    ofDrawRectangle(0, height - 68, width, 68);
    ofSetColor(185, 219, 245);
    const std::string text = closing ? "Finalizing MP4" :
        "Export  " + std::to_string(progress()) + "%   " + std::to_string(frame) + " / " + std::to_string(total);
    ofDrawBitmapString(text + "    " + config.format() + "     C: Cancel", 22, height - 38);
    ofSetColor(45, 56, 76);
    ofDrawRectangle(22, height - 23, width - 44, 3);
    ofSetColor(82, 225, 189);
    ofDrawRectangle(22, height - 23, (width - 44) * float(frame) / total, 3);
}
