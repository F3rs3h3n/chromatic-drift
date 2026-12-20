#pragma once
#include "ofMain.h"
#include "FireflyMotion.h"
#include "../IScene.h"
#include <array>
#include <vector>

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
    struct Cue { const char* name; double seconds; FireflyMotion::Mix response{}; };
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
    struct FramingKey {
        float seconds;
        glm::vec2 view; // camera distance, fraction allowed to cross the focal plane
    };
    std::vector<FramingKey> framing;
    glm::vec2 view{1,0};
    glm::vec2 framingAt(float t) const;
    struct Parameters {
        float jumpHeight = 1, swing = 1, rippleStrength = 1, seedLight = 1, trebleResponse = 1;
        bool fixedCamera = false, audioReactive = true, screenEffects = true;
        float tearing = 1, edgeLight = 1, history = 1, binding = 1;
        float amberLight = 1, grainLight = 1;
        FireflyMotion::Mix response{};
    } params;
    FireflyMotion sound;
    FireflyMotion::Mix mixAt(float t) const;
    void sendMotion(ofShader& shader) const;
    glm::vec2 shake() const;
    float time = 0, light = 1, pixel = 0;
    bool released = false;
    float scoreTime(double seconds) const;

    using V = glm::vec2;
    using C = glm::vec3;
    enum Material { Spark, Haze, Pigment, Bokeh };
    ofShader sky, field, paint;
    ofShader fracture, copy;
    ofFbo plate;
    // Only unprocessed miniature HDR frames are retained. No feedback loop.
    struct Exposure { ofFbo image; double seconds = -1; };
    std::array<Exposure, 10> memory;
    double seconds = 0;
    int lastExposure = -1, nextExposure = 0;
    void beginPlate(int w,int h);
    void compositePlate();
    ofVboMesh quad, marks;
    glm::ivec3 terrainGrid{0}; // columns, rows, lights shared with the dispersing swarm
    glm::vec4 terrainMotion{0};
    void sendTerrain(ofShader& shader) const;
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
    void advanceSwarm(const SceneStep& step);
    void drawSwarm();
    void stamp(V center, V dx, V dy, Material type, C color, float strength);
    void dot(V p, float radius, C color, float power, Material type = Spark);
    void glint(V p, float radius, C color, float power, uint32_t id = 0);
    void particles(int mode, int count, float strength, glm::vec4 motion);

    void choir();
    void orrery();
    void water();
    void ripples(float t, float strength);
    void seeds();
    void landscape(float pan, float zoom, float aerial, float strength);
};
