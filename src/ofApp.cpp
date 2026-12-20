#include "ofApp.h"
#include "audio/PcmPlayer.h"
#include "common/Settings.h"
#include "scenes/Ofw-2026-0004/Marbling.h"
#include "scenes/Ofw-2026-0007/Fireflies.h"
#include "scenes/Ofw-2026-0010/Ribbons.h"
#include <algorithm>
#include <iostream>
#include <fstream>
#include <commdlg.h>

namespace fs = std::filesystem;
std::atomic_bool ofApp::cancelRequested{false};

namespace {
bool isMarbling(const fs::path& track) {
    return _wcsicmp(track.stem().c_str(), L"Ofw-2026-0004") == 0;
}

bool isFireflies(const fs::path& track) {
    return track.stem() == L"Ofw-2026-0007";
}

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

ofApp::ofApp(ExportSettings options) : settings(std::move(options)), batch(!settings.input.empty()) {}

// Both entry points select a fresh instance here. Track-specific choices
// and scene constructor parameters belong in this function.
std::unique_ptr<IScene> ofApp::createScene(const fs::path& track) const {
    if (isMarbling(track)) return std::make_unique<Marbling>();
    if (isFireflies(track)) return std::make_unique<Fireflies>();
    return std::make_unique<Ribbons>(preset);
}

void ofApp::swapLighting(const fs::path& track) {
    // Stow or restore a scene's V setting, keeping Ribbons as the default.
    auto& light = settings.controls.light;
    if (isFireflies(track)) std::swap(light, alternateLight);
    if (isMarbling(track)) std::swap(light, marblingLight);
}

void ofApp::setup() {
    ofSetWindowTitle("Chromatic Drift");
    ofEnableAntiAliasing();
    std::ifstream config(ofFilePath::getCurrentExeDirFS() / "data/ribbons.json");
    if (config) {
        try { config >> preset; }
        catch (const std::exception& e) {
            ofLogWarning("Preset") << e.what();
            preset = ofJson::object();
        }
    }
    auto& c = settings.controls;
    c.intensity = readSetting(preset, "globalIntensity", c.intensity, 0.2f, 2.0f);
    intensitySteps = int(std::round(10 * c.intensity));
    c.intensity = intensitySteps * 0.1f;
    c.kickSensitivity = readSetting(preset, "kickSensitivity", c.kickSensitivity, 0.25f, 4);
    c.light.bloomStrength = readSetting(preset, "bloomStrength", c.light.bloomStrength, 0, 4);
    c.light.bloomRadius = readSetting(preset, "bloomRadius", c.light.bloomRadius, 0.25f, 3);
    c.light.exposure = readSetting(preset, "exposure", c.light.exposure, 0.1f, 4);
    c.light.trailSeconds = readSetting(preset, "trailDuration", c.light.trailSeconds, 0, 3);
    swapLighting(settings.input);
    if (batch) {
        beginExport();
        return;
    }
    ofSetFrameRate(60);
    ofSetVerticalSync(true);
    player = std::make_shared<PcmPlayer>();
    preview = std::make_unique<SceneRenderer>(createScene({}), fs::path{}, settings.controls);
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
    const auto track = fs::absolute(path);
    swapLighting(settings.input);
    if (!player->load(path)) {
        preview = std::make_unique<SceneRenderer>(createScene({}), fs::path{}, settings.controls);
        fileName.clear();
        settings.input.clear();
        status = "Could not load WAV. Check the format and path.";
        return;
    }
    swapLighting(track);
    settings.input = track;
    preview = std::make_unique<SceneRenderer>(createScene(track), track, settings.controls);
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
        if (!paused) player->setPaused(true);
    }
    try {
        job = std::make_unique<OfflineExport>(settings, createScene(settings.input));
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
    if (player->isLoaded() && !paused && player->isPlaying()) {
        preview->advance(player->audio(), player->position(), settings.controls,
                         SceneRenderer::Mode::Preview);
    } else if (!paused || (!isFireflies(settings.input) && !isMarbling(settings.input))) {
        preview->idle(ofClamp(ofGetLastFrameTime(), 0.0f, 0.05f), settings.controls);
    }
}

void ofApp::draw() {
    if (batch) return;
    if (job) {
        job->drawProgress(ofGetWidth(), ofGetHeight());
        return;
    }
    preview->draw(ofGetWidth(), ofGetHeight());
    if (showHud) drawHud();
}

void ofApp::exit() {
    job.reset();
}

void ofApp::drawHud() {
    const auto& energy = preview->features().energy;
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
    ofDrawBitmapString("INTENSITY " + ofToString(settings.controls.intensity, 1) + "x",
                       ofGetWidth() - 140, 28);
    for (int i = 0; i < 4; ++i) {
        const float x = ofGetWidth() - 140.0f + i * 31.0f;
        ofSetColor(45, 54, 75);
        ofDrawRectangle(x, 43, 25, 3);
        ofSetColor(140, 214, 247);
        ofDrawRectangle(x, 43, 25 * energy[i], 3);
    }

    const auto duration = settings.controls.light.trailSeconds;
    const auto trails = duration > 0 ? ofToString(duration, 2) + "s" : "off";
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
        case 'v': case 'V': {
            auto& duration = settings.controls.light.trailSeconds;
            duration = duration == 0 ? 0.30f : duration < 0.5f ? 0.65f : duration < 1.0f ? 1.0f : 0.0f;
            break;
        }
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
                preview->reset(settings.controls);
                player->play();
                paused = false;
                status = "Playing";
            }
            break;
        case '+': case '=':
            intensitySteps = std::min(20, intensitySteps + 1);
            settings.controls.intensity = intensitySteps * 0.1f;
            break;
        case '-': case '_':
            intensitySteps = std::max(2, intensitySteps - 1);
            settings.controls.intensity = intensitySteps * 0.1f;
            break;
        case 'f': case 'F':
            ofToggleFullscreen();
            break;
        case 'h': case 'H':
            showHud = !showHud;
            break;
    }
}
