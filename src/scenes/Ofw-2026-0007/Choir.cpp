#include "Fireflies.h"
#include "Drawing.h"

using namespace fireflies;

// One moving crest for both the last light and the grains that receive it.
glm::vec4 Fireflies::landing(float t) const {
    const float calm = ease(348.5f,354.47f,t);
    const float settle = ease(354.47f,356.2f,t);
    const float u = std::min(t,356.2f)-354.47f;
    const float x = .80f-.18f*settle+.039f*std::sin(1.48f*u)*(1-settle);
    const float y = .60f+.042f*std::sin(1.58f*u+.3f)+.012f*std::cos(2.37f*u);
    return {x,y,calm,settle};
}

void Fireflies::landscape(float pan, float zoom, float aerial, float strength) {
    const float weight = ease(318.23f,321.f,time)*(1-landing(time).z)*sound.bass;
    terrainMotion = {params.fixedCamera ? 0.f : pan, params.fixedCamera ? 1.f : zoom, aerial, weight};
    // Until the reprise the departing swarm itself supplies the gold lights.
    const int gold = phase == 5 ? 0 : 300;
    particles(0, 600*180+gold, strength, terrainMotion);
}

Fireflies::Sources Fireflies::choirSources(float t) const {
    Sources f;
    if (t >= 318.23f) {
        const float glide = ease(318.23f,337.5f,t);
        f.pan = 7.84f-3.2f*glide;
        const float pass = ease(330.f,354.47f,t);
        const float x = 1.48f-1.32f*pass+.12f*std::sin(.72f*t);
        const float y = .55f+.107f*std::sin(.84f*t)+.066f*std::cos(.67f*t);
        f.main = C(V(x,y)+flutter(t,4),.1f*std::sin(.52f*t));
        f.echo = C(V(x+.23f,.49f+.11f*std::cos(1.26f*t))+flutter(t,5),-.23f);
        f.distant = C(V(x-.28f,.48f+.14f*std::sin(.57f*t))+flutter(t,6),-.36f);
        return f;
    }

    const float cycle = std::max(0.f,(std::min(t,52.8f)-.42f)/Phrase);
    const int phrase = int(cycle);
    const float u = cycle-phrase;
    const int count[] = {1,2,1,3,2,3,2};
    const int n = count[std::min(phrase,6)];
    const float travel = ease(.022f,.86f,u);
    f.pan = 1.12f*(phrase+travel);
    const float hop = std::min(float(n),u*Phrase*n/(n==1 ? 2.67f : 4.62f));
    const int leg = int(hop);
    const float flight = hop-leg;
    const float peak = .36f+.23f*hash(phrase*7+leg);
    const float arch = ease(0,peak,flight)*(1-ease(peak,1,flight));
    const float progress = (leg+ease(0,1,flight))/n;
    const float pull = ease(30.17f,41.f,t);
    const float x = .37f+(progress-travel)*(1.33f-.31f*pull);
    const float y = .59f+.089f*std::sin(3.1f*(phrase+progress)+.34f*t)
        -arch*(.125f+.139f/n+.047f*hash(phrase))*params.jumpHeight;
    f.main = C(V(x,y)+flutter(t,1),arch*.12f);
    f.echo = C(V(1.26f+.19f*std::sin(.68f*t),.47f+.099f*std::cos(t*.82f))+flutter(.72f*t,2),-.18f);
    f.distant = {.77f+.47f*std::sin(.38f*t),.68f+.119f*std::cos(.49f*t),-.36f};
    // The crest hands the same point to the first moving gravity center.
    const float lift = ease(52.8f,60.33f,t);
    f.main = glm::mix(f.main, C(.966f,.10f,0),lift);
    f.main.y -= .135f*std::sin(lift*Tau*.5f);
    f.main += C(flutter(t,7),0)*(2.4f*lift*(1-lift));
    return f;
}

void Fireflies::choir() {
    const bool reprise = time>=318.23f;
    const float t = std::min(time,356.2f);
    const float zoom = reprise ? .96f+.32f*ease(318.23f,333.f,t)
                               : 1.28f-.38f*ease(30.17f,41.f,t);
    landscape(sources.pan,zoom,0,(reprise ? 1.f : 1-.94f*ease(52.8f,60.33f,t))
        *(1-ease(354.47f,359.22f,time)));
    if (!reprise) {
        const float cycle = std::max(0.f,(t-.42f)/Phrase);
        const int phrase = int(cycle);
        const float delay = (cycle-phrase)*Phrase - ((phrase==0 || phrase==2) ? 3.05f:5.f);
        if (phrase%3!=2 && t<52.8f)
            dot(V(sources.echo),.012f,Honey,1.48f*ease(0,.32f,delay)*(1-ease(.52f,1.66f,delay)),Haze);
        glint(V(sources.main),.012f,Honey,1+.36f*sound.accent);
    } else {
        for (int j=0; j<4; ++j) {
            const float age = t-(338.1f+j*3.77f);
            V p = V(sources.main)+V(.16f-.12f*j,-.093f*std::sin(ease(0,2,age)*Tau*.5f))
                +.75f*flutter(.72f*t,11+j);
            dot(p,.011f,Honey,1.32f*ease(0,.36f,age)*(1-ease(.75f,2.f,age)),Haze);
        }
        const glm::vec4 crest = landing(t);
        const float sink = crest.w;
        const float approach = ease(352.6f,354.47f,t);
        V last = V(crest)+(1-sink)*(V(.054f,-.109f)+.62f*flutter(t,9));
        last.y += .027f*sink;
        const float after = 1-ease(356.2f,360.8f,time);
        const C reflection = glm::mix(Honey,C(.46f,.85f,.14f),.74f*sink);
        glint(last,.013f*(1-.78f*sink),reflection,approach*after*(1-.89f*sink),9);
    }
}
