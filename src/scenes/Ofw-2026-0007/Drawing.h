#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace fireflies {
using V = glm::vec2;
using C = glm::vec3;
constexpr float Tau = 6.28318530718f, Width = 16.f / 9.f, Center = Width * 0.5f;
constexpr float Phrase = 7.54f;
constexpr C Honey(1, 0.355f, 0.021f);
constexpr V Pool(0.81f, 0.603f);

inline float sat(float x) { return std::clamp(x, 0.f, 1.f); }
inline float ramp(float a, float b, float t) { return sat((t - a) / (b - a)); }
inline float ease(float a, float b, float t) {
    const float u = ramp(a, b, t);
    return u * u * (3.f - 2.f * u);
}
inline float sq(float x) { return x * x; }
inline V polar(float a) { return {std::cos(a), std::sin(a)}; }
inline V turn(V p, float a) {
    V axis = polar(a);
    return p.x * axis + p.y * V(-axis.y, axis.x);
}
// Index-based randomness keeps the same lights across cuts, loops and frame rates.
inline float hash(uint32_t id) {
    uint32_t x = id * 747796405u + 2891336453u;
    x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
    return float((x ^ (x >> 22u)) >> 8u) / 16777216.f;
}

// Slow changes of heading and shorter sideways eddies share a continuous
// clock across phrase boundaries. Each light has its own phase and tempo.
inline V flutter(float t, uint32_t id) {
    const float phase = Tau*hash(id+91);
    const float u = (1.23f+.46f*hash(id+17))*t + phase;
    const float bend = u+.74f*std::sin(.64f*u+phase);
    const float eddy = 2.13f*u+.69f*std::sin(1.34f*u+phase);
    const float swing = .63f+.37f*std::cos(.77f*u+phase);
    const float turn = 3.08f*u+.93f*std::sin(eddy+phase);
    return {.072f*std::sin(bend)+.031f*std::cos(eddy)+.024f*swing*std::sin(turn),
            .062f*std::cos(.91f*bend+phase)+.026f*std::sin(eddy+phase)
                +.023f*swing*std::cos(turn+.43f*phase)};
}
} // namespace fireflies
