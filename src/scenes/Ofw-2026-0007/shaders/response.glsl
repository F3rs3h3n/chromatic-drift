// Shared material coordinates: a fold travels along u, turns into a wave
// across the sheet, and bends the next strand before the wave has settled.
uniform vec4 rhythm;     // bass mass, signed band balance, treble, attack
uniform vec4 currents;   // advected time, curl phase, overtaking phase, activity
uniform vec4 hits[6];    // age, power, longitudinal position, depth
uniform vec4 notes[10];  // age, power, position, treble fraction

// Use the projected centre of each grain. A spark keeps its size and
// opacity as it crosses the frame, and the same falloff follows the ripples.
float particleLight(vec2 center) {
    if (time<60.33 || time>=165.5125) return 1.;
    float amount=smoothstep(60.33,62.1,time)*(1.-smoothstep(164.5,165.5125,time));
    vec2 fromCenter=center*vec2(1.125,2.)-1.;
    return 1.-.33*amount*smoothstep(.28,1.22,length(fromCenter));
}

// The nearest passengers stay with the orbit. The others gradually
// exchange its shared trajectory for independent, much wider paths.
float skyShare(float key) {
    float orbit = smoothstep(60.33,62.5,time)*(1.-smoothstep(144.,147.6,time));
    // Let the wide field gather back onto the filaments before the
    // 01:39 macro crossing, then open a second time behind the lens.
    orbit *= 1.-smoothstep(96.6,98.6,time)*(1.-smoothstep(99.68,103.1,time));
    float inside = smoothstep(159.05,162.66,time)*(1.-smoothstep(165.,171.,time));
    float last = step(318.23,time);
    return (orbit+inside+last)*smoothstep(.035,.68,key);
}

// Individual departure times keep the first orbit fed from the lead light.
// Negative progress means the grain is still inside the light.
float firstFlight(float seed,float pace) {
    float delay=1.23*pow(seed,1.68);
    return (time-60.33-delay)/(.61+.53*pace);
}

// x = constriction, y = transverse kick/recoil, z = detached detail,
// w = a short reflection following the attack. All are local to a bundle.
vec4 folds(float u,float lane,float depth) {
    vec4 result = vec4(0.);
    float inward = smoothstep(188.55,213.,time)*(1.-smoothstep(224.,226.26,time));
    float heavy = smoothstep(211.,218.,time)*(1.-smoothstep(225.85,226.3,time));
    for (int i=0;i<6;++i) {
        vec4 e=hits[i];
        if (e.y<=0. || e.x>1.85) continue;
        float age=e.x-.032*abs(lane)-inward*.132*(.5+.5*depth);
        float travel=age*(.41+.051*lane-.13*heavy);
        float d=u-e.z-travel;
        float reach=.048+.016*rhythm.x+.013*max(age,0.);
        float front=exp(-sq(d/reach));
        float after=exp(-sq((d+.085)/(1.5*reach)));
        float force=e.y*exp(-max(0.,age)*(1.26-.53*heavy))
                   *smoothstep(-.018,.025,age)*(1.-smoothstep(1.38,1.85,age));
        float side=e.w<.5 ? -1. : 1.;
        result.x+=force*front;
        result.y+=force*side*(1.52*front-.83*after*cos(6.*age));
    }
    for (int i=0;i<10;++i) {
        vec4 n=notes[i];
        if (n.y<=0. || n.x>.96) continue;
        float age=n.x-.046*abs(lane);
        float d=u-(.115+.71*n.z)-age*(.19+.08*lane);
        float pick=n.y*exp(-sq(d/(.052+.042*n.x)))*smoothstep(-.012,.026,age);
        result.z+=pick*(.25+.93*n.w)*exp(-2.65*n.x)*(1.-smoothstep(.62,.96,n.x));
        result.w+=pick*exp(-9.*n.x);
    }
    return vec4(min(1.,result.x),clamp(result.y,-1.38,1.38),min(1.4,result.z),result.w);
}

// All wave sources are surviving impulses, including those born in the
// apricot orbit. The signed height is retained when the camera comes back.
vec3 wavesAt(vec2 xz) {
    float deep = 1.-smoothstep(225.7,226.5,time)+smoothstep(255.7,257.,time);
    vec3 field = vec3(0.);
    for (int i=0; i<16; ++i) {
        bool kick=i<6;
        vec4 e = kick ? hits[i] : notes[i-6];
        if (e.y<=0. || e.x>(kick ? 2.2 : 1.42)) continue;
        vec2 center = vec2(.18+1.41*e.z,(e.w-.5)*1.23);
        vec2 q = xz-center;
        float age = e.x;
        float d = length(q)*(1.+.055*sin(7.*q.y+4.*q.x+currents.y*.74));
        float width = kick ? .098+.09*age : .054+.093*age;
        float front = d-(kick ? .51 : .32+.087*e.w)*age;
        float packet=exp(-sq(front/width))*e.y*smoothstep(0.,.056,age);
        packet*=kick ? deep*(1.-smoothstep(.74,2.2,age)) :
                       (.52+.66*e.w)*(1.-smoothstep(.26,1.42,age));
        float angle=front*(kick ? 23. : 32.+12.*e.w)+2.7*q.x-1.4*q.y;
        field.x+=packet*cos(angle)*(kick ? .131 : .101);
        field.y+=packet*(.13+.94*pow(.5+.5*cos(angle+.83),3.));
        field.z+=packet*sin(angle+.53*e.w);
    }
    return field;
}
