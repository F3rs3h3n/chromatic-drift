#pragma once
#include <array>

// One analysis step. Envelopes persist across hops, onset flags do not.
struct AudioFeatures {
    static constexpr int BinCount = 512;
    using Spectrum = std::array<float, BinCount>;

    Spectrum spectrum{};
    float hzPerBin = 0;
    std::array<float, 4> energy{}; // <180, 180-850, 850-4200, 4200-20000 Hz
    float shortEnergy = 0, longEnergy = 0, energyRate = 0;
    float subBass = 0;
    float spectralFlux = 0;
    bool transient = false;
    float hitStrength = 0;
    bool kickOnset = false;
    float kick = 0;
    float kickActivity = 0; // Smoothed density of recent kicks
};
