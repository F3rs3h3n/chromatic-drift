#pragma once
#include "../../audio/AudioFeatures.h"
#include <array>

// Computed once per analysis hop. All ages are PCM seconds, including
// during a camera transition. The renderer never consumes an onset.
struct FireflyMotion {
    struct Mix {
        float impact = 1, phrase = 1, detail = 1, shake = 1;
    };
    // age, intensity at birth, material coordinate, depth / timbre
    using Event = std::array<float,4>;
    std::array<Event,6> hits{};
    std::array<Event,10> notes{};

    float bass = 0, split = 0, mid = 0, high = 0, accent = 0, activity = 0;
    float fast = 0, held = 0, freedom = 0;
    float shakeX = 0, shakeY = 0;
    float daylight = 0;
    double flow = 0, weave = 0, overtake = 0;
    void advance(const AudioFeatures& a, float dt, float t, const Mix& mix, float treble);
private:
    float body = 0, presence = 0, normalBody = 0, normalPresence = 0;
    float highBase = 0, highQuick = 0, highLong = 0, previousPresence = 0;
    float phraseBalance = 0, air = 0;
    float sinceHit = 10, sinceNote = 10, cameraPower = 0;
    unsigned beat = 0, note = 0;
};
