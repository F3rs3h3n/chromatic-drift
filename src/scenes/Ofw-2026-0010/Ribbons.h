#pragma once
#include "ofMain.h"
#include "../IScene.h"
#include <array>
#include <vector>

class Ribbons final : public IScene {
public:
    static ofJson loadPreset();
    explicit Ribbons(const ofJson& preset);
    void loadTrack(const std::filesystem::path& wav) override;
    void reset(const SceneControls& controls) override;
    void update(const SceneStep& step) override;
    void endFrame(const SceneStep& frame) override;
    void draw(int width, int height) override;
    float drive() const override { return intensity; }

private:
    static constexpr int Bundles = 8;
    static constexpr int Steps = 448;
    static constexpr int Samples = Steps + 1;
    struct Parameters {
        float geometryScale, motionSpeed, fiberDensity, turbulence;
        float impactStrength, fragmentation, dispersionForce, reconstructionSpeed;
    } params;
    struct Cue { float seconds, base, kickMix; };
    std::vector<Cue> cues;
    Cue cueAt(float time, float remaining) const;

    // Continuous state: the four weights sum to one, and multiple impulses
    // can be in flight while the primary ribbon is re-forming.
    struct Phases {
        float still = 1, impact = 0, torsion = 0, gather = 0;
    } mix;
    struct Burst {
        float age = 0, power = 0, spin = 0;
        glm::vec2 origin{0};
    };
    std::array<Burst, 8> bursts{};
    int beat = 0;
    float trailSeconds = 0;
    float seed = 0, intensity = 1, clock = 0, shape = 0, nextShape = 0;
    float sinceKick = 20, repose = 0, expansion = 0, recoil = 0, returning = 0;
    float flash = 0, front = 0, flux = 0, energy = 0, activity = 0;
    std::array<float,4> bands{};
    glm::vec2 focus{0}, focusTarget{0};
    void strike(const AudioFeatures& audio, const Cue& cue, float gain);

    // Each row trio holds the 3D spine and the two axes of a moving cross-section.
    std::vector<glm::vec4> field;
    ofTexture paths;
    ofShader silk, sparks;
    ofVboMesh sheet, filament, mote, ray;
    void buildPaths();
    glm::vec3 spine(float u, int family) const;
};
