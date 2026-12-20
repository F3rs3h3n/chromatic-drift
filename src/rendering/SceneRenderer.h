#pragma once
#include "../audio/AudioAnalyzer.h"
#include "../scenes/IScene.h"
#include "LightPass.h"
#include <memory>

// One independent clock, analyzer and scene per preview or export.
class SceneRenderer {
public:
    enum class Mode { Preview, Offline };

    SceneRenderer(std::unique_ptr<IScene> selected, const std::filesystem::path& track,
                  const SceneControls& controls);
    void reset(const SceneControls& controls);
    void advance(AudioView audio, int64_t sample, const SceneControls& controls, Mode mode);
    void idle(float dt, const SceneControls& controls);
    void draw(int width, int height);
    const AudioFeatures& features() const { return frameFeatures; }
    float drive() const { return scene->drive(); }

private:
    std::unique_ptr<IScene> scene;
    AudioAnalyzer analyzer;
    LightPass lighting;
    LightSettings look;
    float elapsedSinceDraw = 0;
    AudioFeatures frameFeatures;
    int64_t lastSample = -1, analysisSample = 0;
};
