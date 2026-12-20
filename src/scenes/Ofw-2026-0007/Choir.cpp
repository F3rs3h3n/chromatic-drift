#include "Fireflies.h"
#include "Drawing.h"

using namespace fireflies;

// One moving crest for both the last light and the grains that receive it.
glm::vec4 Fireflies::landing(float t) const {
    const float calm = ease(348.5f,354.47f,t);
    const float settle = ease(354.47f,356.2f,t);
    const float u = std::min(t,356.2f)-354.47f;
    const float x = .80f-.098f*settle+.023f*std::sin(.98f*u)*(1-settle);
    const float y = .60f+.025f*std::sin(1.18f*u+.3f)+.008f*std::cos(1.86f*u);
    return {x,y,calm,settle};
}

void Fireflies::landscape(float pan, float zoom, float aerial, float strength) {
    const float weight = .28f*ease(318.23f,321.f,time)*(1-landing(time).z)*sound.bass;
    terrainMotion = {params.fixedCamera ? 0.f : pan, params.fixedCamera ? 1.f : zoom/view.x, aerial, weight};
    // Until the reprise the departing swarm itself supplies the gold lights.
    terrainGrid = time>=293.7f ? glm::ivec3(960,240,1500) : glm::ivec3(600,180,300);
    const int gold = phase == 5 ? 0 : terrainGrid.z;
    particles(0,terrainGrid.x*terrainGrid.y+gold,strength,terrainMotion);
}

Fireflies::Sources Fireflies::choirSources(float t) const {
    Sources f;
    const float clock = float(sound.flow);
    if (t >= 318.23f) {
        const float glide = ease(318.23f,337.5f,t);
        f.pan = 7.84f-1.18f*glide;
        const float pass = ease(330.f,354.47f,t);
        const float x = 1.48f-1.32f*pass+.068f*std::sin(.54f*clock);
        const float y = .55f+.066f*std::sin(.56f*clock)+.037f*std::cos(.41f*clock);
        f.main = C(V(x,y)+.45f*flutter(clock,4),.1f*std::sin(.52f*clock));
        f.echo = C(V(x+.23f,.49f+.11f*std::cos(1.26f*clock))+.45f*flutter(clock,5),-.23f);
        f.distant = C(V(x-.28f,.48f+.14f*std::sin(.57f*clock))+.45f*flutter(clock,6),-.36f);
        return f;
    }

    f.pan = 7.84f*ease(0,52.8f,t);
    // Each note launches a local hop. Its neighbours follow with a delay.
    const float pull = ease(30.17f,41.f,t);
    V liftNote(0);
    for (const auto& n : sound.notes) {
        const float age = n[0];
        const float rise = ease(0,.095f,age)*(1-ease(.095f,.59f,age));
        liftNote += V(.23f*(n[2]-.5f),-(.12f+.13f*n[3])*params.jumpHeight)*rise*n[1];
    }
    V focus(.75f+.25f*std::sin(.52f*clock),.57f+.072f*std::cos(.88f*clock));
    f.main = C(focus+flutter(clock,1)+liftNote*(1-.34f*pull),-.4f*liftNote.y);
    f.echo = C(V(1.26f+.19f*std::sin(.68f*clock),.47f+.099f*std::cos(clock*.82f))
        +flutter(.72f*clock,2),-.18f);
    f.distant = {.77f+.47f*std::sin(.38f*clock),.68f+.119f*std::cos(.49f*clock),-.36f};
    // The crest hands the same point to the first moving gravity center.
    const float lift = ease(52.8f,60.33f,t);
    f.main = glm::mix(f.main, C(.966f,.10f,0),lift);
    f.main.y -= .135f*std::sin(lift*Tau*.5f);
    f.main += C(flutter(clock,7),0)*(2.4f*lift*(1-lift));
    return f;
}

void Fireflies::choir() {
    const bool reprise = time>=318.23f;
    const float t = std::min(time,356.2f);
    const float zoom = reprise ? .96f+.32f*ease(318.23f,333.f,t)
                               : 1.28f-.38f*ease(30.17f,41.f,t);
    landscape(sources.pan,zoom,0,(reprise ? 1.f : 1-.94f*ease(52.8f,60.33f,t))
        *(1-ease(354.47f,359.22f,time)));
    // The most recent attacks remain separate lights drifting over the hills.
    const float echo = reprise ? ease(337.5f,339.f,t)*(1-ease(351.f,354.47f,t))
                               : (.36f+.64f*ease(30.17f,42.f,t))*(1-ease(52.8f,58.f,t));
    for (const auto& n : sound.notes) {
        const float age=n[0];
        const V location(.18f+1.41f*n[2],.64f-.26f*n[3]);
        const V p = location+.66f*flutter(float(sound.weave),uint32_t(11+54*n[2]))
                  -V(0,.12f*ease(0,.37f,age));
        dot(p,reprise ? .005f : .013f,Honey,3.4f*echo*n[1]*(1-ease(.06f,.71f,age)),Haze);
    }
    if (reprise) {
        const glm::vec4 crest = landing(t);
        const float sink = crest.w;
        const float approach = ease(352.6f,354.47f,t);
        V last = V(crest)+(1-sink)*(V(.054f,-.109f)+.28f*flutter(.74f*t,9));
        last.y += .027f*sink;
        const float after = 1-ease(356.2f,360.8f,time);
        const C reflection = glm::mix(Honey,C(.46f,.85f,.14f),.74f*sink);
        glint(last,.009f*(1-.78f*sink),reflection,approach*after*(1-.89f*sink),9);
    }
}
