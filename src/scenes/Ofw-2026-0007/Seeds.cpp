#include "Fireflies.h"
#include "Drawing.h"

using namespace fireflies;

Fireflies::Sources Fireflies::seedSources(float t) const {
    const float age = t-264.f;
    const float release = ease(264.5f,266.4f,t);
    const float retreat = ease(290.36f,301.67f,t);
    const float pass = ease(273.f,286.f,t);
    const C origin(Pool,0);
    Sources f;
    f.main = glm::mix(origin,C(.39f+.24f*std::sin(.52f*age)+.29f*pass,
        .64f+.17f*std::cos(age*.7f),-.19f+.56f*pass),release);
    f.echo = glm::mix(origin,C(.93f+.36f*std::cos(.43f*age),
        .47f+.23f*std::sin(.59f*age),.24f*std::sin(.47f*age)),release);
    f.distant = glm::mix(origin,C(1.44f+.18f*std::sin(age*.71f)-.11f*pass,
        .28f+.14f*std::cos(.81f*age),-.34f+.25f*pass),release);
    f.main = glm::mix(f.main,C(.46f,.62f,-.19f),retreat);
    f.echo = glm::mix(f.echo,C(.98f,.51f,-.08f),retreat);
    f.distant = glm::mix(f.distant,C(1.39f,.58f,-.14f),retreat);
    f.pan = 7.84f-.72f*(1-ease(301.67f,318.23f,t));
    return f;
}

void Fireflies::seeds() {
    const float age = std::max(0.f,time-264.f);
    const float recede = ease(290.36f,301.67f,time);
    const float aerial = ease(301.67f,309.2f,time)*(1-ease(310.6f,318.23f,time));
    const float glow = params.seedLight*(.92f+.36f*sound.relative)*(1-ease(301.67f,318.23f,time));
    landscape(sources.pan,.96f,aerial,ease(293.7f,311.f,time));
    // The last wave fronts retain their exact positions on the launch frame.
    ripples(264,glow*(1-.65f*recede),age);
    const float contact = std::exp(-4.1f*age)*glow;
    stamp(Pool,{.28f,0},{0,.045f},Haze,Honey,contact);
    glint(Pool,.021f,C(1,.69f,.27f),contact*1.65f,13);

    const float lift = 4*recede*(1-recede);
    const V free = glm::mix(V(sources.echo),V(.84f,.52f),recede)-V(.18f,.34f)*lift;
    const V wander = flutter(time,8)*ease(290.36f,294.5f,time);
    glint(free+wander,.011f,Honey,ease(289.1f,290.36f,time),8);
}
