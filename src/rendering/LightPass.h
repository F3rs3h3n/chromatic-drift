#pragma once
#include "ofMain.h"
#include "../common/SceneControls.h"
#include <array>

// The scene writes linear radiance. Resolve history and bloom in linear space,
// then tone-map once into the caller's current target (window or export FBO).
class LightPass {
public:
    void reset();
    void begin(int width, int height);
    void finish(const LightSettings& settings, float elapsed);

private:
    void allocate(int width, int height);
    struct Level { ofFbo x, y; };
    ofFbo source;
    std::array<ofFbo, 2> memory;
    std::array<Level, 5> pyramid;
    ofVboMesh screen;
    ofShader history, blur, composite;
    int front = 0;
    bool clearHistory = true;
};
