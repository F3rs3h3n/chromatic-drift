#include "Fireflies.h"
#include "Drawing.h"

using namespace fireflies;

void Fireflies::ripples(float t,float strength) {
    const float tilt = t<188.f ? .76f-.54f*ease(145.18f,151.4f,t) : .22f;
    particles(1,512*256,strength,{tilt,0,0,0});
}

void Fireflies::water() {
    if (time < 154.18f) particles(3,512*384,1,{});
    // Transfer the sheet to the live 3D strands well before the colour cue.
    ripples(time,params.rippleStrength*(1-ease(256.42f,261.3f,time)));
}
