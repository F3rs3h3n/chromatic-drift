#include "Fireflies.h"
#include "Drawing.h"

using namespace fireflies;

// Three moving gravity wells. Independent periods make alignments short-lived.
// They have no visible geometry: only the inertia of the grains records the orbit.
Fireflies::Sources Fireflies::orbitSources(float t) const {
    const float a = t-60.33f;
    const float flip = ease(188.55f,210.6f,t);
    const float sink = ease(214.94f,226.26f,t);
    const float drift = params.swing*(1-.91f*sink);
    const float overhead = ease(120.67f,129.5f,t)*(1-ease(145.18f,158.38f,t));
    const float align = std::exp(-sq((t-136.48f)/.93f)) + ease(140,145.18f,t)*overhead;
    const V base(Center+.105f*std::sin(.27f*a)*drift,.49f+.05f*std::cos(.61f*a)*drift);
    auto center = [&](int i) {
        const float periods[] = {.78f,-.493f,.342f};
        const float theta = periods[i]*a+2.034f*i+.68f*std::sin(.46f*a+1.88f*i);
        const float distance = (.36f+.105f*i+.109f*std::sin(a*.32f+2*i))*drift;
        V q = polar(theta)*V(distance,.24f+.079f*std::sin(.29f*a+i));
        q.y += .078f*std::sin(theta*2.3f+i);
        q = turn(q,.39f*std::sin(.37f*a+1.6f*i)+flip*.5f*Tau);
        V p = glm::mix(base+q,V(Center,.5f)+V(.31f,.236f)*polar(theta),align);
        C source(p,.25f*std::cos(theta*1.46f+i)*(1-overhead));
        return glm::mix(source,C(.58f,.566f,0),sink);
    };
    Sources f;
    f.main = center(0);
    f.echo = center(1);
    f.distant = center(2);
    f.main = glm::mix(C(.966f,.10f,0),f.main,ease(60.33f,63.1f,t));
    return f;
}

void Fireflies::orrery() {
    // Keep the outgoing sheet alive while its grains warm and the view closes in.
    if (time>=158.38f && time<162.66f)
        ripples(time,params.rippleStrength*(1-ease(159.52f,162.66f,time)));
    glint(V(sources.main),.012f,Honey,1-ease(60.33f,62.1f,time));
}
