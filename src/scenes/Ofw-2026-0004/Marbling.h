#pragma once
#include "../IScene.h"
#include "ofMain.h"
#include <array>

class Marbling final : public IScene {
public:
    Marbling();
    void loadTrack(const std::filesystem::path& wav) override;
    bool needsEveryHop() const override { return true; }
    void reset(const SceneControls& controls) override;
    void update(const SceneStep& step) override;
    void endFrame(const SceneStep& step) override;
    void draw(int width, int height) override;
    float drive() const override { return intensity; }

private:
    struct Settings {
        float refraction = 1, inkDensity = 1, reflection = 1;
        float pulseStrength = 0;
        int look = 0;
        bool inkOnly = false, freeze = false, splitResponse = false;
        float freezeAt = 0;
    } settings;

    struct Motion {
        float bass = 0, normal = 0, recent = 0, phrase = 0, body = 0, presence = 0;
        float pressure = 0, shear = 0;
        float quiet = 0, lastKick = -1, lastTick = -1;
        float highRecent = 0, highMean = 0;
        int highHit = -1;
        float echo = -1;
        std::array<float, 3> partials{};
        float pulseStart = -1, pulseLevel = 0;
        double flow = 0;
        glm::vec4 ink{}; // accumulated flow, bass pressure, phrase, score time
        // Start time, bass impulse, treble impulse, position along the crest.
        std::array<glm::vec4, 16> hits{};
        int next = 0;
    } motion;
    float time = 0, intensity = 1, seed = 0;
    ofShader surface;
    ofVboMesh screen;
};
