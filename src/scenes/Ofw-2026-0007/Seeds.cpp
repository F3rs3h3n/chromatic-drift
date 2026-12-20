#include "Fireflies.h"
#include "Drawing.h"

using namespace fireflies;

void Fireflies::seeds() {
    // The same swarm spans the blue and gold passages. Only the viewpoint
    // and the handoff to the green terrain are timed by the score here.
    const float recede = ease(290.36f,301.67f,time);
    const float aerial = ease(301.67f,309.2f,time)*(1-ease(310.6f,318.23f,time));
    const float pan = 7.84f-.72f*(1-ease(301.67f,318.23f,time));
    landscape(pan,.96f,aerial,ease(293.7f,311.f,time));
    const float lift = 4*recede*(1-recede);
    const V free = glm::mix(V(.98f,.51f),V(.84f,.52f),recede)-V(.18f,.34f)*lift;
    const V wander = .54f*flutter(.73f*float(sound.flow),8)*ease(290.36f,294.5f,time);
    glint(free+wander,.0085f,Honey,ease(289.1f,290.36f,time),8);
}
