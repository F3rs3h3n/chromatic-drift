#version 330 core
uniform int mode;
uniform float time, pixel;
uniform vec4 waves[3];
in vec4 position;
out vec2 local;
out vec4 tint;
flat out int kind;

float sq(float x) { return x*x; }
float hash(uint x) {
    x = x*747796405u+2891336453u;
    x = ((x >> ((x >> 28u) + 4u)) ^ x)*277803737u;
    return float((x >> 22u) ^ x)/4294967296.;
}

void emitPoint(vec2 p, float radius, vec3 c, float power, float blur) {
    float size = max(1.03*pixel,radius+blur);
    local = position.xy;
    kind = blur > .002 ? 3 : 0;
    tint = vec4(c, power*pow(radius/size,1.65));
    p += local*size;
    gl_Position = vec4(p.x*1.125-1.,1.-2.*p.y,0.,1.);
}

#pragma include "terrain.glsl"

// A veil of translucent pigment passes over the apricot sky. Each grain
// travels in a slow eddy; gaps between grains keep the last light visible.
void nightfall(int id) {
    uint key = uint(id)+8192u;
    float a = hash(key), b = hash(key+251u), k = hash(key+1979u);
    float t = time-145.18;
    vec2 p = vec2((float(id%512)+a)/512.,(float(id/512)+b)/384.);
    p = p*vec2(2.22,1.75)-vec2(.22,.56);
    float slow = sin(4.2*p.x-3.1*p.y-.84*t);
    float curl = cos(7.3*p.y+4.1*p.x+1.14*t+.9*slow);
    float fine = sin(16.*p.x+8.8*p.y-.72*t+2.2*curl);
    p += vec2(.084*curl+.041*slow,.047*t+.093*slow+.034*fine);
    float front = t-1.83-2.85*p.y-.86*(p.x-.82)+.88*slow+.58*curl+.24*fine;
    float cover = smoothstep(-.88,.97,front+.83*(k-.5))*smoothstep(1.25,2.86,t);
    cover *= 1.-smoothstep(6.24,9.,t);
    float radius = .0031+.0055*a+.006*pow(k,9.);
    float density = cover*(.62+2.07*sq(b));
    vec3 teal = mix(vec3(.003,.012,.033),vec3(.009,.098,.096),sq(k));
    vec3 pigment = mix(teal,vec3(.002,.003,.018),smoothstep(.1,3.3,front));
    emitPoint(p,radius,pigment,density,0.);
    kind = 2;
}

// A continuous, jittered XZ sheet carries travelling waves. Each grain keeps
// its horizontal position while the passing crests move it up and down.
const int flightCount = 3*20*336;
const vec2 pool = vec2(.81,.603);

// Three folds wind in with different phases. Use the same function at
// remaining == 0 on both sides of the release so no new disk appears.
vec2 currentOffset(int id, float a, float b, float k, float remaining) {
    float s = remaining;
    float lane = float(id/(20*336))-1.;
    float u = 2.*hash(uint(id)+8223u)-1.;
    float slip = .16*sin(5.16*s+lane*2.)+.12*sin(2.72*s+4.*u);
    float phase = 3.71*s+.67*sin(2.62*s)+lane*(1.1+.41*cos(3.4*s));
    float width = .060+.123*s;
    float height = .024+.097*s/(s+.64);
    // Fine helical currents turn at different depths. Scattered grains
    // shear away from each strand and keep moving past the next crest.
    float mist = .049+.50*pow(k,3.)+.29*pow(b,13.)+.25*pow(abs(u),4.);
    float eddy = u*7.-phase*1.37+lane+tau*a;
    float curl = 3.52*u + phase + .65*sin(4.9*u-3.7*s+lane)+mist*sin(eddy);
    float x = width*(u*(1.+.47*slip)+.174*sin(curl+phase)+.51*mist*cos(eddy));
    float y = height*(.94*sin(curl)+.34*cos(6.*u-2.7*s+lane)+.85*mist*sin(eddy));
    y += .034*sin(5.33*u+lane*3.1-4.8*s)*s/(s+.57);
    y -= .061*sin(4.2*s)+.052*sin(2.5*s);
    return vec2(x,y);
}

void surface(int id, float a, float b, float k) {
    // Scatter the subset that continues into the chorus over the whole sheet.
    int cell = int((uint(id)*23873u)%131072u);
    float x = (float(cell%512)+a)/512.*1.82-.021;
    float z = (float(cell/512)+b)/256.*2.38-1.19;
    float tilt = motion.x, gather = motion.y, settle = motion.z;
    float phase = .79*time;
    float drift = sin(4.1*x+2.3*z-phase)+.57*sin(8.*z-2.1*x+.72*phase);
    float spread = time<188. ? 1. : smoothstep(226.26,231.9,time);
    float height = .028*drift*spread;
    float energy = 0., lightWave = 0.;
    for (int i=0; i<3; ++i) {
        vec4 source = waves[i];
        float t = source.z;
        float scale = sqrt(source.w);
        vec2 d = vec2(x-source.x,z-(source.y-.5)/tilt);
        float r = length(d)/scale;
        // Broad pulses with a trailing, slower oscillation. The two sides
        // of a crest arrive at slightly different times as the current turns.
        float travel = r*(1.+.073*drift+.052*cos(5.6*x-3.*z+phase));
        float reach = .092+.246*t;
        if (i==0) reach = mix(.055+.14*t,reach,spread);
        float distanceToFront = travel-reach;
        float tail = .11+.081*max(t,0.);
        float packet = exp(-sq(distanceToFront/tail));
        float envelope = smoothstep(-.16,.35,t)*(1.-smoothstep(5.1,7.54,t));
        float angle = (24.+4.*float(i))*distanceToFront+1.4*sin(3.*r-.87*t+float(i));
        float wave = cos(angle)+.38*cos(.54*angle+.95*drift);
        float swell = .76+.17*cos(.82*time+1.95*float(i))+.19*sound.x;
        height += .092*scale*packet*envelope*wave*swell*mix(.2,1.,spread);
        float crest = .5+.5*cos(angle+.72);
        float light = envelope*packet*(.11+pow(crest,3.));
        energy += light;
        lightWave += light*cos(2.1*float(i)+3.9*x-2.*z+.53*phase);
    }
    float nearPlane = smoothstep(.08,1.16,z);
    float edge = 1.-smoothstep(.84,1.19,abs(z));
    float grain = (.004+.032*pow(k,6.))*(b-.5);
    vec2 p = vec2(x,.5+z*tilt+height+grain);
    float glimmer = pow(.5+.5*cos(44.*k+time*(1.2+1.6*b)+7.*x),6.);
    float lum = (.028+.56*energy+1.08*sq(energy))*(.16+1.28*sq(a));
    lum *= (.37+glimmer*(1.16+.69*sound.y))*edge*(1.-.36*nearPlane);
    vec3 color = mix(vec3(.16,.078,.64),vec3(.012,.63,1.),.5+.5*sin(5.*z+drift+phase));
    color = mix(color,vec3(.66,.32,1.),smoothstep(.03,.87,lightWave));
    color += vec3(.27,.44,.48)*smoothstep(.58,1.62,energy);
    float radius = (.0014+.0025*sq(b))*(1.+.62*nearPlane);
    float blur = .011*nearPlane+.004*smoothstep(.51,1.12,-z);

    lum *= spread;
    if (time>158.38 && time<162.66) {
        float tintTime = time-.5*(1.-p.y)+.22*drift;
        float mint = smoothstep(158.38,160.38,tintTime);
        float amber = smoothstep(159.4,161.94,tintTime);
        color = mix(color,vec3(.059,.81,.57),mint);
        color = mix(color,mix(vec3(1.,.42,.089),vec3(.99,.75,.45),b),amber);
        lum *= 1.-.52*amber;
    }
    if (gather>0.) {
        float fold = smoothstep(.11*k,1.,gather);
        // Let the last wave dissolve into the moving streams without
        // compressing the entire sheet to a single overbright point.
        float blend = smoothstep(.39,.99,fold);
        bool carries = id<flightCount;
        float s = 264.-time;
        vec2 end = pool;
        if (carries) end += currentOffset(id,a,b,k,s);
        p = mix(p,end,carries ? fold+.92*blend*(1.-fold) : fold);
        p.y += .084*fold*(1.-fold)*drift;

        // Keep the wave's palette through the last fold. Let the increasing
        // density carry the light without a separate flare before the cue.
        float lane = float(id/(20*336));
        float phase = 20.*(p.x-pool.x)+4.3*s+1.51*lane+sin(5.*s+3.*a);
        float flash = pow(.5+.5*cos(phase),5.);
        float glint = pow(.5+.5*sin(37.*a+9.*s+3.*lane),8.);
        float after = (.024+.073*flash+.125*glint*glimmer)*(.41+1.36*sq(b));
        after *= (1.+.33*sound.y)*(1.-.70*settle);
        lum = lum*sq(1.-fold)*(1.-blend) + (carries ? after*fold : 0.);
        radius = mix(radius,.0011+.00194*b+.0017*pow(k,22.),fold);
        blur *= 1.-fold;
        // Faint outer sparks are drawn inward by each high-frequency accent.
        // A few linger at the edges, revealing the speed of the contraction.
        if (id>=flightCount && id<2*flightCount && s<3.2) {
            float pull = smoothstep(.0,1.,s*(.51+.6*b));
            float angle = tau*k + (2.5*s+.82*sin(3.*s))*(.62+a);
            vec2 d = polar(angle)*vec2(.62,.35)*(.16+.96*sq(a))*pull;
            vec2 driftIn = currentOffset(id-flightCount,a,b,k,s)*.65+d;
            float live = smoothstep(0.,.24,s)*(1.-smoothstep(1.28,3.2,s));
            p = mix(p,pool+driftIn,smoothstep(0.,.48,3.2-s));
            lum += live*(.007+.32*glint*sq(b))*(.34+.75*sound.y);
        }
    }
    if (time<151.8) {
        // First trace the ripples in the pigments of the outgoing orbit.
        float dusk = smoothstep(147.35,151.8,time);
        float amber = smoothstep(-.41,.59,lightWave+.38*drift-.18*cos(9.*z));
        vec3 ink = mix(vec3(.002,.05,.056),vec3(.24,.037,.006),amber);
        ink = mix(ink,vec3(.94,.41,.09),smoothstep(.969,.999,a));
        vec3 rim = mix(vec3(.024,.59,.48),vec3(1.,.49,.18),amber);
        color = mix(mix(ink,rim,smoothstep(0.,.61,dusk)),color,dusk);
        float dye = 1.+4.5*(1.-smoothstep(147.12,148.91,time));
        lum *= smoothstep(145.18,146.18,time)*dye;
        emitPoint(p,radius,color,lum,blur);
        kind = blur>.002 ? 5 : 4;
        return;
    }
    emitPoint(p,radius,color,lum,blur);
}

void flight(int id, int slot, vec2 radial, float a, float b, float k) {
    // Ballistic launch with strong drag. Depth and a slower air current remain
    // after the impulse has died. Only a few particles cross the near plane.
    float t = motion.w;
    float rate = 2.6+2.1*k;
    float kick = 1.-exp(-(t+.003)*rate);
    float breeze = max(0.,t-1.);
    float z = (1.63*k-.81)*kick;
    bool passing = k>.978;
    if (passing) z += .62*smoothstep(.23,.88,t);
    z += .08*sin(.43*breeze+52.*b)*kick;
    float depth = 1./max(.12,1.-z);
    vec2 dir = vec2(radial.x*(.18+1.16*b),radial.y*(.16+.74*b)-.34*a);
    vec2 offset = currentOffset(id,a,b,k,0.)+dir*kick;
    offset += vec2(.105*sin(.46*breeze+18.*a)+.06*breeze*(.5-k),
                  .075*sin(.34*breeze+57.*k)-.012*breeze*(a-.49))*kick;
    float wind=smoothstep(.37,3.2,t);
    offset+=wind*vec2(.093*sin(2.*offset.y+.37*t+3.*z),.11*sin(4.4*offset.x+.42*t-1.5*z));
    vec2 p = pool+offset*depth;
    float live = 1.-smoothstep(.72,.91,z);
    float spark = pow(.5+.5*sin(a*75.+t*(2.7+3.9*k)),13.);
    float flare = 1.-smoothstep(.12,2.2,t);
    float glow = (.017+.35*pow(b,7.)+spark*(.17+sound.w*.83+.34*sound.y))
               *(.26+.9*sq(a))*(.62+.85*flare)*live;
    float radius = (.001+.0024*sq(k)+.002*pow(b,7.))*depth;
    float launch = smoothstep(0.,.084,t);
    float blaze = 1.-smoothstep(.64,4.8,t);
    glow *= mix(.17+.18*a,1.56+.92*blaze,launch);
    glow *= 1.-.36*smoothstep(4.8,7.,t);
    float blur = .011*smoothstep(.44,.87,abs(z)) + (passing ? .012*depth*launch : 0.);
    if (passing) glow *= 2.1;
    if (b>.995) {
        radius *= 2.27;
        blur += .012*depth*launch;
    }
    vec3 dust = mix(vec3(1.,.23,.14),vec3(1.,.72,.36),a);
    dust = mix(dust,vec3(1.,.89,.75),.78*spark);
    // The nearest points are clusters too, retaining the trajectory of
    // their parent while individual highlights move around the surface.
    if (k>.83 || b>.995) {
        float heat;
        vec2 grain = goldGrain(uint(id),slot,t,heat);
        float pulse = .5+.5*sin((1.7+2.*a)*t+tau*b);
        p += grain*(.98*radius+.67*blur)*launch;
        glow *= .43+.8*heat+.29*pulse;
        dust = mix(dust,vec3(1.,.11,.008),.72*(1.-heat)*(1.-pulse));
        dust = mix(dust,vec3(1.,.91,.66),.64*heat);
        radius *= .32;
        blur *= .50;
    }
    emitPoint(p,radius,dust,glow*(1.-.76*wind),blur);
    // Elongate the fastest in-focus motes along their projected velocity.
    // Compensate the footprint so streaks retain a fine luminous core.
    if (t<.82 && blur<.002 && live>0.) {
        vec2 velocity = depth*(dir+(p-pool)*(1.63*k-.81))*rate*(1.-kick);
        float speed = length(velocity);
        vec2 axis = velocity/max(.0001,speed);
        float streak = min(.057,.0062*speed)*launch*(1.-smoothstep(.48,.82,t));
        gl_Position.xy += vec2(1.125,-2.)*axis*dot(axis,local)*streak;
        float size = max(1.03*pixel,radius+blur);
        tint.a *= pow(size/(size+streak),.65);
    }
}

void main() {
    int id = gl_InstanceID;
    if (mode==0) {
        vec2 p;
        vec3 color;
        float radius, weight, blur;
        terrainPoint(id,p,radius,color,weight,blur);
        emitPoint(p,radius,color,weight,blur);
        return;
    }
    if (mode==3) {
        nightfall(id);
        return;
    }
    int slot = 0;
    if (mode==2) {
        slot = id/flightCount;
        id %= flightCount;
    }
    uint key = uint(id)+19079u;
    float a = hash(key), b = hash(key+31u), k = hash(key+9000u);
    if (mode==1) {
        surface(id,a,b,k);
    } else {
        if (slot>0 && k<=.83 && b<=.995) {
            gl_Position = vec4(2.,2.,0.,1.);
            return;
        }
        float ring = float((id/336)%20);
        vec2 radial = polar(tau*(float(id%336)+.18*a+.37*ring)/336.);
        flight(id,slot,radial,a,b,k);
    }
}
