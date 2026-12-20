#pragma once
#include "AudioFeatures.h"
#include "PcmWave.h"
#include <complex>

class AudioAnalyzer {
public:
    static constexpr int Size = 2 * AudioFeatures::BinCount;
    static constexpr int Hop = Size / 4;

    AudioAnalyzer();
    void reset(float sensitivity = 1.0f);
    void prime(AudioView audio);
    void advance(AudioView audio, int64_t center, float dt);
    void idle(float dt);
    const AudioFeatures& features() const { return result; }

private:
    static constexpr int NumBands = AudioFeatures::BinCount;
    using Spectrum = AudioFeatures::Spectrum;
    using Complex = std::complex<float>;
    std::array<Complex, Size> work{};
    std::array<Complex, NumBands> roots{};
    std::array<float, Size> window{};
    std::array<int, Size> reversed{};

    AudioFeatures result;
    Spectrum previousLog{};
    std::array<float, 4> peaks{};
    float fluxMean = 0, fluxDeviation = 0, cooldown = 0;
    float kickSensitivity = 1;
    float bassFloor = 0, kickCooldown = 0;

    static float sample(const uint8_t* p, int bytes);
    void transform();
    void analyzeAt(AudioView audio, int64_t center, float dt);
    void analyze(const float* fft, float hzPerBin, float dt);
    void updateEnergy(float power, float dt);
    void decayEvents(float dt);
};
