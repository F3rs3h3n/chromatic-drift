#include "ofApp.h"
#include "ofMediaFoundationSoundPlayer.h"
#include <algorithm>
#include <iostream>
#include <commdlg.h>

namespace fs = std::filesystem;
std::atomic_bool ofApp::cancelRequested{false};

namespace {
// Keep paths wide all the way through the Windows dialogs and FFmpeg.
fs::path chooseFile(const fs::path& source = {}) {
    const bool save = !source.empty();
    std::vector<wchar_t> name(32768, 0);
    if (save) {
        const auto proposed = source.stem().wstring() + L".mp4";
        std::copy(proposed.begin(), proposed.end(), name.begin());
    }
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = WindowFromDC(wglGetCurrentDC());
    dialog.lpstrFile = name.data();
    dialog.nMaxFile = static_cast<DWORD>(name.size());
    dialog.lpstrFilter = save ? L"MP4 Video\0*.mp4\0" : L"WAV Audio\0*.wav\0";
    dialog.lpstrDefExt = save ? L"mp4" : L"wav";
    dialog.lpstrTitle = save ? L"Export MP4 (choose a new file)" : L"Open WAV";
    dialog.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_EXPLORER | OFN_HIDEREADONLY;
    if (!save) dialog.Flags |= OFN_FILEMUSTEXIST;
    if (save ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog)) return name.data();
    return {};
}
}

// Keep OF's playback controls and XAudio2 clock. Supply PCM directly because
// OF's fixed-size WAVEFORMATEX cannot hold a WAVE_FORMAT_EXTENSIBLE header.
class ofApp::PcmPlayer final : public ofMediaFoundationSoundPlayer {
    uint64_t origin = 0;
public:
    bool load(const fs::path& path, bool stream = false) override {
        if (stream) return ofMediaFoundationSoundPlayer::load(path, true);
        unload();
        AudioView pcm;
        try {
            pcm = readPcmWave(path, mBuffer);
        } catch (const std::runtime_error&) {
            // Retain the platform decoder for other supported WAV codecs.
            return ofMediaFoundationSoundPlayer::load(path);
        }
        mWaveFormatEx = {WAVE_FORMAT_PCM, WORD(pcm.channels), DWORD(pcm.rate),
            DWORD(pcm.rate * pcm.stride), WORD(pcm.stride), WORD(8 * pcm.bytes), 0};
        IXAudio2SourceVoice* voice = nullptr;
        if (!sXAudio2 || mBuffer.size() > XAUDIO2_MAX_BUFFER_BYTES ||
            FAILED(sXAudio2->CreateSourceVoice(&voice, &mWaveFormatEx))) {
            unload();
            return false;
        }
        mVoice.reset(voice);
        mNumChannels = mWaveFormatEx.nChannels;
        mSampleRate = mWaveFormatEx.nSamplesPerSec;
        mBytesPerSample = static_cast<unsigned char>(pcm.bytes);
        mTotalNumFrames = pcm.frames;
        mDurationSeconds = double(pcm.frames) / pcm.rate;
        mDurationMS = static_cast<unsigned int>(mDurationSeconds * 1000.0);
        mNumSamplesStored = 0;
        mBCanSeek = mBLoaded = true;
        return true;
    }

    int64_t position() const {
        XAUDIO2_VOICE_STATE state{};
        if (mVoice) mVoice->GetState(&state);
        return state.SamplesPlayed >= origin ? state.SamplesPlayed - origin : 0;
    }

    void play() override {
        XAUDIO2_VOICE_STATE state{};
        if (mVoice) mVoice->GetState(&state);
        origin = state.SamplesPlayed;
        ofMediaFoundationSoundPlayer::play();
    }

    AudioView audio() const {
        const int stride = mWaveFormatEx.nBlockAlign;
        if (!stride) return {};
        return {mBuffer.data(), int64_t(mBuffer.size() / stride), int(mWaveFormatEx.nSamplesPerSec),
            mWaveFormatEx.nChannels, stride, mWaveFormatEx.wBitsPerSample / 8};
    }

    float getPosition() const override {
        const auto frames = audio().frames;
        return frames ? static_cast<float>(position()) / frames : 0.0f;
    }
};

ofApp::ofApp(ExportSettings options) : settings(std::move(options)), batch(!settings.input.empty()) {}

void ofApp::setup() {
    ofSetWindowTitle("Chromatic Drift");
    ofEnableAntiAliasing();
    if (batch) {
        beginExport();
        return;
    }
    ofSetFrameRate(60);
    ofSetVerticalSync(true);
    player = std::make_shared<PcmPlayer>();
    preview.reset(1.0f, ofRandom(100.0f));
    hudShade.setMode(OF_PRIMITIVE_TRIANGLE_STRIP);
    for (float y : {0.0f, 46.0f, 104.0f}) {
        for (float x : {0.0f, 1.0f}) {
            hudShade.addVertex({x, y, 0});
            hudShade.addColor({0.02f, 0.028f, 0.047f, y > 46.0f ? 0.0f : 0.78f});
        }
    }
}

void ofApp::loadAudio(const fs::path& path) {
    if (ofToLower(path.extension().string()) != ".wav") {
        status = "Please select a WAV file.";
        return;
    }
    player->stop();
    player->unload();
    paused = false;
    preview.loadTimeline(path);
    preview.reset(intensitySteps * 0.1f, settings.seed);
    if (!player->load(path)) {
        fileName.clear();
        settings.input.clear();
        status = "Could not load WAV. Check the format and path.";
        return;
    }
    settings.input = fs::absolute(path);
    fileName = ofPathToString(path.filename());
    player->setVolume(0.7f);
    player->setLoop(true);
    player->play();
    status = "Playing";
}

void ofApp::beginExport() {
    if (!batch) {
        if (!player->isLoaded()) {
            status = "Open a WAV before exporting.";
            return;
        }
        settings.output = chooseFile(settings.input);
        if (settings.output.empty()) return;
        settings.intensity = intensitySteps * 0.1f;
        if (!paused) player->setPaused(true);
    }
    try {
        job = std::make_unique<OfflineExport>(settings);
        job->start();
        ofSetVerticalSync(false);
        ofSetFrameRate(0);
    } catch (const std::exception& error) {
        endExport(error.what(), 1);
    }
}

void ofApp::endExport(const std::string& message, int result) {
    job.reset();
    cancelRequested = false;
    status = message;
    std::cout << message << std::endl;
    if (batch) {
        ofExit(result);
        return;
    }
    ofSetFrameRate(60);
    ofSetVerticalSync(true);
    if (!paused) player->setPaused(false);
    if (result == 1) showHud = true;
}

void ofApp::update() {
    if (job) {
        try {
            if (cancelRequested) endExport("Export cancelled.", 2);
            else if (job->tick()) endExport("100%  MP4 saved.", 0);
        } catch (const std::exception& error) {
            endExport(error.what(), 1);
        }
        return;
    }
    if (batch) return;
    ofSoundUpdate();
    const float target = intensitySteps * 0.1f;
    if (player->isLoaded() && !paused && player->isPlaying()) {
        preview.advance(player->audio(), player->position(), target, true);
    } else {
        preview.idle(ofClamp(ofGetLastFrameTime(), 0.0f, 0.05f), target);
    }
}

void ofApp::draw() {
    if (batch) return;
    if (job) {
        job->drawProgress(ofGetWidth(), ofGetHeight());
        return;
    }
    preview.draw(ofGetWidth(), ofGetHeight());
    if (showHud) drawHud();
}

void ofApp::exit() {
    job.reset();
}

void ofApp::drawHud() {
    const auto& energy = preview.bands();
    ofEnableAlphaBlending();
    ofPushMatrix();
    ofScale(static_cast<float>(ofGetWidth()), 1.0f);
    hudShade.draw();
    ofTranslate(0, ofGetHeight());
    ofScale(1.0f, -1.0f);
    hudShade.draw();
    ofPopMatrix();
    ofSetColor(220, 229, 243);
    ofDrawBitmapString("CHROMATIC DRIFT", 22, 28);
    ofSetColor(155, 170, 190);
    ofDrawBitmapString(fileName.empty() ? status : fileName + "  |  " + status,
                       22, 48);
    ofDrawBitmapString("O: Open WAV   SPACE: Pause   R: Restart   F: Fullscreen   H: HUD   +/-: Intensity",
                       22, ofGetHeight() - 24);

    ofSetColor(192, 211, 230);
    ofDrawBitmapString("INTENSITY " + ofToString(intensitySteps * 0.1f, 1) + "x",
                       ofGetWidth() - 140, 28);
    for (int i = 0; i < 4; ++i) {
        const float x = ofGetWidth() - 140.0f + i * 31.0f;
        ofSetColor(45, 54, 75);
        ofDrawRectangle(x, 43, 25, 3);
        ofSetColor(140, 214, 247);
        ofDrawRectangle(x, 43, 25 * energy[i], 3);
    }

    const auto trails = settings.trailSeconds > 0 ? ofToString(settings.trailSeconds, 2) + "s" : "off";
    ofDrawBitmapString("E: Export MP4   S: Size   T: FPS     " + settings.format()
        + "     V: Trails " + trails, 22, 68);
    if (player->isLoaded()) {
        const float barWidth = std::max(1.0f, ofGetWidth() - 44.0f);
        const float y = ofGetHeight() - 47.0f;
        ofSetColor(52, 61, 76);
        ofDrawRectangle(22, y, barWidth, 3);
        ofSetColor(135, 210, 255);
        ofDrawRectangle(22, y,
            barWidth * ofClamp(player->getPosition(), 0.0f, 1.0f), 3);
    }
    ofDisableAlphaBlending();
}

void ofApp::dragEvent(ofDragInfo dragInfo) {
    if (!job && !dragInfo.files.empty()) {
        loadAudio(std::filesystem::path(dragInfo.files.front()));
    }
}

void ofApp::keyPressed(int key) {
    if (job) {
        if (key == 'c' || key == 'C') cancelRequested = true;
        return;
    }
    switch (key) {
        case 'e': case 'E':
            beginExport();
            break;
        case 'v': case 'V':
            settings.trailSeconds = settings.trailSeconds == 0 ? 0.30f :
                settings.trailSeconds < 0.5f ? 0.65f : settings.trailSeconds < 1.0f ? 1.0f : 0.0f;
            preview.setTrailDuration(settings.trailSeconds);
            break;
        case 's': case 'S':
            settings.width = settings.width == 3840 ? 1280 : settings.width == 1280 ? 1920 :
                settings.width == 1920 ? 2560 : 3840;
            settings.height = settings.width * 9 / 16;
            break;
        case 't': case 'T': {
            constexpr int rates[] = {60, 24, 25, 30, 50, 60};
            for (int i = 0; i < 5; ++i) {
                if (settings.fps == rates[i]) {
                    settings.fps = rates[i + 1];
                    break;
                }
            }
            break;
        }
        case 'o': case 'O': {
            const auto path = chooseFile();
            if (!path.empty()) loadAudio(path);
            break;
        }
        case ' ':
            if (player->isLoaded()) {
                paused = !paused;
                player->setPaused(paused);
                status = paused ? "Paused" : "Playing";
            }
            break;
        case 'r': case 'R':
            if (player->isLoaded()) {
                player->stop();
                preview.reset(intensitySteps * 0.1f, settings.seed);
                player->play();
                paused = false;
                status = "Playing";
            }
            break;
        case '+': case '=':
            intensitySteps = std::min(20, intensitySteps + 1);
            break;
        case '-': case '_':
            intensitySteps = std::max(2, intensitySteps - 1);
            break;
        case 'f': case 'F':
            ofToggleFullscreen();
            break;
        case 'h': case 'H':
            showHud = !showHud;
            break;
    }
}
