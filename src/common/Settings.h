#pragma once
#include "ofJson.h"
#include <algorithm>
#include <cmath>

inline float readSetting(const ofJson& config, const char* name, float fallback, float low, float high) {
    const auto it = config.find(name);
    if (it == config.end() || !it->is_number()) return fallback;
    const float value = it->get<float>();
    return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
}
