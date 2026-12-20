#include "Fireflies.h"
#include "Drawing.h"

using namespace fireflies;

// Wave sources carry only timing and phase. The sheet itself moves vertically.
void Fireflies::ripples(float t, float strength, float flight) {
    const bool hint = t < 188.f;
    const float age = std::min(t,256.42f) - (hint ? 145.18f : 226.26f);
    const float gather = ease(256.42f,263.4f,t);
    const float settle = ease(263.4f,264.f,t);
    const V origins[] = {{.58f,.59f},{1.32f,.403f},{.68f,.266f}};
    // Skip a reply in the third phrase, then bring the distant pair closer.
    const float offsets[][3] = {{0,1.97f,4.81f},{0,2.56f,4.12f},{0,1.68f,4.64f},{0,2.8f,3.93f}};
    const float scale[] = {1,.69f,.44f};
    for (int i=0; i<3; ++i) {
        int phrase = std::min(3,int(age/Phrase));
        if (phrase>0 && age-phrase*Phrase<offsets[phrase][i]) --phrase;
        const float delay = offsets[phrase][i];
        float dt = age-phrase*Phrase-delay;
        if (i==2 && phrase==2) dt = -1;
        V center = origins[i];
        if (phrase>0) center.x += .39f*std::sin(phrase*2.1f+i*1.9f);
        if (hint && i==0 && !phrase) {
            center = glm::mix(V(Center,.5f),center,ease(0,5,age));
            dt += 1.08f*(1-ease(0,4,age));
        }
        center = glm::mix(center,Pool,gather);
        const float life = phrase==3 ? Phrase : Phrase+offsets[phrase+1][i]-delay;
        const float speed = Phrase/life;
        waves[i] = glm::vec4(center,dt*speed,scale[i]);
    }
    const float tilt = hint ? .76f-.54f*ease(145.18f,151.4f,t) : .22f;
    // One subset of the sheet contracts into the launch positions. Its IDs
    // continue into the 3D flight at the exact release sample.
    if (flight < 0)
        particles(1,512*256,strength,{tilt,gather,settle,flight});
    else
        // The nearest flying particles resolve into eight smaller points.
        particles(2,3*20*336*8,strength,{tilt,gather,settle,flight});
}

void Fireflies::water() {
    // Ink spreads behind the crests during the first descent into night.
    if (time < 154.18f) particles(3,512*384,1,{});
    ripples(time,params.rippleStrength);
}
