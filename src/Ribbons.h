#pragma once
#include "ofMain.h"
#include <array>
#include <complex>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <vector>

// Interleaved, little-endian integer PCM. Positions always count sample frames.
struct AudioView {
    const uint8_t* data = nullptr;
    int64_t frames = 0;
    int rate = 0, channels = 0, stride = 0, bytes = 0;
    bool valid() const;
};

class Ribbons {
public:
    Ribbons();
    void loadTimeline(const std::filesystem::path& wav);
    void reset(float intensity, float seed);
    void advance(AudioView audio, int64_t sample, float target, bool live);
    void idle(float dt, float target);
    void draw(int width, int height);
    void setTrailDuration(float seconds);
    const std::array<float, 4>& bands() const { return energy; }
    float drive() const { return intensity; }

private:
    static constexpr int NumBands = 512;
    static constexpr int Size = 2 * NumBands;
    static constexpr int Hop = Size / 4;
    static constexpr int Families = 5, Layers = 5, Segments = 320;
    using Spectrum = std::array<float, NumBands>;
    using Complex = std::complex<float>;
    std::array<Complex, Size> work{};
    std::array<Complex, NumBands> roots{};
    std::array<float, Size> window{};
    std::array<int, Size> reversed{};
    int64_t lastSample = -1;
    float sceneSeed = 0.0f;

    Spectrum spectrum{}, previousLog{};
    std::array<float, 4> energy{}, peaks{}, motion{};
    float fluxMean = 0, fluxDeviation = 0, cooldown = 0, hitStrength = 0, pulse = 0;
    float bassFloor = 0, kickCooldown = 0, kick = 0, build = 0, accent = 0;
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

    static float sample(const uint8_t* p, int bytes);
    void transform();
    void analyzeAt(AudioView audio, int64_t center, float dt);
    void analyze(const float* fft, float hzPerBin, float dt);
    void step(float dt, float target, float time, float remaining);
    void updateContours(float dt);
    void updateTrails();
};
