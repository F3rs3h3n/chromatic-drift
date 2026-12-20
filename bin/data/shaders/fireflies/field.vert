#version 330 core
uniform int mode;
uniform float time, pixel;
uniform vec2 shake;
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

#pragma include "response.glsl"

void emitPoint(vec2 p, float radius, vec3 c, float power, float blur) {
    float size = max(1.03*pixel,radius+blur);
    local = position.xy;
    kind = blur > .002 ? 3 : 0;
    tint = vec4(c*particleLight(p+shake), power*pow(radius/size,1.65));
    p += local*size+shake;
    gl_Position = vec4(p.x*1.125-1.,1.-2.*p.y,0.,1.);
}

#pragma include "terrain.glsl"

// A veil of translucent pigment passes over the receding orbit. Each grain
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

// Three depth strata sample the same impulses at different distances.
// The front locally contracts the grid and displaces it across the current.
void surface(int id) {
    uint key=uint(id)+19079u;
    float a=hash(key), b=hash(key+31u), k=hash(key+9000u);
    float x=(float(id%512)+a)/512.*2.05-.138;
    float z=(float(id/512)+b)/256.*2.38-1.19;
    float layer=floor(3.*k)-1.;
    float clock=currents.x;
    float spread=time<188. ? 1. : smoothstep(226.26,231.9,time);
    float breakDown=smoothstep(225.5,226.36,time)*(1.-smoothstep(255.9,258.,time));
    float drift=sin(4.1*x+2.3*z-.79*clock)+.57*sin(8.*z-2.1*x+.62*clock);
    vec3 field=wavesAt(vec2(x,z+layer*.058*(1.-breakDown)));
    vec4 cut=folds(x/1.778,layer,z);
    float shift=(1.-breakDown)*(.146*cut.y+.076*layer*cut.x);
    float height=field.x+.026*field.z+(.023-.016*breakDown)*drift;
    height+=shift+.056*layer*cut.z*(.26+rhythm.z);
    float nearPlane=smoothstep(.08,1.16,z);
    float edge=1.-smoothstep(.84,1.19,abs(z));
    float grain=(.002+.025*pow(k,6.))*(b-.5);
    vec2 p=vec2(x+.032*field.z+shift*layer,.5+z*motion.x+.016*layer+height*spread+grain);
    float glimmer=pow(.5+.5*cos(44.*k+currents.y*(1.2+1.6*b)+7.*x),6.);
    float light=field.y;
    float lum=(.009+.67*light+1.37*sq(light))*(.16+1.28*sq(a));
    lum*=(.38+glimmer*(1.26+.75*rhythm.z))*edge*(1.-.36*nearPlane);
    // Sparse hard glints on individual wave fronts survive the long rest.
    lum+=breakDown*6.4*light*pow(k,8.)*glimmer;
    lum+=(.48+2.26*breakDown)*cut.w*exp(-12.*z*z)*sq(k);
    lum*=spread*(1.+.39*breakDown)*(1.+.26*rhythm.x);
    vec3 color=mix(vec3(.16,.078,.64),vec3(.012,.63,1.),.5+.5*sin(5.*z+drift+.79*clock));
    color=mix(color,vec3(.66,.32,1.),smoothstep(.03,.87,field.z));
    color+=vec3(.27,.44,.48)*smoothstep(.58,1.62,light);
    float radius=(.0014+.0025*sq(b))*(1.+.62*nearPlane);
    float blur=(.011*nearPlane+.004*smoothstep(.51,1.12,-z))*(1.-.55*breakDown);

    if (time>158.38 && time<162.66) {
        float tintTime = time-.5*(1.-p.y)+.22*drift;
        float mint = smoothstep(158.38,160.38,tintTime);
        float amber = smoothstep(159.4,161.94,tintTime);
        color = mix(color,vec3(.059,.81,.57),mint);
        color = mix(color,mix(vec3(1.,.42,.089),vec3(.99,.75,.45),b),amber);
        lum *= 1.-.52*amber;
    }
    if (time<151.8) {
        // First trace the ripples in the pigments of the outgoing orbit.
        float dusk = smoothstep(147.35,151.8,time);
        float amber = smoothstep(-.41,.59,field.z+.38*drift-.18*cos(9.*z));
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

void main() {
    int id = gl_InstanceID;
    if (mode==0) {
        vec2 p;
        vec3 color;
        float radius, weight, blur;
        terrainPoint(id,p,radius,color,weight,blur);
        emitPoint(p,radius,color,weight,blur);
    } else if (mode==3) nightfall(id);
    else surface(id);
}
