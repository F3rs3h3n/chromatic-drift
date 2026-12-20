#include "AudioAnalyzer.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float Tau = 6.28318530718f;

float envelope(float current, float target, float attack, float release) {
    return current + (target - current) * (target > current ? attack : release);
}

float ease(float x) {
    x = std::clamp(x, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}
}

// Left-align each little-endian integer PCM sample without unaligned reads.
float AudioAnalyzer::sample(const uint8_t* p, int bytes) {
    if (bytes == 1) return (p[0] - 128) / 128.0f;
    uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) {
        value = (value >> 8) | (uint32_t(p[i]) << 24);
    }
    return static_cast<int32_t>(value) / 2147483648.0f;
}

void AudioAnalyzer::transform() {
    for (int half = 1; half < Size; half *= 2) {
        for (int i = 0; i < Size; i += 2 * half) {
            for (int j = 0; j < half; ++j) {
                const Complex odd = roots[j * NumBands / half] * work[i + j + half];
                work[i + j + half] = work[i + j] - odd;
                work[i + j] += odd;
            }
        }
    }
}

AudioAnalyzer::AudioAnalyzer() {
    for (int i = 0; i < Size; ++i) {
        window[i] = 0.5f - 0.5f * std::cos(Tau * i / Size);
        reversed[i] = (reversed[i / 2] >> 1) | ((i & 1) * NumBands);
    }
    for (int i = 0; i < NumBands; ++i) {
        roots[i] = std::polar(1.0f, -Tau * i / Size);
    }
    reset();
}

void AudioAnalyzer::reset(float sensitivity) {
    kickSensitivity = std::clamp(sensitivity, 0.25f, 4.0f);
    result = {};
    previousLog.fill(0);
    peaks = {0.15f, 0.08f, 0.045f, 0.025f};
    fluxMean = fluxDeviation = cooldown = 0;
    bassFloor = kickCooldown = 0;
}

void AudioAnalyzer::prime(AudioView audio) {
    // The first window is centered on zero, with no elapsed animation time.
    analyzeAt(audio, 0, 1.0f / audio.rate);
}

void AudioAnalyzer::advance(AudioView audio, int64_t center, float dt) {
    analyzeAt(audio, center, dt);
    decayEvents(dt);
}

void AudioAnalyzer::idle(float dt) {
    const float decay = std::exp(-15.0f * dt);
    for (float& x : result.spectrum) x *= decay;
    for (float& x : result.energy) x *= decay;
    result.subBass *= decay;
    updateEnergy(0, dt);
    result.spectralFlux = 0;
    result.transient = result.kickOnset = false;
    decayEvents(dt);
}

void AudioAnalyzer::updateEnergy(float power, float dt) {
    // Integrate log-compressed spectral power before per-band normalization.
    // A fading quiet passage must not be amplified by a falling peak follower.
    const float level = std::log1p(14.0f * std::sqrt(power)) / std::log(15.0f);
    const float change = (level - result.shortEnergy) / 0.060f;
    result.shortEnergy += (level - result.shortEnergy) * (1.0f - std::exp(-dt / 0.060f));
    result.longEnergy += (level - result.longEnergy) * (1.0f - std::exp(-dt / 2.4f));
    result.energyRate += (change - result.energyRate) * (1.0f - std::exp(-dt / 0.10f));
}

void AudioAnalyzer::decayEvents(float dt) {
    result.hitStrength *= std::exp(-dt / 0.20f);
    result.kick *= std::exp(-dt / 0.22f);
    result.kickActivity *= std::exp(-dt / 4.8f);
}

void AudioAnalyzer::analyzeAt(AudioView audio, int64_t center, float dt) {
    Spectrum bins{};
    for (int ch = 0; ch < audio.channels; ++ch) {
        for (int i = 0; i < Size; ++i) {
            const int64_t frame = center + i - Size / 2;
            const float x = frame >= 0 && frame < audio.frames
                ? sample(audio.data + frame * audio.stride + ch * audio.bytes, audio.bytes) : 0.0f;
            work[reversed[i]] = window[i] * x;
        }
        transform();
        for (int i = 1; i < NumBands; ++i) bins[i] += std::norm(work[i]);
    }
    for (float& x : bins) x = std::sqrt(x / audio.channels) * (4.0f / Size);
    analyze(bins.data(), float(audio.rate) / Size, dt);
}

void AudioAnalyzer::analyze(const float* fft, float hzPerBin, float dt) {
    result.hzPerBin = hzPerBin;
    // Bass, low mids, presence and treble. Ignore DC and inaudible top bins.
    constexpr float limits[] = {180.0f, 850.0f, 4200.0f, 20000.0f};
    constexpr float floors[] = {0.028f, 0.018f, 0.011f, 0.008f};
    const float attack = 1.0f - std::exp(-dt / 0.006f);
    const float release = 1.0f - std::exp(-dt / 0.070f);
    const float decay = std::exp(-dt / 2.0f);
    float fluxSquared = 0.0f, totalPower = 0.0f;
    int first = 1;
    for (int g = 0; g < 4; ++g) {
        const int end = std::min(NumBands, int(std::ceil(limits[g] / hzPerBin)));
        float power = 0.0f;
        for (int i = first; i < end; ++i) {
            const float x = std::isfinite(fft[i]) ? std::max(0.0f, fft[i]) : 0.0f;
            power += x * x;
            // Positive spectral flux before envelope smoothing. Log compression
            // keeps a loud kick from masking a quieter, sharp high-frequency tick.
            const float compressed = std::log1p(60.0f * x);
            const float rise = std::max(0.0f, compressed - previousLog[i]);
            fluxSquared += rise * rise;
            previousLog[i] = compressed;
            result.spectrum[i] = envelope(result.spectrum[i], x, attack, release);
        }
        totalPower += power;
        const float level = std::sqrt(power);
        peaks[g] = std::max({floors[g], level, peaks[g] * decay});
        const float target = std::max(0.0f, (level - 0.0005f) / peaks[g]);
        result.energy[g] = envelope(result.energy[g], target, attack, release);
        first = end;
    }

    // Sustained drones have considerable bass too. Require a fresh rise
    // around the fundamental, and let closely spaced kicks build up over bars.
    updateEnergy(totalPower, dt);
    result.subBass = std::hypot(fft[1], fft[2]);
    const float sub = result.subBass * kickSensitivity;
    bassFloor += (sub - bassFloor) * (1.0f - std::exp(-dt / 0.145f));
    kickCooldown -= dt;
    const float punch = ease((sub - 1.42f * bassFloor - 0.075f) / 0.30f)
        * ease((sub - 0.33f) / 0.30f);
    result.kickOnset = kickCooldown <= 0 && punch > 0.16f;
    if (result.kickOnset) {
        result.kick = std::max(result.kick, 0.42f + 0.58f * punch);
        result.kickActivity += (1.0f - result.kickActivity) * (0.18f + 0.22f * punch);
        kickCooldown = 0.16f;
    } else if (kickCooldown > 0.10f) {
        result.kick = std::max(result.kick, punch);
    }

    const float flux = std::sqrt(fluxSquared);
    const float threshold = 0.16f + 1.2f * fluxMean + 2.1f * fluxDeviation;
    const float adapt = 1.0f - std::exp(-dt / 0.38f);
    fluxDeviation += adapt * (std::abs(flux - fluxMean) - fluxDeviation);
    fluxMean += adapt * (flux - fluxMean);
    cooldown -= dt;
    result.spectralFlux = flux;
    result.transient = cooldown <= 0.0f && flux > threshold;
    if (result.transient) {
        cooldown = 0.065f;
        result.hitStrength = std::clamp(0.45f + 0.32f * (flux / threshold - 1.0f), 0.45f, 1.0f);
    }
}
