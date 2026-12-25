#include "Marbling.h"
#include "../../common/AssetPaths.h"
#include "../../common/Settings.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace {
float smooth(float a, float b, float x) {
    const float u = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return u * u * (3 - 2 * u);
}

float band(const AudioFeatures& audio, int low, int high) {
    if (audio.hzPerBin <= 0) return 0;
    int first = std::max(1, int(std::ceil(low / audio.hzPerBin)));
    int last = std::min(AudioFeatures::BinCount, int(std::ceil(high / audio.hzPerBin)));
    float sum = 0;
    for (int i = first; i < last; ++i) sum += audio.spectrum[i] * audio.spectrum[i];
    return std::sqrt(sum);
}

// The short pitched sound near 00:11.12 has three prominent odd harmonics.
// Require all three to rise together and stand out from their surroundings.
float pulseAttack(const AudioFeatures& audio, std::array<float, 3>& recent, float dt) {
    float attack = 1;
    const float rate = 1 - std::exp(-dt / .060f);
    for (int i = 0; i < 3; ++i) {
        const int hz = 698 * (3 + 2 * i);
        const float tone = band(audio, hz - 94, hz + 94);
        const float wide = band(audio, hz - 328, hz + 328);
        const float side = std::sqrt(std::max(0.f, wide * wide - tone * tone));
        recent[i] += (tone - recent[i]) * rate;
        const float rise = tone - std::max(recent[i], .62f * side);
        attack = std::min(attack, (i == 0 ? .66f : 1.f) * rise);
    }
    return attack;
}
}

Marbling::Marbling() {
    const auto path = assetPaths::scene("Ofw-2026-0004") / "shaders";
    const auto screenVert = assetPaths::sharedShaders() / "screen.vert";
    if (!surface.load(screenVert, path / "surface.frag"))
        throw std::runtime_error("Cannot compile shaders in " + ofPathToString(path));
    screen.setMode(OF_PRIMITIVE_TRIANGLES);
    screen.addVertex({-1, -1, 0});
    screen.addVertex({ 3, -1, 0});
    screen.addVertex({-1,  3, 0});
}

void Marbling::loadTrack(const std::filesystem::path& wav) {
    auto path = wav;
    std::ifstream file(path.replace_extension(".motion.json"));
    settings = {};
    if (!file) return;
    try {
        const auto config = ofJson::parse(file);
        settings.refraction = readSetting(config, "refraction", 1, 0, 2);
        settings.inkDensity = readSetting(config, "inkDensity", 1, .25f, 2);
        settings.reflection = readSetting(config, "reflection", 1, 0, 2);
        settings.pulseStrength = readSetting(config, "pulseStrength", 0, 0, 2);
        settings.splitResponse = config.value("splitResponse", false);
        const auto look = config.value("look", "auto");
        settings.look = look == "sumi" ? 1 : look == "cobalt" ? 2 :
                        look == "vermilion" ? 3 : look == "opal" ? 4 : 0;
        const auto layers = config.value("layers", "both");
        settings.inkOnly = layers == "ink";
        settings.freeze = layers == "fixed";
        settings.freezeAt = readSetting(config, "freezeAt", 0, 0, 406);
    } catch (const std::exception& e) {
        settings = {};
        ofLogWarning("Marbling") << e.what();
    }
}

void Marbling::reset(const SceneControls& controls) {
    motion = {};
    time = 0;
    intensity = controls.intensity;
    seed = controls.seed;
}

void Marbling::update(const SceneStep& step) {
    if (step.idle) return;
    auto& m = motion;
    const auto& a = step.audio;
    const float t = step.seconds;
    auto follow = [dt = step.dt](float& value, float target, float seconds) {
        value += (target - value) * (1 - std::exp(-dt / seconds));
    };

    // Only the slow filters steer the inverse flow map. Integrate on the
    // analyzer's PCM grid, including hops between two rendered frames.
    const float low = a.subBass;
    const float gate = smooth(.045f, .22f, a.shortEnergy) * smooth(2.9f, 3.6f, t);
    const float mid = band(a, 140, 950), highMid = band(a, 950, 4200);
    follow(m.body, mid, 3.8f);
    follow(m.presence, highMid, 3.8f);
    const float contrast = (highMid - m.presence) / (.15f + m.presence)
                         - (mid - m.body) / (.22f + m.body);
    follow(m.phrase, gate * std::tanh(2.8f * contrast), 1.8f);
    follow(m.bass, gate * smooth(.06f, .85f, low), 1.35f);
    follow(m.pressure, m.bass, .56f);
    follow(m.shear, m.phrase, .73f);
    follow(m.normal, low, 2.6f);
    follow(m.recent, low, .088f);
    const float coast = 1 - smooth(401.35f, 405.9f, t);
    m.flow += step.dt * (.49f * gate + .91f * m.bass + .15f * std::abs(m.phrase)) * coast;
    if (!settings.freeze || t <= settings.freezeAt)
        m.ink = {float(m.flow), m.pressure * coast, m.shear * coast, std::min(t, 405.9f)};

    float highRise = 0;
    if (settings.splitResponse) {
        const float high = band(a, 5200, 16000);
        follow(m.highRecent, high, .044f);
        follow(m.highMean, high, .84f);
        highRise = (high - m.highRecent) / (.065f + m.highMean);
        if (highRise < .10f) m.highHit = -1;
    }
    if (settings.pulseStrength > 0) {
        const float attack = pulseAttack(a, m.partials, step.dt);
        if (attack > .032f && gate > .01f && t < 401.35f && t - m.pulseStart > .18f) {
            m.pulseStart = t;
            m.pulseLevel = 0;
        }
        if (t - m.pulseStart < .025f)
            m.pulseLevel = std::max(m.pulseLevel, .45f + .55f * smooth(.032f, .081f, attack));
    }
    if (t >= 401.35f || gate < .01f) return;
    // A bass recovery adds a small echo in the coda.
    if (m.recent < .145f) m.quiet += step.dt;
    else m.quiet = 0;
    const bool recovery = m.quiet > .72f && low > .35f && low > 2.5f * m.recent;
    if (recovery && t > 390.4f && t < 395 && m.echo < 0) {
        m.echo = t;
        m.lastKick = t; // consume this onset, including the following kickOnset hop
        ofLogNotice("Marbling") << "Bass return at PCM frame " << step.sample;
    }

    float kick = 0, tick = 0;
    const float rise = low - .65f * m.recent - .35f * m.normal;
    if (t - m.lastKick > .145f && low > .21f && (a.kickOnset || rise > .255f)) {
        kick = gate * (.28f + .72f * smooth(.08f, .56f, rise));
        m.lastKick = t;
    }
    if (settings.splitResponse) {
        // A hat can ring without a broadband onset. Start immediately, then
        // refine the same impulse over the first 18 ms of its attack.
        const float power = gate * (.26f + .74f * smooth(.18f, 1.15f, highRise));
        if (m.highHit < 0 && t - m.lastTick > .065f && highRise > .23f) {
            m.highHit = m.next;
            tick = power;
            m.lastTick = t;
        } else if (m.highHit >= 0 && t - m.lastTick < .018f) {
            auto& level = m.hits[m.highHit].z;
            level = std::max(level, power);
        }
    } else if (a.transient && t - m.lastTick > .062f && a.spectralFlux > 1.1f) {
        const float edge = smooth(1.35f, 6.0f, a.spectralFlux);
        const float treble = smooth(.02f, .2f, band(a, 5200, 16000));
        tick = gate * (.13f + .64f * edge + .23f * treble);
        m.lastTick = t;
    }
    if (kick > 0 || tick > 0) {
        const float place = .46f * std::sin(1.37f * t + .63f * seed);
        m.hits[m.next] = {t, kick, tick, place};
        m.next = (m.next + 1) % m.hits.size();
    }
}

void Marbling::endFrame(const SceneStep& step) {
    time = step.idle ? time + step.dt : step.seconds;
    intensity = step.controls.intensity;
}

void Marbling::draw(int width, int height) {
    // The same 16:9 field is visible at every output size.
    GLint old[4];
    glGetIntegerv(GL_VIEWPORT, old);
    const int w = std::min(width, int(std::round(height * 16.f / 9)));
    const int h = std::min(height, int(std::round(width * 9.f / 16)));
    glViewport((width - w) / 2, (height - h) / 2, w, h);
    ofDisableBlendMode();
    surface.begin();
    surface.setUniform1f("pixel", 1.f / h);
    surface.setUniform4f("ink", motion.ink);
    surface.setUniform1f("time", time);
    surface.setUniform1f("seed", seed);
    surface.setUniform1f("intensity", intensity);
    surface.setUniform1f("density", settings.inkDensity);
    surface.setUniform1f("refraction", settings.refraction);
    surface.setUniform1f("reflection", settings.reflection);
    surface.setUniform1i("inkOnly", settings.inkOnly);
    surface.setUniform1i("splitResponse", settings.splitResponse);
    surface.setUniform1i("look", settings.look);
    surface.setUniform1f("echoStart", motion.echo);
    surface.setUniform2f("pulse", motion.pulseStart, motion.pulseLevel * settings.pulseStrength);
    surface.setUniform4fv("hits[0]", &motion.hits.front().x, int(motion.hits.size()));
    screen.draw();
    surface.end();
    glViewport(old[0], old[1], old[2], old[3]);
}
