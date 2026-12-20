#include "SceneRenderer.h"
#include <algorithm>
#include <stdexcept>
#include <utility>

SceneRenderer::SceneRenderer(std::unique_ptr<IScene> selected, const std::filesystem::path& track,
                             const SceneControls& controls)
    : scene(std::move(selected)) {
    if (!scene) throw std::invalid_argument("A scene is required.");
    if (!track.empty()) scene->loadTrack(track);
    reset(controls);
}

void SceneRenderer::reset(const SceneControls& controls) {
    lastSample = -1;
    analysisSample = 0;
    analyzer.reset(controls.kickSensitivity);
    frameFeatures = {};
    look = controls.light;
    lighting.reset();
    elapsedSinceDraw = 0;
    scene->reset(controls);
}

void SceneRenderer::advance(AudioView audio, int64_t now, const SceneControls& controls, Mode mode) {
    if (!audio.valid()) return;
    now = std::clamp<int64_t>(now, 0, audio.frames - 1);
    if (now < lastSample) reset(controls);
    if (lastSample < 0) {
        lastSample = 0;
        analyzer.prime(audio);
    }

    const float elapsed = float(now - lastSample) / audio.rate;
    // Anchor analysis to the PCM timeline. A change of FPS must not move the
    // onset detector's windows, or it can change every subsequent impulse.
    const int64_t hop = std::clamp(audio.rate / 240, 1, AudioAnalyzer::Hop);
    if (mode == Mode::Preview && now - analysisSample > 12 * AudioAnalyzer::Hop && !scene->needsEveryHop())
        analysisSample = (now / hop - 12) * hop;
    while (analysisSample + hop <= now) {
        analysisSample += hop;
        const float dt = float(hop) / audio.rate;
        analyzer.advance(audio, analysisSample, dt);
        scene->update({analyzer.features(), controls, dt, float(analysisSample) / audio.rate,
                       float(audio.frames - analysisSample) / audio.rate, false, analysisSample, audio.rate});
    }
    // At non-integral frame boundaries, analyze the exact frame sample on a
    // copy. This read-only measurement cannot retrigger a simulated event.
    if (now != analysisSample) {
        auto sampleAnalyzer = analyzer;
        sampleAnalyzer.advance(audio, now, float(now - analysisSample) / audio.rate);
        frameFeatures = sampleAnalyzer.features();
    } else {
        frameFeatures = analyzer.features();
    }
    lastSample = now;
    look = controls.light;
    elapsedSinceDraw += elapsed;
    scene->endFrame({frameFeatures, controls, elapsed, float(now) / audio.rate,
                     float(audio.frames - now) / audio.rate, false, now, audio.rate});
}

void SceneRenderer::idle(float dt, const SceneControls& controls) {
    analyzer.idle(dt);
    frameFeatures = analyzer.features();
    elapsedSinceDraw += dt;
    look = controls.light;
    const SceneStep idleStep{analyzer.features(), controls, dt, 0, 0, true};
    scene->update(idleStep);
    scene->endFrame(idleStep);
}

void SceneRenderer::draw(int width, int height) {
    if (width <= 0 || height <= 0) return;
    lighting.begin(width, height);
    scene->draw(width, height);
    lighting.finish(look, elapsedSinceDraw);
    elapsedSinceDraw = 0;
}
