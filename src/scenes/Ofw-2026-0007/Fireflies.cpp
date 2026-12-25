#include "Fireflies.h"
#include "Drawing.h"
#include "../../common/AssetPaths.h"
#include "../../common/Settings.h"
#include <fstream>
#include <stdexcept>

using namespace fireflies;

Fireflies::Fireflies() {
    const auto path = assetPaths::scene("Ofw-2026-0007") / "shaders";
    const auto screenVert = assetPaths::sharedShaders() / "screen.vert";
    if (!sky.load(screenVert, path / "sky.frag") ||
        !fracture.load(screenVert, path / "fracture.frag") ||
        !copy.load(screenVert, path / "copy.frag") ||
        !integrate.load(screenVert, path / "integrate.frag") ||
        !swarm.load(path / "swarm.vert", path / "paint.frag") ||
        !paint.load(path / "paint.vert", path / "paint.frag") ||
        !field.load(path / "field.vert", path / "paint.frag"))
        throw std::runtime_error("Cannot compile shaders in " + ofPathToString(path));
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
    framing.clear();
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
        params.audioReactive = config.value("audioReactive",true);
        params.screenEffects = config.value("screenEffects",true);
        params.tearing = readSetting(config,"tearing",1,0,2);
        params.history = readSetting(config,"history",1,0,2);
        params.edgeLight = readSetting(config,"edgeLight",1,0,2);
        params.amberLight = readSetting(config,"amberLight",1,0,2);
        params.grainLight = readSetting(config,"grainLight",1,0,2);
        params.binding = readSetting(config,"binding",1,.35f,2);
        auto response = [](const ofJson& node) {
            FireflyMotion::Mix m;
            auto it = node.find("response");
            if (it!=node.end()) {
                m.impact = readSetting(*it,"impact",1,0,2);
                m.phrase = readSetting(*it,"phrase",1,0,2);
                m.detail = readSetting(*it,"detail",1,0,2);
                m.shake = readSetting(*it,"shake",1,0,2);
            }
            return m;
        };
        params.response = response(config);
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
            cues[i].response = response(entry);
        }
        if (config.contains("framing")) {
            for (const auto& key : config.at("framing")) {
                const float t = key.at("seconds").get<float>();
                if (!std::isfinite(t) || t<0 || t>score.back().seconds ||
                    (!framing.empty() && t<=framing.back().seconds))
                    throw std::runtime_error("Check framing key times");
                framing.push_back({t,{readSetting(key,"distance",1,.8f,2.5f),
                                      readSetting(key,"foreground",0,0,.5f)}});
            }
        }
    } catch (const std::exception& e) {
        framing.clear();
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
    view = framingAt(0);
    seconds = 0;
    lastExposure = -1;
    nextExposure = 0;
    for (auto& e : memory) e.seconds = -1;
    tick = phase = -1;
    sources = {};
    light = controls.intensity;
}

// Use score time so retiming adjacent cues stretches the staging with them.
// Only the perspective changes here. The audio-driven simulation is untouched.
Fireflies::V Fireflies::framingAt(float t) const {
    if (framing.empty()) return {1,0};
    auto b = std::lower_bound(framing.begin(),framing.end(),t,
        [](const FramingKey& k,float at){return k.seconds<at;});
    if (b==framing.begin()) return b->view;
    if (b==framing.end()) return framing.back().view;
    const auto& a=*(b-1);
    return glm::mix(a.view,b->view,ease(a.seconds,b->seconds,t));
}

FireflyMotion::Mix Fireflies::mixAt(float t) const {
    size_t i=1;
    while (i+1<score.size() && score[i].seconds<t) ++i;
    const auto& a=cues[i-1].response;
    const auto& b=cues[i].response;
    const float u=ease(float(score[i-1].seconds),float(score[i].seconds),t);
    const auto& gain=params.response;
    return {gain.impact*glm::mix(a.impact,b.impact,u), gain.phrase*glm::mix(a.phrase,b.phrase,u),
            gain.detail*glm::mix(a.detail,b.detail,u), gain.shake*glm::mix(a.shake,b.shake,u)};
}

void Fireflies::update(const SceneStep& step) {
    if (step.idle) return;
    if (tick<0) {
        auto first = step;
        first.sample=0;
        advanceSwarm(first);
    }
    const float t=scoreTime(double(step.sample)/step.sampleRate);
    static const AudioFeatures silence{};
    if (t<356.2f)
        sound.advance(params.audioReactive ? step.audio : silence,step.dt,t,mixAt(t),params.trebleResponse);
    advanceSwarm(step);
}

Fireflies::V Fireflies::shake() const {
    return params.fixedCamera || !params.screenEffects ? V(0) : V(sound.shakeX,sound.shakeY);
}

void Fireflies::sendMotion(ofShader& shader) const {
    shader.setUniform4f("rhythm",sound.bass,sound.split,sound.high,sound.accent);
    shader.setUniform4f("currents",float(sound.flow),float(sound.weave),float(sound.overtake),sound.activity);
    shader.setUniform4fv("hits",sound.hits.front().data(),int(sound.hits.size()));
    shader.setUniform4fv("notes",sound.notes.front().data(),int(sound.notes.size()));
}

void Fireflies::endFrame(const SceneStep& frame) {
    if (frame.idle) return;
    advanceSwarm(frame);
    released = frame.sample >= 264LL * frame.sampleRate;
    seconds = double(frame.sample) / frame.sampleRate;
    time = scoreTime(seconds);
    view = framingAt(time);
    if (params.fixedCamera) view.x = 1;
    light = frame.controls.intensity * (1 - ease(356.2f, 361.58f, time));
}

void Fireflies::draw(int width, int height) {
    if (light <= 0) return;
    // Frame the same 16:9 shot in the resizable preview and the export.
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    const int w = std::min(width, int(std::round(height * Width)));
    const int h = std::min(height, int(std::round(width / Width)));
    if (params.screenEffects) beginPlate(w,h);
    else glViewport((width-w)/2, (height-h)/2, w, h);
    pixel = 1.f / h;
    ofDisableBlendMode();
    sky.begin();
    sky.setUniform1f("time", time);
    sky.setUniform1i("released", released);
    sky.setUniform2f("shake",shake());
    sky.setUniform1f("light", light);
    sky.setUniform3f("sun",sound.daylight,float(sound.flow),params.amberLight);
    quad.draw();
    sky.end();

    // Pigment absorbs skylight. Radiant motes add light.
    ofEnableAlphaBlending();
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    marks.clear();
    if (time < 60.33f || time >= 318.23f) choir();
    else if (time < 145.18f || (time >= 158.38f && time < 226.26f)) orrery();
    else if (!released) water();
    else seeds();

    // One emitter on both sides of the first handoff. Its screen
    // position follows the same perspective as the newly released grains.
    if (time < 62.1f) {
        const V center(Center,.5f);
        const float depth = 1.f / (view.x-.87f*sources.main.z);
        const float energy = (.82f+.76f*sound.accent)*(1-ease(60.62f,62.1f,time));
        glint(center+(V(sources.main)-center)*depth,.012f*depth,Honey,energy);
    }
    drawSwarm();
    if (marks.getNumVertices()) {
        paint.begin();
        paint.setUniform1f("light", light);
        paint.setUniform2f("shake",shake());
        marks.draw();
        paint.end();
    }
    ofDisableBlendMode();
    if (params.screenEffects) {
        plate.end();
        glViewport((width-w)/2, (height-h)/2, w, h);
        compositePlate();
    }
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
}

void Fireflies::sendTerrain(ofShader& shader) const {
    shader.setUniform3i("terrainGrid",terrainGrid.x,terrainGrid.y,terrainGrid.z);
    shader.setUniform4f("motion",terrainMotion);
    shader.setUniform4f("landing",landing(time));
}

void Fireflies::particles(int mode, int count, float strength, glm::vec4 motion) {
    if (strength <= 0) return;
    field.begin();
    field.setUniform1i("mode", mode);
    field.setUniform1f("time", std::min(time, 356.2f));
    field.setUniform1f("pixel", pixel);
    field.setUniform1f("light", light * strength);
    if (mode==0) sendTerrain(field);
    else field.setUniform4f("motion", motion);
    field.setUniform2f("shake",shake());
    sendMotion(field);
    quad.drawInstanced(OF_MESH_FILL, count);
    field.end();
}

void Fireflies::stamp(V p, V dx, V dy, Material type, C color, float strength) {
    if (strength <= 0) return;
    const V extent = glm::abs(dx) + glm::abs(dy) + glm::abs(shake());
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
    const float t = float(sound.weave);
    const float phase = Tau*hash(id+481);
    const float pulse = .48f+.31f*std::sin(2.67f*t+phase+.72f*std::sin(1.57f*t))
        +.21f*std::sin(5.13f*t+2*phase);
    const float energy = power*(.41f+1.04f*pulse+.29f*sound.accent);
    const float size = r*(1.41f+.32f*pulse+.11f*sound.bass);

    // The lead light breathes as one, even while its surface ripples.
    const bool scatter = id==8 && time>=308.f;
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
        const float shell = (.09f+.91f*std::sqrt(b))*(1+.17f*swell);
        C q(polar(az)*std::sqrt(1-z*z),z);
        const V tilted = turn(V(q.y,q.z),.7f+.31f*std::sin(t*.67f+phase));
        q = C(q.x,tilted.x,tilted.y)*shell;
        const float depth = 1.f/(1.f-.14f*q.z);
        const V center = p+V(q)*size*depth;

        const float radius = .62f*r;
        const float bright = .072f*energy;
        if (scatter) shellGrains[i] = {center,radius,bright};
        else dot(center,radius,glow,bright);
        if (i%12==0) {
            const float halo = scatter ? 1-ease(308.f,313.f,time) : 1.f;
            dot(center,r*3.45f,glow,.024f*energy*halo,Haze);
        }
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
        sendMotion(integrate);
        integrate.setUniform1f("freedom",sound.freedom);
        integrate.setUniform1f("swing",params.swing);
        integrate.setUniform1f("binding",params.binding);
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
    swarm.setUniform2f("framing",view);
    swarm.setUniform3f("sun",sound.daylight,float(sound.flow),params.amberLight);
    swarm.setUniform1f("grainLight",params.grainLight);
    swarm.setUniform1i("fixedCamera",params.fixedCamera);
    sendMotion(swarm);
    swarm.setUniform2f("shake",shake());
    swarm.setUniform1f("freedom",sound.freedom);
    swarm.setUniform2f("gain",params.rippleStrength,params.seedLight);
    if (phase==5 && time>=301.67f) sendTerrain(swarm);
    if (phase==5 && time>=308.f) {
        swarm.setUniform4fv("shellGrains",&shellGrains[0].x,int(shellGrains.size()));
        swarm.setUniform3f("shellColor",shellColor);
    }
    quad.drawInstanced(OF_MESH_FILL,Columns*Rows);
    swarm.end();
}
