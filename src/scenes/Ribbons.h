#pragma once
#include "ofMain.h"
#include "IScene.h"
#include <array>
#include <deque>
#include <filesystem>
#include <vector>

class Ribbons final : public IScene {
public:
    Ribbons();
    void loadTrack(const std::filesystem::path& wav) override;
    void reset(const SceneControls& controls) override;
    void update(const SceneStep& step) override;
    void endFrame(const SceneStep& frame) override;
    void draw(int width, int height) override;
    float drive() const override { return intensity; }

private:
    static constexpr int NumBands = AudioFeatures::BinCount;
    static constexpr int Families = 5, Layers = 5, Segments = 320;
    float sceneSeed = 0.0f;

    std::array<float, 4> motion{};
    float pulse = 0, accent = 0;
    struct Cue { float seconds, base, kickMix; };
    std::vector<Cue> cues;
    float colorLift = 0;
    Cue cueAt(float time, float remaining) const;
    float intensity = 1, phase = 0;
    std::array<glm::vec3, Families> flow{};
    double flowRemainder = 0;
    ofMesh lines, veil, streaks;

    static constexpr int Spacing = 2;
    static constexpr int Samples = Segments / Spacing;
    struct Trace {
        glm::vec2 position;
        float weight;
    };
    struct Slice {
        std::array<Trace, Samples * Families> traces;
        float age = 0;
    };
    std::deque<Slice> history;
    float trailDuration = 0.65f;

    void setTrailDuration(float seconds);
    void updateContours(float dt, const AudioFeatures& audio);
    void updateTrails();
};
