#include "Ribbons.h"
#include "../../common/AssetPaths.h"
#include "../../common/Settings.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <glm/gtc/noise.hpp>

namespace {
constexpr float Tau = 6.28318530718f;
using glm::vec2;
using glm::vec3;
using glm::vec4;

std::filesystem::path ribbonsDir() {
    return assetPaths::scene("Ofw-2026-0010");
}

float sat(float x) { return std::clamp(x, 0.0f, 1.0f); }
float ease(float x) {
    x = sat(x);
    return x * x * (3.0f - 2.0f * x);
}
float follow(float value, float target, float dt, float seconds) {
    return value + (target - value) * (1 - std::exp(-dt / seconds));
}

vec2 rotate2(vec2 p, float angle) {
    const float c = std::cos(angle), s = std::sin(angle);
    return {p.x * c - p.y * s, p.y * c + p.x * s};
}

// One strip per GPU instance. Vertex x indexes the guide; y selects its side.
void strip(ofVboMesh& mesh, int segments) {
    mesh.setMode(OF_PRIMITIVE_TRIANGLE_STRIP);
    for (int i = 0; i <= segments; ++i) {
        mesh.addVertex({float(i), -1, 0});
        mesh.addVertex({float(i),  1, 0});
    }
}
}

ofJson Ribbons::loadPreset() {
    std::ifstream config(ribbonsDir() / "preset.json");
    if (!config) return ofJson::object();
    try {
        return ofJson::parse(config);
    } catch (const std::exception& e) {
        ofLogWarning("Preset") << e.what();
        return ofJson::object();
    }
}

Ribbons::Ribbons(const ofJson& preset) : field(3 * Bundles * Samples) {
    params = {
        readSetting(preset, "geometryScale", 1, 0.25f, 2.5f),
        readSetting(preset, "motionSpeed", 1, 0.15f, 3),
        readSetting(preset, "fiberDensity", 1, 0.1f, 3),
        readSetting(preset, "turbulence", 1, 0, 2),
        readSetting(preset, "impactStrength", 1, 0, 3),
        readSetting(preset, "fragmentation", 1, 0, 2),
        readSetting(preset, "dispersionForce", 1, 0, 3),
        readSetting(preset, "reconstructionSpeed", 1, 0.4f, 3)
    };
    const auto path = ribbonsDir() / "shaders";
    if (!silk.load(path / "silk.vert", path / "light.frag") ||
        !sparks.load(path / "sparks.vert", path / "light.frag"))
        throw std::runtime_error("Cannot compile shaders in " + ofPathToString(path));

    paths.allocate(Samples, 3 * Bundles, GL_RGBA32F, false);
    paths.setTextureMinMagFilter(GL_LINEAR, GL_LINEAR);
    paths.setTextureWrap(GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE);
    strip(filament, Steps);
    strip(ray, 32);
    strip(mote, 1);
    constexpr int rows = 24;
    sheet.setMode(OF_PRIMITIVE_TRIANGLES);
    for (int j = 0; j <= rows; ++j) {
        for (int i = 0; i < Samples; ++i) {
            sheet.addVertex({float(i), 2.0f * j / rows - 1, 0});
            if (i && j) {
                int k = j * Samples + i;
                for (int index : {k - Samples - 1, k - Samples, k, k, k - 1, k - Samples - 1})
                    sheet.addIndex(index);
            }
        }
    }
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
        return {time, 0.70f + 0.22f * arc, 0.78f + 0.22f * arc};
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
    mix = {};
    bursts = {};
    beat = 0;
    seed = controls.seed;
    intensity = controls.intensity * cueAt(0, 0).base;
    clock = shape = nextShape = 0;
    sinceKick = 20;
    repose = expansion = recoil = returning = 0;
    flash = flux = energy = activity = 0;
    front = 10;
    focus = focusTarget = vec2(0);
    bands.fill(0);
}

void Ribbons::strike(const AudioFeatures& a, const Cue& cue, float gain) {
    // A rested structure stores much more energy than a sustained kick train.
    const float recovered = ease((sinceKick - 0.18f) / 1.55f);
    const float surprise = ease(repose * 1.6f + 0.32f * (1 - a.longEnergy) + 0.17f * a.energyRate);
    const float accent = 0.30f + 0.42f * a.kick + 0.28f * sat(a.subBass * 1.8f);
    // Respect the track's kickMix: bass in a drone may cross the onset
    // threshold long before the artist's first accented beat.
    const float gate = ease(cue.kickMix / 0.65f);
    const float strength = params.impactStrength * gain * accent *
        (0.26f + 0.48f * recovered + 0.38f * surprise) * (0.08f + gate) *
        (1 - 0.38f * expansion);
    const float power = std::min(1.45f, strength);
    if (power < 0.08f) return;
    sinceKick = 0;
    const float spin = seed + float(++beat) * 2.39996323f;
    const vec2 start(0.23f * std::sin(spin * 0.77f), 0.11f + 0.18f * std::cos(spin));
    // Favor fresh impulses, without rewinding the previous ones.
    auto& slot = *std::min_element(bursts.begin(), bursts.end(), [](const Burst& x, const Burst& y) {
        return x.power * std::exp(-2.5f*x.age) < y.power * std::exp(-2.5f*y.age);
    });
    slot = {0, power, spin, start};
    if (power > 0.38f || expansion < 0.10f) focusTarget = start;
    flash = std::max(flash, power);
    front = 0;
    recoil += (6.5f + 10.5f * ease(power)) * power * (1.0f - 0.80f * expansion);
    nextShape += (0.19f + 0.91f * power) * (0.83f + 0.17f * std::sin(spin));
}

void Ribbons::update(const SceneStep& s) {
    const float dt = s.dt;
    const auto& a = s.audio;
    const auto cue = s.idle ? cueAt(10,10) : cueAt(s.seconds, s.remaining);
    const float gain = s.controls.intensity;
    const float rise = sat(a.energyRate * 0.49f);
    const float drop = sat(-a.energyRate * 0.62f + (a.longEnergy - a.shortEnergy) * 1.4f);
    const float level = ease((a.shortEnergy - 0.075f) / 0.68f);
    const float sustain = ease((a.longEnergy - 0.10f) / 0.65f);
    for (int i = 0; i < 4; ++i)
        bands[i] = follow(bands[i], a.energy[i] * level, dt, 0.105f - i * 0.024f);

    flux = follow(flux, sat(0.047f * a.spectralFlux + 0.44f * a.hitStrength), dt, 0.052f);
    const float drive = cue.base + cue.kickMix * (0.54f * a.kickActivity + 0.37f * a.kick);
    intensity = follow(intensity, std::min(2.5f, gain * drive), dt, 0.085f);
    energy = follow(energy, 0.65f * level + 0.35f * sustain, dt, 0.095f);
    const float lift = sat((drive - 0.46f) / 0.78f);
    const float target = sat((0.22f * level + 0.59f * sustain + 0.22f * rise + 0.22f * flux)
        * lift * gain + 0.21f * a.kickActivity * cue.kickMix);
    activity = follow(activity, target, dt, target > activity ? 0.31f : 0.53f);
    repose = follow(repose, 1 - activity, dt, 0.95f);

    sinceKick += dt;
    front += dt * 3.85f;
    flash *= std::exp(-dt / 0.115f);
    for (auto& event : bursts) {
        if (event.power <= 0) continue;
        event.age += dt * (event.age < 0.32f ? 1 : params.reconstructionSpeed);
        if (event.age > 1.95f) event.power = 0;
    }
    if (a.kickOnset) strike(a, cue, gain);

    // A damped radial impulse separates attack from the slower pull back.
    // Integration runs at audio-hop cadence. Subdivide slow idle frames too.
    float remaining = dt;
    while (remaining > 0) {
        const float h = std::min(remaining, 0.005f);
        const float speed = recoil > 0 ? 1 : params.reconstructionSpeed;
        const float spring = (recoil > 0 ? 22.0f : 11.0f) * speed * speed;
        recoil += h * (-spring * expansion - 9.0f * speed * recoil);
        expansion = std::clamp(expansion + h * recoil, 0.0f, 1.0f);
        if (expansion >= 1 && recoil > 0) recoil = 0;
        remaining -= h;
    }
    focus += (focusTarget - focus) * (1 - std::exp(-dt / 0.046f));
    const float returnSignal = sat(-recoil * 0.36f + drop * (0.2f + 0.74f * activity) +
        a.kickActivity * sat(cue.kickMix) * ease((sinceKick - 0.36f) * 2.2f));
    returning = follow(returning, returnSignal, dt, 0.35f / params.reconstructionSpeed);
    shape = follow(shape, nextShape, dt, 0.64f / params.reconstructionSpeed);

    mix.impact = ease(expansion);
    mix.gather = (1 - mix.impact) * ease(returning * 1.15f);
    mix.torsion = (1 - mix.impact - mix.gather) * ease(activity * 1.32f);
    mix.still = std::max(0.0f, 1 - mix.torsion - mix.impact - mix.gather);
    clock += dt * params.motionSpeed * (0.22f + 0.67f * intensity)
        * (0.48f + 0.54f * bands[1] + 0.34f * bands[2] + 0.23f * flux + 0.57f * flash);
}

glm::vec3 Ribbons::spine(float u, int family) const {
    // u runs from -1 to 1 along a strand. The four fields use corresponding
    // material coordinates, so a loose strand stays attached as it reforms.
    const float f = float(family);
    const float k = f * 2.39996323f + seed;
    const float dir = family % 2 ? -1.0f : 1.0f;
    const float t = clock;
    const float p = dir * t * (0.48f + 0.059f * f) + k;
    const float a = k + shape;
    const float drift = std::sin(0.29f*t + seed);
    const float breath = 0.04f * std::sin(4.6f*u + 1.2f*t + f);
    const float size = 0.68f + 0.28f * bands[0] + 0.13f * energy;
    const float n = glm::perlin(vec3(1.8f*u + f, 0.42f*t, seed + 0.17f*shape));
    const float rough = params.turbulence * n;

    vec3 quiet(2.05f*u, 0.18f * std::sin(3.7f*u + 0.68f*t) + 0.14f * drift
        + (0.052f + 0.052f * bands[1]) * std::sin(5.4f*u + p) + breath + 0.04f * rough,
        0.51f * std::cos(k + 2.3f*u) + 0.19f * std::sin(p));
    const vec2 tilt = rotate2(vec2(quiet), 0.12f * std::cos(0.32f*t + shape) - 0.06f);
    quiet.x = tilt.x;
    quiet.y = tilt.y;

    const float theta = 3.0f*u + 0.8f*t + 0.54f*shape;
    const float shear = rough * (0.09f + 0.22f * bands[2] + 0.065f * flux);
    vec3 fold(1.62f*u + 0.52f * std::sin(theta + 1.3f * std::cos(p)) +
        0.31f * std::sin(6.0f*u + a + 0.42f*t) + shear,
        0.41f * std::sin(3.8f*u + k + 0.66f*t) + 0.27f * std::cos(theta - 0.74f*p)
        + 0.27f * std::sin(6.25f*u + 0.75f*p + shape) + shear,
        0.60f * std::sin(4.5f*u + a - 0.44f*t) + 0.28f * std::sin(p + u));
    // Travelling vortices have separate centers and opposite circulation.
    for (float side : {-1.0f, 1.0f}) {
        const vec2 eye(0.56f*side + 0.32f * std::sin(0.6f*t + side + shape),
                       0.32f * std::cos(0.77f*t + 2.1f*side));
        const vec2 d = vec2(fold) - eye;
        const float spin = side * (1.9f + 1.75f*bands[1] + 0.94f*flux) *
            std::exp(-glm::dot(d, d) * (2.6f + 0.56f*fold.z)) * params.turbulence;
        const auto bent = eye + rotate2(d, spin);
        fold = vec3(bent, fold.z + 0.16f * std::sin(spin));
    }
    fold *= size;

    // Converging, braided S-curve. The accumulated shape offset survives a kick.
    const float winding = 5.5f*u + 0.90f*t + k + 0.77f*shape;
    const float radius = (0.055f + 0.27f * std::abs(u)) * (0.74f + 0.2f * std::sin(p));
    const vec2 funnel = rotate2({1.68f*u + 0.22f*std::sin(winding)*u,
        0.44f*std::sin(3.74f*u + 0.66f*std::sin(t*0.62f + shape))
        + radius*std::cos(winding) + 0.10f*rough}, -0.33f * std::sin(0.35f*t + 0.83f*shape));
    const vec3 gather(funnel, radius * 2.2f * std::sin(winding));

    // A radial shock front travels through a curved fan of separate bundles.
    const float r = std::abs(u);
    const float crest = std::exp(-85.0f * (r - front) * (r - front));
    const float yaw = (f + 0.23f * std::sin(k)) * (Tau / (2 * Bundles)) + 0.29f*shape
        + 0.47f*std::sin(4.9f*r + 0.68f*t + k) + dir * r * 0.56f + 0.22f*rough;
    const float reach = u * (1.35f + params.dispersionForce * (0.96f + 0.2f*std::cos(p) + 0.22f*crest));
    const vec2 outward = rotate2({reach, 0.04f*rough}, yaw);
    const vec3 blast(focus + vec2(outward.x * 1.15f, outward.y * 0.72f), 0.75f*u*std::cos(p + 3*u));
    return quiet * mix.still + fold * mix.torsion + blast * mix.impact + gather * mix.gather;
}

void Ribbons::buildPaths() {
    for (int f = 0; f < Bundles; ++f) {
        auto* center = field.data() + f * 3 * Samples;
        for (int i = 0; i < Samples; ++i) {
            const float u = 2.0f*i / Steps - 1;
            center[i] = vec4(spine(u, f), u);
        }

        // Transport a local frame along the spine before applying material
        // twist. This keeps the narrow edge continuous through inflections.
        vec3 up(0,1,0);
        const float k = seed + 2.39996323f * f;
        const float dir = f % 2 ? -1.0f : 1.0f;
        for (int i = 0; i < Samples; ++i) {
            const auto delta = vec3(center[std::min(i+1,Steps)] - center[std::max(i-1,0)]);
            const vec3 tangent = glm::normalize(delta + vec3(1.e-7f, 0, 0));
            if (std::abs(glm::dot(up, tangent)) > 0.999f)
                up = std::abs(tangent.z) < 0.9f ? vec3(0,0,1) : vec3(1,0,0);
            const vec3 b = glm::normalize(glm::cross(tangent, up));
            up = glm::cross(b, tangent);
            const float u = center[i].w;
            const float turn = 4.8f*u + k + dir*clock*(0.7f + f*0.05f) + shape;
            const float twist = turn + (0.6f + bands[1]) * std::sin(3.1f*u + 0.75f*turn)
                + params.turbulence * (0.21f + 0.38f*bands[2]) * std::sin(8.3f*u - clock + k);
            const float fold = 0.66f + 0.33f * std::cos(5.5f*u + 0.7f*k + 0.58f*clock);
            const float width = (0.047f + 0.066f * energy + 0.13f * mix.torsion
                + 0.13f * mix.gather + 0.28f * mix.impact * (0.28f + std::abs(u)))
                * fold * (1.0f + 0.14f * std::sin(k)) * (1 + 0.25f * bands[0]);
            const float c = std::cos(twist), s = std::sin(twist);
            center[Samples + i] = vec4(width * (c*up + s*b), width);
            center[2*Samples + i] = vec4(width * (c*b - s*up), twist);
        }
    }
}

void Ribbons::endFrame(const SceneStep& frame) {
    trailSeconds = frame.controls.light.trailSeconds;
    buildPaths();
}

void Ribbons::draw(int width, int height) {
    paths.loadData(&field.front().x, Samples, 3 * Bundles, GL_RGBA);
    ofEnableBlendMode(OF_BLENDMODE_ADD);
    const float aspect = float(width) / height;
    const float px = 2.0f / height;
    const int count = std::max(8, int(100 * params.fiberDensity));
    const float brightness = (0.28f + 0.46f * activity + 0.26f * energy) *
        (0.62f + 0.38f * intensity);
    auto bind = [&](ofShader& shader) {
        shader.begin();
        shader.setUniformTexture("paths", paths, 0);
        shader.setUniform1f("aspect", aspect);
        shader.setUniform1f("px", px);
        shader.setUniform1f("scale", params.geometryScale);
        shader.setUniform1f("time", clock);
        shader.setUniform1f("seed", seed);
        shader.setUniform1f("light", brightness);
        shader.setUniform1f("force", params.dispersionForce);
        shader.setUniform1f("split", params.fragmentation);
    };
    bind(silk);
    silk.setUniform4f("phases", mix.still, mix.impact, mix.torsion, mix.gather);
    silk.setUniform4f("sound", bands[0], bands[1], bands[2], bands[3]);
    silk.setUniform4f("pulse", flash, front, flux, activity);
    silk.setUniform1f("turbulence", params.turbulence);
    silk.setUniform1i("density", count);
    silk.setUniform1i("layer", 0);
    sheet.drawInstanced(OF_MESH_FILL, Bundles);
    silk.setUniform1i("layer", 1);
    filament.drawInstanced(OF_MESH_FILL, Bundles * count);
    silk.setUniform1i("layer", 2);
    mote.drawInstanced(OF_MESH_FILL, Bundles * count);
    silk.end();

    bind(sparks);
    sparks.setUniform1f("trailSeconds", trailSeconds);
    for (const auto& event : bursts) {
        if (event.power <= 0) continue;
        sparks.setUniform2f("origin", event.origin);
        sparks.setUniform3f("eventData", event.age, event.power, event.spin);
        const int pieces = int((65 + 390 * event.power) * params.fiberDensity);
        if (trailSeconds > 0.0f) {
            sparks.setUniform1i("layer", 3);
            ray.drawInstanced(OF_MESH_FILL, pieces);
        }
        sparks.setUniform1i("layer", 4);
        mote.drawInstanced(OF_MESH_FILL, pieces);
    }
    sparks.end();
}
