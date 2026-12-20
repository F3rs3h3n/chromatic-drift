#pragma once
#include "ofMain.h"
#include "../IScene.h"
#include <array>

// Coordinates are measured in picture heights, downwards from the top left.
// All four views use the same projection, materials and musical clock.
class Fireflies final : public IScene {
public:
    Fireflies();
    void loadTrack(const std::filesystem::path& wav) override;
    void reset(const SceneControls& controls) override;
    void update(const SceneStep& step) override;
    void endFrame(const SceneStep& frame) override;
    void draw(int width, int height) override;
    float drive() const override { return light; }

private:
    struct Cue { const char* name; double seconds; };
    static constexpr std::array<Cue, 23> score = {{
        {"start", 0},
        {"pullBack", 30.17},
        {"highJump", 52.8},
        {"orrery", 60.33},
        {"macro", 94.27},
        {"overhead", 120.67},
        {"previewWater", 145.18},
        {"inside", 158.38},
        {"inversion", 188.55},
        {"weight", 214.94},
        {"water", 226.26},
        {"gather", 256.42},
        {"lastDrop", 263.4},
        {"release", 264},
        {"flyBy", 264.35},
        {"bloom", 266},
        {"detach", 290.36},
        {"aerial", 301.67},
        {"return", 318.23},
        {"stop", 337.5},
        {"landing", 354.47},
        {"still", 356.2},
        {"end", 361.682}
    }};
    std::array<Cue, score.size()> cues = score;
    struct Parameters {
        float jumpHeight = 1, swing = 1, rippleStrength = 1, seedLight = 1, trebleResponse = 1;
        bool fixedCamera = false;
    } params;
    struct Response {
        float bass = 0, mid = 0, accent = 0, high = 0, sharp = 0;
        float reference = 0, relative = 0;
        float kick = 0, flux = 0, sustain = 0;
    } sound;
    float time = 0, light = 1, pixel = 0;
    bool released = false;
    float scoreTime(double seconds) const;

    using V = glm::vec2;
    using C = glm::vec3;
    enum Material { Spark, Haze, Pigment, Bokeh };
    ofShader sky, field, paint;
    ofVboMesh quad, marks;
    std::array<glm::vec4, 3> waves{}; // center, age and scale
    glm::vec4 terrainMotion{0};
    // Gold shell positions, radii and radiance before separation.
    std::array<glm::vec4, 168> shellGrains{};
    C shellColor{0};
    // Each texel owns a particle. Both state buffers hold (xyz, age)
    // and (velocity, lifetime) in separate floating-point attachments.
    static constexpr int Columns = 384, Rows = 256;
    std::array<ofFbo, 2> state;
    ofShader integrate, swarm;
    int front = 0, phase = -1;
    int64_t tick = -1;
    struct Sources {
        glm::vec3 main{0}, echo{0}, distant{0};
        float pan = 0;
    } sources;
    Sources choirSources(float t) const;
    glm::vec4 landing(float t) const; // contact xy, calm, absorption
    Sources orbitSources(float t) const;
    Sources seedSources(float t) const;
    void advanceSwarm(const SceneStep& step);
    void drawSwarm();
    void stamp(V center, V dx, V dy, Material type, C color, float strength);
    void dot(V p, float radius, C color, float power, Material type = Spark);
    void glint(V p, float radius, C color, float power, uint32_t id = 0);
    void particles(int mode, int count, float strength, glm::vec4 motion);

    void choir();
    void orrery();
    void water();
    void ripples(float t, float strength, float flight = -1);
    void seeds();
    void landscape(float pan, float zoom, float aerial, float strength);
};
