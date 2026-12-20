#include "Fireflies.h"
#include "Drawing.h"
#include "../../common/Settings.h"
#include <fstream>
#include <stdexcept>

using namespace fireflies;

Fireflies::Fireflies() {
    const auto path = ofFilePath::getCurrentExeDirFS() / "data/shaders/fireflies";
    if (!sky.load(path / "../light/screen.vert", path / "sky.frag") ||
        !integrate.load(path / "../light/screen.vert", path / "integrate.frag") ||
        !swarm.load(path / "swarm.vert", path / "paint.frag") ||
        !paint.load(path / "paint.vert", path / "paint.frag") ||
        !field.load(path / "field.vert", path / "paint.frag"))
        throw std::runtime_error("Cannot compile shaders in bin/data/shaders/fireflies.");
    ofFboSettings target;
    target.width = Columns;
    target.height = Rows;
    target.internalformat = GL_RGBA32F;
    target.numColorbuffers = 2;
    target.numSamples = 0;
    target.useDepth = target.useStencil = false;
    target.textureTarget = GL_TEXTURE_2D;
    target.minFilter = target.maxFilter = GL_NEAREST;
    for (auto& buffer : state) {
        buffer.allocate(target);
        if (!buffer.isAllocated()) throw std::runtime_error("Cannot allocate particle state.");
    }
    quad.setMode(OF_PRIMITIVE_TRIANGLE_STRIP);
    for (float y : {-1.f, 1.f})
        for (float x : {-1.f, 1.f}) quad.addVertex({x, y, 0});
    marks.setMode(OF_PRIMITIVE_TRIANGLES);
    marks.setUsage(GL_STREAM_DRAW);
}

void Fireflies::loadTrack(const std::filesystem::path& wav) {
    cues = score;
    params = {};
    auto path = wav;
    std::ifstream file(path.replace_extension(".motion.json"));
    if (!file) return;
    try {
        const auto config = ofJson::parse(file);
        params.jumpHeight = readSetting(config, "jumpHeight", 1, 0.5f, 1.4f);
        params.swing = readSetting(config, "swing", 1, 0, 1.5f);
        params.rippleStrength = readSetting(config, "rippleStrength", 1, 0.2f, 2);
        params.seedLight = readSetting(config, "seedLight", 1, 0.2f, 2);
        params.trebleResponse = readSetting(config, "trebleResponse", 1, 0, 2);
        params.fixedCamera = config.value("fixedCamera", false);
        const auto& list = config.at("cues");
        if (list.size() != score.size()) throw std::runtime_error("Incomplete cue list");
        for (size_t i = 0; i < cues.size(); ++i) {
            const auto& entry = list.at(i);
            const double s = entry.at("seconds").get<double>();
            const bool fixed = i == 0 || i + 1 == score.size() || score[i].seconds == 264;
            if (entry.at("name") != score[i].name || !std::isfinite(s) ||
                (i && s <= cues[i - 1].seconds) || (fixed && s != score[i].seconds))
                throw std::runtime_error("Check cue order and fixed times (start, release, end)");
            cues[i].seconds = s;
        }
    } catch (const std::exception& e) {
        cues = score;
        ofLogWarning("Fireflies") << e.what() << " - using original timing";
    }
}

// Retiming a cue stretches its two adjacent shots, including subsidiary gestures.
float Fireflies::scoreTime(double seconds) const {
    for (size_t i = 1; i < cues.size(); ++i) {
        if (seconds > cues[i].seconds) continue;
        const double u = (seconds - cues[i-1].seconds) / (cues[i].seconds - cues[i-1].seconds);
        return float(score[i-1].seconds + u * (score[i].seconds - score[i-1].seconds));
    }
    return float(score.back().seconds);
}

void Fireflies::reset(const SceneControls& controls) {
    time = 0;
    released = false;
    sound = {};
    tick = phase = -1;
    sources = {};
    light = controls.intensity;
}

void Fireflies::update(const SceneStep& step) {
    if (step.idle) return;
    if (step.sample >= cues[cues.size()-2].seconds * step.sampleRate) {
        // Freeze the sound response, but keep the tick current across the fade.
        // A sparse offline draw must not look like a missing preview interval.
        advanceSwarm(step);
        return;
    }
    const auto& a = step.audio;
    auto follow = [&](float& value, float target, float seconds) {
        value += (target - value) * (1 - std::exp(-step.dt / seconds));
    };
    const float gate = ease(0.045f, 0.21f, a.shortEnergy);
    follow(sound.bass, (0.78f * a.energy[0] + 0.32f * a.kick) * gate, 0.135f);
    const float mids = (0.45f * a.energy[1] + 0.55f * a.energy[2]) * gate;
    follow(sound.mid, mids, 0.19f);
    follow(sound.accent, sat(3.8f * (mids - sound.mid)), 0.058f);
    follow(sound.sharp, a.hitStrength * gate, 0.03f);
    sound.kick = std::max(a.kick*gate,sound.kick*std::exp(-step.dt/.074f));
    follow(sound.flux, sat(.095f*a.spectralFlux)*gate, .047f);
    follow(sound.sustain, ease(.08f,.74f,a.longEnergy),.48f);

    // The analyzer's normalized treble envelope adapts too quickly for the chorus.
    // Integrate the unnormalized bins and hold the pre-impact reference through it.
    float power = 0;
    const int first = int(std::ceil(6000.f / a.hzPerBin));
    const int end = std::min(AudioFeatures::BinCount, int(std::ceil(16000.f / a.hzPerBin)));
    for (int i = first; i < end; ++i) power += sq(a.spectrum[i]);
    const float level = std::sqrt(power);
    if (step.sample < 264LL * step.sampleRate)
        follow(sound.reference, level, 4.0f);
    const float relative = level / std::max(0.018f, sound.reference);
    const float treble = gate * ease(0.006f, 0.035f, level) * params.trebleResponse;
    follow(sound.relative, treble * ease(0.7f, 2.25f, relative), 0.085f);
    follow(sound.high, treble * a.energy[3], 0.044f);
    advanceSwarm(step);
}

void Fireflies::endFrame(const SceneStep& frame) {
    if (frame.idle) return;
    advanceSwarm(frame);
    released = frame.sample >= 264LL * frame.sampleRate;
    time = scoreTime(double(frame.sample) / frame.sampleRate);
    light = frame.controls.intensity * (1 - ease(356.2f, 361.58f, time));
}

void Fireflies::draw(int width, int height) {
    if (light <= 0) return;
    // Frame the same 16:9 shot in the resizable preview and the export.
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    const int w = std::min(width, int(std::round(height * Width)));
    const int h = std::min(height, int(std::round(width / Width)));
    glViewport((width-w)/2, (height-h)/2, w, h);
    pixel = 1.f / h;
    ofDisableBlendMode();
    sky.begin();
    sky.setUniform1f("time", time);
    sky.setUniform1i("released", released);
    sky.setUniform1f("light", light);
    quad.draw();
    sky.end();

    // Pigment absorbs skylight in the apricot section. Radiant motes add light.
    ofEnableAlphaBlending();
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    marks.clear();
    if (time < 60.33f || time >= 318.23f) choir();
    else if (time < 145.18f || (time >= 158.38f && time < 226.26f)) orrery();
    else if (!released) water();
    else seeds();

    drawSwarm();
    if (marks.getNumVertices()) {
        paint.begin();
        paint.setUniform1f("light", light);
        marks.draw();
        paint.end();
    }
    ofDisableBlendMode();
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
}

void Fireflies::particles(int mode, int count, float strength, glm::vec4 motion) {
    if (strength <= 0) return;
    field.begin();
    field.setUniform1i("mode", mode);
    field.setUniform1f("time", std::min(time, 356.2f));
    field.setUniform1f("pixel", pixel);
    field.setUniform1f("light", light * strength);
    field.setUniform4f("motion", motion);
    if (mode == 0) field.setUniform4f("landing", landing(time));
    else field.setUniform4fv("waves", &waves[0].x, int(waves.size()));
    field.setUniform4f("sound", sound.bass, sound.high, sound.sharp, sound.relative);
    quad.drawInstanced(OF_MESH_FILL, count);
    field.end();
}

void Fireflies::stamp(V p, V dx, V dy, Material type, C color, float strength) {
    if (strength <= 0) return;
    const V extent = glm::abs(dx) + glm::abs(dy);
    if (p.x < -extent.x || p.x > Width+extent.x || p.y < -extent.y || p.y > 1+extent.y) return;
    const ofFloatColor rgba(color.x, color.y, color.z, strength);
    static constexpr V corners[] = {{-1,-1}, {1,-1}, {-1,1}, {-1,1}, {1,-1}, {1,1}};
    for (auto uv : corners) {
        marks.addVertex({p + uv.x * dx + uv.y * dy, float(type)});
        marks.addTexCoord(uv);
        marks.addColor(rgba);
    }
}

void Fireflies::dot(V p, float radius, C color, float power, Material type) {
    if (radius <= 0 || power <= 0) return;
    const float r = std::max(radius, pixel * 1.12f);
    stamp(p, {r,0}, {0,r}, type, color, power * std::pow(radius/r, 1.55f));
}

void Fireflies::glint(V p, float r, C color, float power, uint32_t id) {
    if (power<=0 || r<=0) return;
    const float t = std::min(time,356.2f);
    const float phase = Tau*hash(id+481);
    const float pulse = .48f+.31f*std::sin(2.67f*t+phase+.72f*std::sin(1.57f*t))
        +.21f*std::sin(5.13f*t+2*phase);
    const float energy = power*(.41f+1.04f*pulse+.29f*sound.accent);
    const float size = r*(1.41f+.32f*pulse+.11f*sound.bass);

    // The lead light breathes as one, even while its surface ripples.
    // Only the launch flash has independently sparkling grains.
    const bool lead = id==0 || id==8 || id==9;
    const bool scatter = id==8 && t>=308.f;
    const float warmth = sat(.16f+.72f*pulse+.12f*sound.high);
    const C gold = glm::mix(C(1,.16f,.008f),color,.42f+.58f*warmth);
    const C glow = glm::mix(gold,C(1,.84f,.47f),.80f*ease(.30f,.97f,warmth));
    if (scatter) shellColor = glow;
    for (uint32_t i=0; i<shellGrains.size(); ++i) {
        const uint32_t seed = i+id*821;
        const float a=hash(seed+89), b=hash(seed+719), c=hash(seed+1579);
        const float spin = t*(.82f+.74f*b)+phase;
        const float az = Tau*a+spin+.47f*std::sin(1.68f*t+5*c);
        const float z = .91f*(2*c-1)+.085f*std::sin(2.8f*t+17*b);
        const float swell = std::sin(3*az+4*z-2.32f*t)+.57f*std::sin(5*az-5*z+1.62f*t);
        const float drift = .5f+.5f*std::cos(1.96f*t+37*a);
        const float shell = lead ? (.09f+.91f*std::sqrt(b))*(1+.17f*swell)
                                 : .44f+.57f*std::sqrt(b)+.23f*swell;
        const float escape = !lead && i%6==0 ? 1.36f*sq(drift) : 0.f;
        C q(polar(az)*std::sqrt(1-z*z),z);
        const V tilted = turn(V(q.y,q.z),.7f+.31f*std::sin(t*.67f+phase));
        q = C(q.x,tilted.x,tilted.y)*(shell+escape);
        const float depth = 1.f/(1.f-.14f*q.z);
        const V center = p+V(q)*size*depth;

        if (lead) {
            // Overlap broad footprints to fill the volume without isolated tips.
            const float radius = .62f*r;
            const float bright = .072f*energy;
            if (scatter) shellGrains[i] = {center,radius,bright};
            else dot(center,radius,glow,bright);
            if (i%12==0) {
                const float halo = scatter ? 1-ease(308.f,313.f,t) : 1.f;
                dot(center,r*3.45f,glow,.024f*energy*halo,Haze);
            }
            continue;
        }

        const float heat = sat(.36f*pulse+.41f*drift+.19f*swell+.23f*sound.high);
        const C amber = glm::mix(C(1,.102f,.009f),color,.32f+.68f*heat);
        const C hue = glm::mix(amber,C(1,.875f,.56f),ease(.36f,.92f,heat));
        const float bright = energy*(.19f+1.82f*sq(heat)+.37f*a)*depth;
        const float radius = r*(.064f+.133f*hash(seed+102))*depth;
        dot(center,radius,hue,bright);
        if (i%12==0) dot(center,r*(2.7f+1.8f*b),hue,.043f*bright,Haze);
    }
}

void Fireflies::advanceSwarm(const SceneStep& step) {
    // Advance at a fixed rate from the PCM clock, independent of the draw FPS.
    // Cap catch-up after a long preview stall. Offline analysis visits every tick.
    const int64_t target = step.sample * 60 / step.sampleRate;
    if (target <= tick) return;
    if (target-tick > 60) {
        tick = target-1;
        phase = -1;
    }
    ofPushStyle();
    ofDisableBlendMode();
    while (tick < target) {
        const float t = scoreTime(double(++tick) / 60.);
        if (t >= 356.2f) {
            tick = target;
            break;
        }
        const int next = t < 60.33f ? 0 : t < 145.18f ? 1 : t < 158.38f ? 2 :
                         t < 226.26f ? 3 : tick < 264*60 ? 4 : t < 318.23f ? 5 : 6;
        const float lastPan = sources.pan;
        if (next == 0 || next == 6) sources = choirSources(t);
        else if (next == 1 || next == 3) sources = orbitSources(t);
        else if (next == 5) sources = seedSources(t);
        else sources = {};
        auto& dest = state[1-front];
        dest.begin();
        dest.activateAllDrawBuffers();
        integrate.begin();
        integrate.setUniformTexture("locations",state[front].getTexture(0),0);
        integrate.setUniformTexture("speeds",state[front].getTexture(1),1);
        integrate.setUniform1i("phase",next);
        integrate.setUniform1i("entering",phase!=next);
        integrate.setUniform1i("initialize",phase<0);
        integrate.setUniform1i("tick",int(tick));
        integrate.setUniform1f("time",t);
        integrate.setUniform1f("scroll",phase==next && !params.fixedCamera ? sources.pan-lastPan : 0.f);
        integrate.setUniform3f("lead",sources.main);
        integrate.setUniform3f("echo",sources.echo);
        integrate.setUniform3f("distant",sources.distant);
        // A preview can receive its first audio hop before it draws sample zero.
        // Keep the initial state identical in both orders.
        integrate.setUniform4f("music", tick == 0 ? glm::vec4(0) :
            glm::vec4(sound.bass, sound.accent, sound.sharp, sound.high));
        integrate.setUniform4f("drive", tick == 0 ? glm::vec4(0) :
            glm::vec4(sound.kick, sound.mid, sound.flux, sound.sustain));
        quad.draw();
        integrate.end();
        dest.end();
        front = 1-front;
        phase = next;
    }
    ofPopStyle();
}

void Fireflies::drawSwarm() {
    if (phase < 0 || time>=356.2f) return;
    swarm.begin();
    swarm.setUniformTexture("locations",state[front].getTexture(0),0);
    swarm.setUniformTexture("speeds",state[front].getTexture(1),1);
    swarm.setUniform1i("phase",phase);
    swarm.setUniform1f("time",time);
    swarm.setUniform1f("pixel",pixel);
    swarm.setUniform1f("light",light);
    swarm.setUniform1i("fixedCamera",params.fixedCamera);
    swarm.setUniform1f("sustain",sound.sustain);
    swarm.setUniform4f("music",sound.high,sound.relative,sound.sharp,sound.accent);
    swarm.setUniform2f("gain",params.rippleStrength,params.seedLight);
    if (phase==5 && time>=308.f) {
        swarm.setUniform4f("motion",terrainMotion);
        swarm.setUniform4f("sound",sound.bass,sound.high,sound.sharp,sound.relative);
        swarm.setUniform4fv("shellGrains",&shellGrains[0].x,int(shellGrains.size()));
        swarm.setUniform3f("shellColor",shellColor);
    }
    quad.drawInstanced(OF_MESH_FILL,Columns*Rows);
    swarm.end();
}
