#version 330 core
// One fixed 1/60 s integration step. Ping-pong avoids order dependence:
// both members of a pair sample the same previous state.
uniform sampler2D locations, speeds;
uniform bool initialize, entering;
uniform int tick, phase;
uniform float time, scroll;
uniform vec3 lead, echo, distant;
uniform float freedom, swing, binding;
layout(location=0) out vec4 nextPosition;
layout(location=1) out vec4 nextVelocity;

const float dt=1./60., tau=6.283185307;

float hash(uint seed) {
    seed = seed*747796405u+2891336453u;
    seed = ((seed >> ((seed >> 28u) + 4u)) ^ seed)*277803737u;
    return float((seed >> 22u) ^ seed)/4294967296.;
}
vec3 sphere(float a,float z) {
    return vec3(vec2(cos(a),sin(a))*sqrt(max(0.,1.-z*z)),z);
}
float sq(float x) { return x*x; }

// Analytic curl of a band-limited vector potential. Each Fourier component
// has a velocity perpendicular to its wave vector, hence zero divergence.
vec3 curlNoise(vec3 p,float t) {
    vec4 waves=vec4(dot(p,vec3(1.1,.64,-.58)), dot(p,vec3(-.72,1.3,.87)),
                    dot(p,vec3(1.35,-1.1,.43)),dot(p,vec3(.44,.91,1.63)));
    vec4 c=cos(waves+t*vec4(.61,-.46,.83,-.73)+vec4(2.7,.4,1.8,4.1));
    return (c.x*vec3(.64,-1.1,0.)+c.y*vec3(.87,0.,.72)
           +c.z*vec3(0.,.43,1.1)+c.w*vec3(-.91,.44,0.))*.54;
}

#pragma include "response.glsl"

// Independent anchors in a deep volume, bent by two scales of curl.
// Deform the volume unevenly so the field has pockets of dust and open sky.
// Pulses propagate by world position rather than particle age.
vec3 skyPath(uint id,float clock) {
    vec3 key=vec3(hash(id+115u),hash(id+807u),hash(id+2521u));
    vec3 q=(key-.5)*vec3(4.14,2.48,1.26);
    float t=.33*clock+.29*sin(.58*clock+tau*hash(id+675u));
    vec3 drift=curlNoise(1.62*q,t);
    vec3 fold=curlNoise(4.1*q+1.27*drift,t*1.48);
    q+=.36*drift+.117*fold;
    float ripple=sin(5.6*q.x+3.1*q.z+.71*clock);
    float tide=.5+.5*cos(.34*clock+.61*currents.z);
    q.y*=.68+.32*tide;
    q.y+=.18*ripple+.072*sin(9.*q.x+5.*q.y-.46*clock);
    q.xy+=.18*vec2(sin(.49*clock+1.4*q.z),cos(.29*clock+2.1*q.x));
    return vec3(.889,.5,0.)+q;
}

// Each strand peels off on its own clock. Bend material coordinates
// before the spring update, so a torn filament keeps its momentum.
vec3 unravel(float along,float depth,float thread,float core,vec3 grain) {
    float t=time-226.26;
    uint bundle=uint(round(8.*thread+8.));
    float seed=hash(bundle+1103u);
    float delay=.54*seed+.16*sin(10.*along+17.*seed)+.12*depth;
    float age=max(0.,t-max(0.,delay));
    float open=smoothstep(0.,.79+.48*seed,age)*(1.-smoothstep(2.17,4.62,t));
    float strand=along+.054*thread+.017*sin(6.7*depth+9.*along);
    vec2 bend=vec2(0.);
    for (int i=0;i<6;++i) {
        vec4 n=notes[i];
        if (n.y<=0. || n.x>1.18) continue;
        float dx=strand-n.z;
        float lag=n.x-.56*abs(dx)-.095*depth;
        float envelope=smoothstep(0.,.078,lag)*(1.-smoothstep(.08,.55,lag));
        float angle=lag*(15.+6.*n.w)+6.3*seed;
        bend+=n.y*envelope*exp(-1.65*abs(dx))*vec2(sin(angle),cos(angle));
    }

    // A broad current splits into back-eddies at the shear lines. Most
    // grains travel in ropes, a few tear away into the gaps between them.
    vec3 q=vec3(7.1*strand,4.3*seed+.44*depth,2.6*thread);
    vec3 flow=curlNoise(q,1.73*age+currents.x);
    vec3 curl=curlNoise(1.82*q+1.65*flow,2.47*age+currents.y);
    vec3 fray=curlNoise(4.1*q+2.83*curl+grain*(.22+core*core),3.4*age);
    vec3 tumble=.84*flow+.57*curl+(.08+.58*pow(core,5.))*fray;
    tumble.xy+=vec2(.93*(along-.5),.31*thread);
    tumble+=vec3(1.12*bend.x,1.41*bend.y,.96*bend.x);
    return open*vec3(.26,.168,.245)*tumble;
}

// A material curve is a moving constraint, not a projection of the particle.
// Its three lanes turn at different speeds. At low mid-band contrast they
// share one spine. A stronger upper band unzips some lanes in reverse.
vec3 stream(float u,float lane,float separation,float thread,float song) {
    float clock=currents.x, spin=currents.y;
    float top=smoothstep(120.67,129.,time)*(1.-smoothstep(145.18,158.38,time));
    float invert=smoothstep(188.55,210.6,time);
    float macro=smoothstep(94.27,102.,time)*(1.-smoothstep(120.67,129.,time));
    float a=2.*u-1.;
    float sweep=lane*separation;
    float l=.62*clock+.44*sin(.47*spin)+sweep*(.93+1.33*sin(.85*currents.z));
    float fold=2.73*a+.61*sin(l+4.2*a)+.38*sin(.86*spin-2.83*a);
    float crossFlow=fold+sweep*.89+thread*(.04+.12*separation);
    float phi=.59*l+crossFlow+1.12*sin(1.42*fold-.54*clock);
    vec3 q=vec3(.57*a+.27*sin(phi)+.21*cos(1.85*fold+.63*l),
        .183*sin(crossFlow+.73*l)+.139*cos(phi*1.46-.52*l),
        .22*sin(crossFlow*.91-.35*l));
    float twist=.43*sin(clock*.41)+.21*cos(clock*.77)+3.14159*invert;
    q.xy=mat2(cos(twist),sin(twist),-sin(twist),cos(twist))*q.xy;
    q.y+=top*.15*sin(5.8*a+l+lane);
    q.z*=1.-.79*top;
    vec3 well=lane<-.5 ? lead : lane<.5 ? echo : distant;
    vec3 center=vec3(.889,.47,0.);
    vec3 orbit=center+q*(.83+.21*macro+.32*separation)*swing
               +(.08+.58*separation)*(well-center);
    // A long, still legible thread bridges the blue and gold shots.
    // No knot at the centre, no special trajectory when the colour changes.
    float phase=.73*clock+.41*sin(.59*spin);
    float coil=4.3*a+.6*sin(phase+4.4*a)+phase;
    vec3 strand=vec3(.886+.83*a+.11*sin(coil*1.27+spin),
                     .51+.15*sin(coil)+.085*cos(6.2*a-.81*phase),
                     .128*cos(coil+.24*spin));
    strand+=sweep*vec3(.112*sin(phase+a),.16*cos(phase+4.1*a),.21*sin(2.*a-phase));
    strand.y+=.068*sin(7.*a+.52*spin)*sin(currents.z+3.*a);
    return mix(orbit,strand,song);
}

void main() {
    ivec2 cell=ivec2(gl_FragCoord.xy);
    uint id=uint(cell.y*textureSize(locations,0).x+cell.x);
    vec4 pos=initialize ? vec4(0.) : texelFetch(locations,cell,0);
    vec4 vel=initialize ? vec4(0.) : texelFetch(speeds,cell,0);
    vec3 p=pos.xyz, v=vel.xyz;
    float clock=currents.x, energy=currents.w;
    float family=hash(id/2u+741u);
    float lane=family<.44 ? -1. : family<.77 ? 0. : 1.;
    float b=hash(id+9721u), k=hash(id+129u), a=hash(id+613u);
    float core=hash(id+371u);
    float separation=smoothstep(-.68,.92,rhythm.y)*smoothstep(.05,.26,energy);
    float fog=pow(hash(id+24312u),3.);
    float bass=rhythm.x;
    bool choir=phase==0 || phase==6;
    bool orbit=phase==1 || phase==3;
    bool seeds=phase==5;
    // Keep the same IDs and momentum across the colour cue and both
    // wave handoffs. Only the choir and the first orbit need fresh emitters.
    bool reset=initialize || (entering && (choir || phase==1));
    float life=reset ? 2.65+2.28*k : vel.w;
    float speed=(.008+energy+.38*rhythm.w)*(.88+.19*lane+.17*rhythm.y*lane);
    float age=reset ? life*hash(id+452u) : pos.w+dt*speed;
    if (seeds && time>=308. && !reset) {
        v=(v+.082*dt*curlNoise(3.7*p,clock))*exp(-1.52*dt);
        nextPosition=vec4(p+dt*v,pos.w);
        nextVelocity=vec4(v,life);
        return;
    }
    bool birth=reset || age>=life;
    if (age>=life) age-=life;
    float u=age/life;
    float sky=skyShare(hash(id+3472u));
    vec3 randomDir=sphere(tau*a,1.98*b-.99);

    if (choir) {
        vec3 src=lane<-.5 ? lead : lane<.5 ? echo : distant;
        float dir=phase==6 ? -1. : 1.;
        if (birth) {
            uint seed=id+uint(tick)*15823u;
            vec3 ray=sphere(tau*hash(seed+831u),2.*hash(seed+321u)-1.);
            p=src+ray*(.006+.057*k*k);
            v=(vec3(.115*dir,-.085,0.)+ray*(.036+.121*k))*energy;
            // In the return, emit across a small volume. A single source
            // would leave a solid streak as the distant particles slow down.
            if (phase==6) {
                p+=ray*(.022+.089*sqrt(a));
                v=.72*v+.046*randomDir;
            }
            if (reset) p+=age*v*.27;
        }
        if (phase==6 && sky>0.) {
            vec3 farPoint=skyPath(id,clock);
            if (birth) p=mix(p,farPoint,sky);
            v+=dt*sky*(farPoint-p)*1.7;
        }
        p.x-=scroll*(.92+.45*p.z)*(1.-.94*sky);
        vec4 wave=folds(p.x/1.778,lane,p.z);
        if (phase==6) wave.xyz*=.29;
        float crest=.56+.132*sin(4.*p.x+clock)+.09*sin(7.*p.x-2.66*p.z-clock*.64);
        vec3 force=curlNoise(5.*p,clock)*(.17+.28*rhythm.z)+vec3(dir*.09,(crest-p.y)*2.,-.52*p.z);
        force+=vec3(-.73*wave.y,2.46*wave.y,1.24*wave.x);
        force+=(src-p)*wave.x*3.6+wave.z*(2.4*randomDir+vec3(.3,-2.5,0.));
        v=(v+dt*force*(.02+energy)*(1.-.94*sky))*exp(-dt*(1.65-.57*bass+(phase==6 ? .65 : 0.)));
        p+=dt*v;
    } else {
        float song=smoothstep(256.42,261.21,time);
        float macro=smoothstep(94.27,103.,time)*(1.-smoothstep(120.67,129.,time));
        float top=smoothstep(120.67,129.,time)*(1.-smoothstep(145.18,158.38,time));
        float inside=smoothstep(158.38,163.,time)*(1.-smoothstep(188.55,206.,time));
        float thread=(floor(17.*family)-8.)*.125;
        float depth=sin(5.7*u+lane+currents.y*.51);
        float backwards=smoothstep(.41,.94,core)*separation;
        float lag=lane*(.063+.12*top)+.071*depth;
        float path=mix(u,1.-u,backwards);
        path+=sin(3.14159*u)*(.083*sin(currents.z+lag*7.)+.04*lane*rhythm.y);
        vec4 mark=folds(path,lane,depth);
        // Keep part of the split hanging behind the front, like a broken joint.
        float shear=0.;
        for (int j=0;j<6;++j) {
            vec4 h=hits[j];
            float ageAtLayer=h.x-(.056+.2*top)*(.5+.5*depth);
            float d=path-h.z-.32*ageAtLayer;
            float cut=smoothstep(-.006,.006,d)*exp(-4.2*abs(d));
            shear+=cut*h.y*(h.w>.5 ? 1. : -1.)*smoothstep(0.,.04,ageAtLayer)
                  *(1.-smoothstep(.22,1.47,ageAtLayer));
        }
        float pull=1.-.95*smoothstep(.04,.71,mark.x);
        float lanes=(.04+.96*separation)*pull;
        // Strands peel off from a changing material position and reach
        // across to the next lane on attacks, particularly during close-ups.
        float take=mark.z*(.46+macro+.69*inside)*smoothstep(.24,.75,core);
        float fork=clamp(lane+take*(lane<.5 ? 1. : -1.),-1.,1.);
        float s=path+(.115*shear-.038*mark.y)*(.5+separation);
        vec3 guide=stream(s,fork,lanes,thread,song);
        vec3 ahead=stream(s+.004,fork,lanes,thread,song);
        vec3 tangent=normalize(ahead-guide+vec3(.0001,0.,0.));
        vec3 normal=normalize(vec3(-tangent.y,tangent.x,.08));
        vec3 binormal=cross(tangent,normal);
        float split=.012+.048*separation+.058*rhythm.z;
        float width=(.003+.011*bass+split*fog)*pull;
        float whorl=11.*s+7.*thread+currents.y;
        float turns=sin(whorl)+.45*sin(3.2*whorl+.8*clock);
        vec3 target=guide+normal*(.16*mark.y+.26*shear+.13*take*turns)
                        +binormal*(.16*shear+.22*take);
        target+=pull*(normal*turns+binormal*cos(whorl))*(.008+split*.55)*thread;
        target+=randomDir*(width+.12*mark.z*fog);
        // As the camera passes overhead let the displaced filaments
        // share their tangent briefly, preserving particle velocities.
        float meet=1.-smoothstep(.06,1.08,abs(time-301.67));
        target=mix(target,stream(path,0.,0.,thread,song),.83*meet);
        float weight=smoothstep(204.,219.,time)*(1.-smoothstep(225.,226.3,time));
        target.y+=bass*(.085+.15*weight-.04*song);
        target.z+=bass*(.06+.15*weight)*sin(6.*s+currents.z);
        // Induce the return from the actual wave train, not a new set of phases.
        if (time>158.38 && time<163.) {
            vec3 wave=wavesAt(vec2(target.x,target.z));
            target.y+=wave.x*(1.-smoothstep(158.38,163.,time));
        }

        if (!orbit && !seeds && song<1.) {
            vec2 xz=vec2(1.96*a-.08,1.65*(k-.5));
            vec3 wave=wavesAt(xz);
            vec3 sheet=vec3(xz.x+.029*wave.z,.5+wave.x+.17*xz.y,.49*xz.y);
            float water=phase==2 ? smoothstep(145.18,147.63,time) : 1.-song;
            target=mix(target,sheet,water);
        }
        float lock=smoothstep(214.94,226.26,time)*(1.-smoothstep(226.3,231.9,time));
        if (lock>0.) {
            float spread=smoothstep(226.26,230.88,time);
            vec3 fold=vec3(.58,.59,0.)+randomDir*vec3(.095,.041,.073)*sqrt(core);
            fold+=vec3((a-.5)*1.52,.077*sin(21.*a+clock),.47*(k-.5))*spread;
            if (time>226.26 && time<230.88) fold+=unravel(a,k,thread,core,randomDir);
            fold.y+=.033*mark.y;
            target=mix(target,fold,lock);
        }

        // No reset, impulse from a common origin, or timed zoom at 04:24.
        // The high band weakens the constraint along the entire live curve.
        float loose=freedom*smoothstep(.035,.68,freedom+.39*(core-.5));
        float release=loose*(.21+.79*sqrt(k));
        vec3 turbulence=curlNoise(guide*6.8+randomDir*3.7,currents.y*2.8);
        target+=(.061*fog*(rhythm.z+.62*mark.z)+.39*release)*turbulence;
        target+=release*(randomDir*vec3(.16,.27,.49)+.19*binormal*sin(whorl));
        // Keep the same far anchors through the first wave. The shared
        // envelope, not the phase change, determines when grains rejoin it.
        if (sky>0.) {
            vec3 farPoint=skyPath(id,clock);
            float arc=4.*sky*(1.-sky);
            farPoint+=randomDir*(.035+.052*bass+.071*rhythm.z);
            target=mix(target,farPoint,sky)+arc*vec3(.23,.18,.11)*randomDir;
        }
        if (phase==1 && time<62.71) {
            float flight=firstFlight(hash(id+3761u),hash(id+1810u));
            vec3 source=lead+randomDir*(.005+.011*k);
            if (flight<=0.) {
                nextPosition=vec4(source,age);
                nextVelocity=vec4(0.,0.,0.,life);
                return;
            }
            // Let the living orbit catch the shower. Bend each filament
            // sideways before the spring draws it into its own lane.
            float progress=1.-sq(1.-min(1.,flight));
            float arc=4.*progress*(1.-progress);
            vec3 fan=vec3(.21*lane+.12*sin(6.*thread+clock),.114+.06*thread,.16*lane);
            fan+=.12*randomDir+.068*curlNoise(guide*4.,clock);
            target=mix(source,target,progress)+arc*fan*(.85+.48*rhythm.w+.24*bass);
        }
        if (birth) {
            p=target;
            v=tangent*(speed/life);
        } else {
            vec3 peer=texelFetch(locations,ivec2(cell.x^1,cell.y),0).xyz-p;
            float dist2=dot(peer,peer)+.0001;
            float spring=clamp((28.-7.4*bass-5.*weight-14.*loose)*binding,5.5,38.);
            vec3 force=(target-p)*spring*spring;
            force+=peer*(12.-.018/dist2)*exp(-12.*dist2);
            force+=release*(14.*curlNoise(17.*p+randomDir,clock*4.1)+6.*randomDir);
            v+=dt*(force-1.68*spring*v);
            p+=dt*v;
        }
    }
    nextPosition=vec4(p,age);
    nextVelocity=vec4(v,life);
}
