#include "Ribbons.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <glm/gtc/noise.hpp>

namespace {
constexpr float Tau = 6.28318530718f;

void segment(ofMesh& mesh, const glm::vec2& a, const glm::vec2& b, ofFloatColor color) {
    mesh.addVertex({a.x, a.y, 0});
    mesh.addColor(color);
    mesh.addVertex({b.x, b.y, 0});
    mesh.addColor(color);
}

const ofFloatColor palette[] = {
    {0.20f, 0.83f, 1.00f}, {0.68f, 0.48f, 1.00f}, {1.00f, 0.47f, 0.28f},
    {0.21f, 1.00f, 0.62f}, {1.00f, 0.27f, 0.59f}
};
// Lorenz flow gives each band a wandering center, shear and depth.
glm::vec3 velocity(const glm::vec3& v) {
    return {10.0f * (v.y - v.x), v.x * (28.0f - v.z) - v.y,
            v.x * v.y - (8.0f / 3.0f) * v.z};
}

float ease(float x) {
    x = ofClamp(x, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}
}

Ribbons::Ribbons() {
    lines.setMode(OF_PRIMITIVE_LINES);
    veil.setMode(OF_PRIMITIVE_TRIANGLES);
    streaks.setMode(OF_PRIMITIVE_LINES);
}

void Ribbons::loadTrack(const std::filesystem::path& wav) {
    cues.clear();
    auto path = wav;
    path.replace_extension(".motion.json");
    std::ifstream stream(path);
    if (!stream) return;
    try {
        const auto timeline = ofJson::parse(stream);
        for (const auto& entry : timeline.at("cues")) {
            Cue c{entry.at("seconds").get<float>(), entry.at("base").get<float>(),
                  entry.at("kickMix").get<float>()};
            if (c.seconds < 0 || (!cues.empty() && c.seconds <= cues.back().seconds) ||
                c.base < 0 || c.base > 3 || c.kickMix < 0 || c.kickMix > 2)
                throw std::runtime_error("Check cue order or range");
            cues.push_back(c);
        }
    } catch (const std::exception& e) {
        cues.clear();
        ofLogWarning("Timeline") << e.what() << " - using automatic motion";
    }
}

Ribbons::Cue Ribbons::cueAt(float time, float remaining) const {
    if (cues.empty()) {
        const float arc = ease(time / 5.0f) * ease(remaining / 8.0f);
        return {time, 0.70f + 0.22f * arc, arc};
    }
    if (time <= cues.front().seconds) return cues.front();
    for (size_t i = 1; i < cues.size(); ++i) {
        const auto& a = cues[i - 1];
        const auto& b = cues[i];
        if (time <= b.seconds) {
            const float u = ease((time - a.seconds) / (b.seconds - a.seconds));
            return {time, ofLerp(a.base, b.base, u), ofLerp(a.kickMix, b.kickMix, u)};
        }
    }
    return cues.back();
}

void Ribbons::reset(const SceneControls& controls) {
    setTrailDuration(controls.trailSeconds);
    motion.fill(0);
    pulse = accent = colorLift = 0;
    intensity = controls.intensity * cueAt(0, 0).base;
    phase = 0;
    sceneSeed = controls.seed;
    history.clear();
    flowRemainder = 0;
    for (int f = 0; f < Families; ++f) {
        const float a = sceneSeed + 2.4f * f;
        flow[f] = {9.0f * std::cos(a), 11.0f * std::sin(a), 19.0f + 2.4f * f};
    }
    updateContours(0, {});
}

void Ribbons::update(const SceneStep& step) {
    const auto& audio = step.audio;
    const float dt = step.dt;
    accent += (audio.kick - accent) * (1.0f - std::exp(-dt / 0.046f));
    // A slow opening, a kick-driven middle, then room for the tail of the track.
    const auto cue = step.idle ? cueAt(10, 10) : cueAt(step.seconds, step.remaining);
    colorLift = std::min(1.0f, cue.kickMix * (audio.kickActivity + 0.22f * accent));
    const float lift = cue.base + cue.kickMix * (0.63f * audio.kickActivity + 0.50f * accent);
    intensity += (std::min(2.45f, step.controls.intensity * lift) - intensity) * (1.0f - std::exp(-dt / 0.08f));
    const float follow = 1.0f - std::exp(-dt / 0.16f);
    for (size_t i = 0; i < motion.size(); ++i) {
        motion[i] += (audio.energy[i] - motion[i]) * follow;
    }
    pulse += (audio.hitStrength - pulse) * (1.0f - std::exp(-dt / 0.09f));
    // Change the speed along a continuous trajectory. Fixed-size midpoint
    // steps keep the chaotic integrator independent of the display frame rate.
    phase += dt * intensity * (0.30f + 0.65f * motion[1] + 0.74f * motion[2]);
    flowRemainder += dt * intensity * (0.13 + 0.07 * motion[1] + 0.17 * accent);
    constexpr double h = 0.003;
    while (flowRemainder >= h) {
        for (auto& v : flow) {
            const auto mid = v + float(h * 0.5) * velocity(v);
            v += float(h) * velocity(mid);
        }
        flowRemainder -= h;
    }
}

void Ribbons::setTrailDuration(float seconds) {
    trailDuration = std::clamp(seconds, 0.0f, 1.0f);
    if (trailDuration == 0.0f) history.clear();
}

void Ribbons::endFrame(const SceneStep& frame) {
    setTrailDuration(frame.controls.trailSeconds);
    updateContours(frame.dt, frame.audio);
}

void Ribbons::updateContours(float dt, const AudioFeatures& audio) {
    lines.clear();
    const float bass = motion[0], body = motion[1], edge = motion[2], air = motion[3];
    const float drive = std::sqrt(intensity);
    const float fold = drive * (0.26f + 0.43f * body + 0.23f * edge + 0.16f * colorLift);
    const float surge = accent * (0.25f + 0.75f * colorLift);
    const float texture = (0.018f + 0.08f * air + 0.035f * edge) * drive;

    // Store positions rather than screen pixels. Resizing and changing the
    // export resolution do not stretch a previous image or feed the HUD back.
    for (auto& slice : history) slice.age += dt;
    while (!history.empty() && history.back().age >= trailDuration) history.pop_back();
    if (!history.empty() && (dt <= 0 || (history.size() > 1 && history[1].age < 1.0f / 90.0f)))
        history.pop_front();
    history.emplace_front();
    auto& sample = history.front().traces;

    for (int f = 0; f < Families; ++f) {
        const auto v = flow[f] + float(flowRemainder) * velocity(flow[f]);
        const float sign = f % 2 ? -1.0f : 1.0f;
        const float t = sceneSeed + 5.31f * f + phase * (0.49f + 0.103f * f);
        const float drift = ofSignedNoise(t * 0.35f, f + 0.3f);
        const float shear = ofClamp((v.z - 24.0f) * 0.051f, -1.0f, 1.0f);
        const float lean = sign * 0.36f * shear + 0.42f * drift;
        const float c = std::cos(lean), s = std::sin(lean);
        const float opacity = f < 3 ? 1.0f : 0.29f + 0.71f * colorLift;
        const float spread = 0.87f + 0.15f * bass + 0.14f * surge;
        const glm::vec2 center(0.029f * v.x + 0.13f * drift, 0.014f * v.y);
        const float time = sign * phase * (0.74f + 0.12f * f) + f * 2.11f;
        // A moving vortex only catches nearby sections of a strand on a kick.
        const glm::vec2 vortex(0.78f * std::sin(0.71f * t), 0.44f * std::cos(0.93f * time));
        const float torque = sign * (0.32f * edge + 0.58f * colorLift + 1.80f * surge)
            * (0.74f + 0.26f * std::cos(time));

        // Each strand is open, with independent travelling folds along its
        // length. The two ends taper away instead of closing into a circle.
        std::array<glm::vec2, Layers> previous{};
        for (int i = 0; i < Segments; ++i) {
            const float u = i / float(Segments - 1);
            const float a = (u - 0.5f) * Tau;
            const float tip = ease(std::min(u, 1.0f - u) * 7.0f);
            const float n = glm::perlin(glm::vec3(u * 4.2f, t * 0.61f, 1.3f * f + sceneSeed));
            const float fine = ofSignedNoise(u * 11.0f, t * 1.35f, 2.7f * f);
            const float curl = std::sin(a * (2.1f + 0.31f * f) - time + n * 2.4f);
            const float wave = std::sin(a * 1.6f + time * 0.61f + shear * 1.8f);
            const float bend = fold * (0.74f * n + 0.48f * curl);
            const float pinch = surge * std::sin(2.0f * a + t + 0.13f * v.y);
            const float depth = std::cos(a * 1.39f + time * 0.72f + bend) + 0.34f * shear;
            const float x = 0.90f * std::sin(a * (0.91f + 0.094f * f) + time * 0.46f + bend)
                + 0.36f * wave + 0.26f * sign * a / Tau + 0.22f * pinch;
            const float y = 0.57f * std::sin(a * (1.54f + 0.18f * f) - time * 0.69f
                + 0.78f * shear + 0.57f * bend) + 0.25f * bend + texture * fine + 0.21f * pinch;
            const float twist = a * 2.35f + time * 0.73f + 2.6f * n + 0.15f * v.x;
            const float width = (0.11f + 0.20f * fold + 0.15f * pulse) * (0.65f + 0.35f * wave);
            const glm::vec2 across = width * glm::vec2(std::cos(twist), std::sin(twist + bend));
            const float projection = spread / (1.0f - 0.18f * depth);
            const int bin = 1 + (i * (1 << f)) % (NumBands - 1);
            const float detail = std::min(1.0f, 22.0f * audio.spectrum[bin]);
            const float light = tip * opacity * ofClamp(0.86f + 0.40f * depth + 0.3f * detail, 0.24f, 1.2f);
            const auto ink = palette[f].getLerped(ofFloatColor::white,
                ofClamp(0.19f + 0.24f * depth + 0.14f * detail, 0.0f, 0.55f));

            for (int l = 0; l < Layers; ++l) {
                const float offset = l / float(Layers - 1) - 0.5f;
                const glm::vec2 q = glm::vec2(x, y) + offset * across;
                const glm::vec2 d = center - vortex + projection * glm::vec2(q.x * c - q.y * s, q.x * s + q.y * c);
                const float angle = torque * std::exp(-3.6f * glm::dot(d, d));
                const glm::vec2 p = vortex + std::cos(angle) * d + std::sin(angle) * glm::vec2(-d.y, d.x);
                if (l == Layers - 1 && i % Spacing == 0)
                    sample[f * Samples + i / Spacing] = {p, light};
                auto color = ink;
                color.a = light * (l == Layers - 1 ? 0.86f : l == 0 ? 0.54f : 0.24f);
                if (i > 0) segment(lines, previous[l], p, color);
                if (l > 0 && i % 6 == 0) {
                    color.a = 0.14f * light;
                    segment(lines, previous[l - 1], p, color);
                }
                previous[l] = p;
            }
        }
    }
    updateTrails();
}

void Ribbons::updateTrails() {
    // The moving edge sweeps out a translucent surface. A second, sparser
    // set of lines follows individual points through that same surface.
    const size_t count = history.size();
    if (count < 2 || trailDuration <= 0) return;
    constexpr int stride = Families * Samples;
    constexpr int interval = 3;
    constexpr int tracks = (Samples + interval - 1) / interval;
    constexpr int wires = Families * tracks;
    auto& faces = veil.getIndices();
    auto& edges = streaks.getIndices();
    const size_t triangles = (count - 1) * Families * (Samples - 1) * 2;
    if (faces.size() != 3 * triangles) {
        edges.resize((count - 1) * wires * 2);
        faces.resize(triangles * 3);
        size_t e = 0, k = 0;
        for (int j = 0; j < int(count) - 1; ++j) {
            for (int f = 0; f < Families; ++f) {
                for (int i = 0; i < Samples - 1; ++i) {
                    const int a = j * stride + f * Samples + i;
                    const int b = a + stride;
                    faces[k++] = a; faces[k++] = b; faces[k++] = a + 1;
                    faces[k++] = a + 1; faces[k++] = b; faces[k++] = b + 1;
                }
            }
            for (int i = 0; i < wires; ++i) {
                edges[e++] = j * wires + i;
                edges[e++] = (j + 1) * wires + i;
            }
        }
    }
    auto& vertices = veil.getVertices();
    auto& colors = veil.getColors();
    auto& wireVertices = streaks.getVertices();
    auto& wireColors = streaks.getColors();
    vertices.resize(count * stride);
    colors.resize(count * stride);
    wireVertices.resize(count * wires);
    wireColors.resize(count * wires);
    size_t p = 0, w = 0;
    for (const auto& slice : history) {
        const float age = slice.age / trailDuration;
        const float fade = (1.0f - age) * (1.0f - age) * std::exp(-0.38f * age);
        for (int f = 0; f < Families; ++f) {
            auto ink = palette[f].getLerped(ofFloatColor(0.15f, 0.13f, 0.46f), age * 0.68f);
            for (int i = 0; i < Samples; ++i) {
                const auto& trace = slice.traces[f * Samples + i];
                const float alpha = trace.weight * fade;
                vertices[p] = glm::vec3(trace.position, 0.0f);
                ink.a = 0.092f * alpha;
                colors[p] = ink;
                if (i % interval == 0) {
                    wireVertices[w] = vertices[p];
                    ink.a = 0.40f * alpha;
                    wireColors[w++] = ink;
                }
                ++p;
            }
        }
    }
}

void Ribbons::draw(int width, int height) {
    ofClear(5, 7, 12, 255);
    const float side = float(std::min(width, height));
    const float scale = side * 0.416f;
    ofPushStyle();
    ofPushMatrix();
    ofTranslate(width * 0.5f, height * 0.5f);
    ofScale(scale, scale);
    ofEnableBlendMode(OF_BLENDMODE_ADD);
    ofSetColor(255);
    if (history.size() > 1 && trailDuration > 0) {
        veil.draw();
        ofSetLineWidth(std::max(1.0f, side / 1350.0f));
        streaks.draw();
    }
    ofSetLineWidth(std::max(1.0f, side / 850.0f));
    lines.draw();
    ofPopMatrix();
    ofPopStyle();
}
