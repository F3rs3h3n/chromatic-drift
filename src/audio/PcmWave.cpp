#include "PcmWave.h"
#include <fstream>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;

bool AudioView::valid() const {
    return data && frames > 0 && rate > 0 && channels > 0 &&
        bytes >= 1 && bytes <= 4 && stride >= channels * bytes;
}

AudioView PcmWave::view() const {
    return {samples.data(), stride ? int64_t(samples.size() / stride) : 0,
        rate, channels, stride, bytes};
}

// The file can contain BWF metadata, padding and other chunks before the PCM.
// Never derive duration from the byte size of the complete RIFF container.
PcmWave readPcmWave(const fs::path& path) {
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
    PcmWave pcm;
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
    pcm.samples.resize(static_cast<size_t>(dataBytes));
    file.seekg(dataOffset);
    file.read(reinterpret_cast<char*>(pcm.samples.data()), dataBytes);
    if (!file) throw std::runtime_error("Cannot read WAV sample data.");
    return pcm;
}
