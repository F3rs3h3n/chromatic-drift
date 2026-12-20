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
    analyzer.reset();
    scene->reset(controls);
}

void SceneRenderer::advance(AudioView audio, int64_t now, const SceneControls& controls, Mode mode) {
    constexpr int Hop = AudioAnalyzer::Hop;
    if (!audio.valid()) return;
    now = std::clamp<int64_t>(now, 0, audio.frames - 1);
    if (now < lastSample) reset(controls);
    if (lastSample < 0) {
        lastSample = 0;
        analyzer.prime(audio);
    }
    const auto stepAt = [&](int64_t sample, float dt) -> SceneStep {
        return {analyzer.features(), controls, dt, float(sample) / audio.rate,
                float(audio.frames - sample) / audio.rate};
    };
    const float elapsed = float(now - lastSample) / audio.rate;
    // Only live playback may skip a backlog (e.g. after a file picker).
    // Every output frame ends with an FFT window centered on its exact sample.
    if (mode == Mode::Preview) lastSample = std::max(lastSample, now - 12 * Hop);
    const int64_t start = lastSample;
    const int64_t span = now - start;
    const int64_t steps = (span + Hop - 1) / Hop;
    for (int64_t i = 1; i <= steps; ++i) {
        const int64_t center = start + span * i / steps;
        const float dt = float(center - lastSample) / audio.rate;
        analyzer.advance(audio, center, dt);
        scene->update(stepAt(center, dt));
        lastSample = center;
    }
    scene->endFrame(stepAt(now, elapsed));
}

void SceneRenderer::idle(float dt, const SceneControls& controls) {
    analyzer.idle(dt);
    const SceneStep idleStep{analyzer.features(), controls, dt, 0, 0, true};
    scene->update(idleStep);
    scene->endFrame(idleStep);
}

void SceneRenderer::draw(int width, int height) {
    // Both targets pass through here. Future post-processing can wrap this
    // draw before the preview HUD or the offline framebuffer readback.
    scene->draw(width, height);
}
