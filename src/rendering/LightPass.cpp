#include "LightPass.h"
#include "../common/AssetPaths.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
void makeTarget(ofFbo& fbo, int w, int h) {
    ofFboSettings s;
    s.width = w;
    s.height = h;
    s.internalformat = GL_RGBA16F;
    s.textureTarget = GL_TEXTURE_2D;
    s.useDepth = s.useStencil = false;
    s.numSamples = 0;
    s.wrapModeHorizontal = s.wrapModeVertical = GL_CLAMP_TO_EDGE;
    s.minFilter = s.maxFilter = GL_LINEAR;
    fbo.allocate(s);
    if (!fbo.isAllocated()) throw std::runtime_error("HDR framebuffer allocation failed.");
}
}

void LightPass::reset() {
    clearHistory = true;
}

void LightPass::allocate(int width, int height) {
    if (!screen.getNumVertices()) {
        const auto path = assetPaths::sharedShaders();
        const auto vert = path / "screen.vert";
        if (!history.load(vert, path / "history.frag") ||
            !blur.load(vert, path / "blur.frag") ||
            !composite.load(vert, path / "composite.frag"))
            throw std::runtime_error("Cannot compile shaders in " + ofPathToString(path));
        screen.setMode(OF_PRIMITIVE_TRIANGLES);
        screen.addVertex({-1, -1, 0});
        screen.addVertex({3, -1, 0});
        screen.addVertex({-1, 3, 0});
    }
    makeTarget(source, width, height);
    for (auto& fbo : memory) makeTarget(fbo, width, height);
    for (auto& level : pyramid) {
        width = std::max(1, width / 2);
        height = std::max(1, height / 2);
        makeTarget(level.x, width, height);
        makeTarget(level.y, width, height);
    }
    reset();
}

void LightPass::begin(int w, int h) {
    if (source.getWidth() != w || source.getHeight() != h) allocate(w, h);
    ofPushStyle();
    source.begin();
    ofClear(0, 0, 0, 0);
}

void LightPass::finish(const LightSettings& settings, float elapsed) {
    source.end();
    ofDisableBlendMode();
    const float h = source.getHeight();
    if (clearHistory) {
        memory[front].begin();
        ofClear(0, 0, 0, 0);
        memory[front].end();
        clearHistory = false;
    }
    const float retain = settings.trailSeconds > 0
        ? std::exp(-6.0f * elapsed / settings.trailSeconds) : 0;
    memory[1 - front].begin();
    history.begin();
    history.setUniformTexture("radiance", source.getTexture(), 0);
    history.setUniformTexture("previous", memory[front].getTexture(), 1);
    history.setUniform1f("retain", retain);
    screen.draw();
    history.end();
    memory[1 - front].end();
    front = 1 - front;

    const ofTexture* input = &source.getTexture();
    const float radius = settings.bloomRadius * std::max(0.65f, h / 1080.0f);
    for (auto& level : pyramid) {
        auto filter = [&](ofFbo& target, float dx, float dy, bool threshold) {
            target.begin();
            blur.begin();
            blur.setUniformTexture("image", *input, 0);
            blur.setUniform2f("offset", dx, dy);
            blur.setUniform1i("extract", threshold);
            screen.draw();
            blur.end();
            target.end();
            input = &target.getTexture();
        };
        filter(level.x, radius / level.x.getWidth(), 0, &level == &pyramid.front());
        filter(level.y, 0, radius / level.y.getHeight(), false);
    }

    // Nested OF framebuffer passes can restore the window projection.
    // glGetTexImage returns the bottom row first, FFmpeg expects the top.
    GLint target = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &target);
    composite.begin();
    composite.setUniform1i("flipForReadback", target != 0);
    composite.setUniformTexture("radiance", source.getTexture(), 0);
    composite.setUniformTexture("trail", memory[front].getTexture(), 1);
    for (int i = 0; i < int(pyramid.size()); ++i)
        composite.setUniformTexture("glow" + std::to_string(i), pyramid[i].y.getTexture(), i + 2);
    composite.setUniform1f("bloom", settings.bloomStrength);
    composite.setUniform1f("exposure", settings.exposure);
    screen.draw();
    composite.end();
    ofPopStyle();
}
