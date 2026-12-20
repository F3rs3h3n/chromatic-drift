#version 330 core
uniform sampler2D locations, speeds;
uniform int phase;
uniform bool fixedCamera;
uniform float time, pixel, sustain;
uniform vec2 gain;
uniform vec4 music; // treble, relative treble, transient, mid attack
in vec4 position;
out vec2 local;
out vec4 tint;
flat out int kind;

float hash(uint seed) {
    seed=seed*747796405u+2891336453u;
    seed=((seed >> ((seed >> 28u)+4u))^seed)*277803737u;
    return float((seed>>22u)^seed)/4294967296.;
}
float sq(float x) {return x*x;}

#pragma include "terrain.glsl"
uniform vec4 shellGrains[168];
uniform vec3 shellColor;
const int goldCount = 300;

// One point leaves the shell for each light on the hills. The finer
// filaments follow it, transferring their light into that single point.
void scatter(inout vec2 center, inout vec2 offset, inout vec3 color,
             inout float power, inout float blur) {
    int light = gl_InstanceID % goldCount;
    bool leader = gl_InstanceID < goldCount;
    vec2 goal;
    vec3 gold;
    float radius, weight, defocus;
    terrainPoint(600*180+light,goal,radius,gold,weight,defocus);
    float size = max(1.03*pixel,radius+defocus);
    float intensity = weight*pow(radius/size,1.65);
    uint key = uint(light);
    float phaseAngle = tau*hash(key+692u);
    float delay = 4.68*hash(key+23u);
    float width = 3.15+1.32*hash(key+450u);
    float drift = hash(uint(gl_InstanceID)+965u);
    float u = (time-308.-delay-(leader ? .012*drift : .12+.8*drift))/width;
    float progress = smoothstep(0.,1.,u);
    float arc = 4.*progress*(1.-progress);
    int origin = light%shellGrains.length();
    vec4 seed = shellGrains[origin];
    float trail = hash(uint(gl_InstanceID)+408u);
    if (leader) {
        center = seed.xy;
        float scale = max(1.12*pixel,mix(seed.z,.0048,smoothstep(0.,.09,progress)));
        offset = local*scale;
        blur = 0.;
        color = shellColor;
        // Some motes split in two. Share their light across both flights.
        int branches = 1+(goldCount-1-origin)/shellGrains.length();
        power = seed.w*pow(seed.z/scale,1.55)/float(branches);
    } else {
        // The inner strands follow the departing sparks. Loose grains
        // keep the drift and depth of the cloud between the strands.
        float follow = smoothstep(.03,.41,progress)*smoothstep(.19,.75,trail);
        center = mix(center,seed.xy,follow);
    }
    vec2 d = goal-center;
    float curl = .24*sin(phaseAngle)+.065*cos(time*1.14+phaseAngle);
    vec2 eddy = vec2(.063*cos(time*1.37+phaseAngle),-.072+.107*sin(time*.93+phaseAngle));
    vec2 wander = polar(tau*drift+time*(.84+drift))*(leader ? .0035 : .008+.066*(1.-trail));
    center += progress*d+arc*(curl*vec2(-d.y,d.x)+eddy+wander);
    offset = mix(offset,local*size,progress);
    blur = mix(blur,defocus,progress);
    color = mix(color,gold,progress);
    power = mix(power,leader ? intensity : 0.,progress);
    if (leader) {
        float warmth = .5+.5*sin(time*2.65+phaseAngle);
        float flash = (.12+1.38*pow(hash(key+354u),4.))*(.62+.88*warmth);
        power += arc*(flash+.4*intensity);
        color = mix(color,vec3(1.,.54,.09),.47*arc);
    }
}

void main() {
    int columns=textureSize(locations,0).x;
    ivec2 cell=ivec2(gl_InstanceID%columns,gl_InstanceID/columns);
    vec4 pos=texelFetch(locations,cell,0), vel=texelFetch(speeds,cell,0);
    vec3 p=pos.xyz;
    uint id=uint(gl_InstanceID);
    float k=hash(id+129u), b=hash(id+9721u), a=hash(id+613u);
    float family=hash(id/2u+741u);
    float age=pos.w/vel.w;
    float life=smoothstep(.0,.10,pos.w)*(1.-smoothstep(.55,1.,age));
    float star=pow(.5+.5*cos(33.*a+time*(2.45+4.2*k)+13.*p.z),12.);
    float activeShare=.48+.47*sustain;
    float speed=length(vel.xyz);
    vec3 color;
    float power, radius=.0011+.0018*sq(b)+.0033*pow(k,28.);
    float blur=0.;
    vec2 camera=vec2(.888889,.5);
    float zoom=1.;
    kind=0;
    bool orbitTail=phase==2 && time<147.6 && pos.w>time-145.18;
    bool returning=phase==3 && time<162.66;
    bool waterTail=phase==3 && pos.w>time-158.38;
    if (phase==0 || phase==6) {
        // Pass light between neighbouring grains as it travels through the flow.
        float wave=sin(11.*p.x+6.*p.z+4.*sin(4.3*p.y+time*.48)-time*3.9);
        float lit=pow(.5+.5*wave,9.);
        float gold=smoothstep(.79,.99,b+.19*lit+.08*music.x);
        color=mix(vec3(.002,.81,.52),vec3(.56,1.,.085),lit);
        color=mix(color,vec3(1.,.44,.023),gold);
        power=(.023+.35*lit+.55*star*(.2+music.x))*(.13+1.21*sq(a));
        if (family>.44) power*=.34;
        power*=phase==0 ? 1.-smoothstep(57.,60.33,time) : smoothstep(318.23,321.,time)*(1.-smoothstep(350.,354.47,time));
        activeShare*=.37;
    } else if (phase==1 || (phase==3 && !waterTail) || orbitTail) {
        float inside=smoothstep(159.05,162.66,time)*(1.-smoothstep(188.55,206.,time));
        float overhead=smoothstep(120.67,129.,time)*(1.-smoothstep(145.18,158.38,time));
        float macro=smoothstep(94.27,103.6,time)*(1.-smoothstep(120.67,129.6,time));
        float swing=smoothstep(70.,77.3,time)*(1.-smoothstep(81.,92.3,time));
        float cool=smoothstep(188.55,222.,time);
        float sink=smoothstep(214.94,226.26,time);
        float outline=smoothstep(140.,145.18,time)*overhead;
        float view=(1.-overhead)*(.42+macro*.66+inside);
        if (!fixedCamera) {
            camera+=vec2(.16*sin(.38*time),.078*cos(.52*time))*view*(1.-sink)*smoothstep(60.33,66.,time);
            zoom+=.37*swing+.86*macro+1.31*inside;
        }
        p.y-=.17*p.z*overhead;
        float hue=.52+.46*cos(7.3*family+1.44*age+time*.19);
        vec3 jade=mix(vec3(.002,.029,.034),vec3(.012,.21,.155),hue);
        vec3 amber=mix(vec3(.155,.014,.004),vec3(.59,.14,.012),hue);
        float lit=smoothstep(.932,.984,a+.093*star);
        color=mix(jade,amber,.84*smoothstep(.52,.86,family));
        color=mix(color,vec3(.024,.084,.36),cool);
        power=(.83+1.08*a+.53*star)*(.93-.67*sink);
        radius*=1.26;
        kind=2;
        if (lit>.0 || a<.016 || (cool>.1 && b<.52*cool)) {
            kind=0;
            color=mix(vec3(1.,.52,.094),vec3(.41,1.,.87),step(.73,family));
            color=mix(color,vec3(.33,.48,1.),cool);
            power=(.061+.36*lit+star*(.68+music.x*1.36))*(.6+.43*speed);
        }
        if (returning) {
            float warmth = smoothstep(158.38,161.78,time);
            color = mix(vec3(.036,.38,.46),color,warmth);
            power *= warmth;
        }
        power*=1.-.975*sink;
        power*=1.-.32*outline;
        if (orbitTail) power*=1.-smoothstep(145.18,147.6,time);
        blur+=inside*.011*smoothstep(.08,.4,abs(p.z));
    } else if (phase==2 || phase==4 || waterTail) {
        float gather=smoothstep(256.42,263.4,time);
        float interference=sin(18.*p.x-4.*time+8.*p.z)*cos(16.*p.z+2.6*time);
        color=mix(vec3(.024,.42,1.),vec3(.55,.17,1.),.5+.5*interference);
        power=(.004+.19*pow(abs(interference),6.)+.14*star*music.x)*gain.x;
        power*=1.-.998*gather;
        if (phase==2) power*=smoothstep(147.4,151.2,time);
        if (waterTail) {
            float warmth = smoothstep(158.38,162.66,time);
            color = mix(color,vec3(.99,.43,.12),warmth);
            power *= 1.-warmth;
        }
        activeShare*=.54;
        radius*=.81;
    } else {
        float ageTime=time-264.;
        float opening=smoothstep(1.5,4.1,ageTime);
        float fade=1.-.2*smoothstep(301.67,308.,time);
        // Reserve one cohort for the shell as the camera pulls overhead.
        if (gl_InstanceID<goldCount) fade*=1.-smoothstep(301.67,308.,time);
        float pass=smoothstep(273.,281.,time)*(1.-smoothstep(285.,296.,time));
        if (!fixedCamera) {
            zoom+=.49*pass;
            camera+=pass*vec2(.17*cos(time*.43),.08*sin(time*.39));
        }
        activeShare=.62+.38*opening;
        float shine=.5+.5*cos(8.*p.x-12.*p.y+6.*p.z+time*1.5);
        color=mix(vec3(1.,.22,.11),vec3(1.,.67,.31),.78*shine+.22*b);
        color=mix(color,vec3(.97,.83,.73),pow(k,5.));
        power=(.021+.095*sq(shine)+.22*pow(a,5.)+
               star*(.18+.41*music.x+.68*music.y))*(.21+sq(b));
        float afterglow=smoothstep(.54,2.9,ageTime);
        float burst = 1.-smoothstep(.92,3.9,ageTime);
        float tail = 1.-smoothstep(279.,294.,time);
        float spray = k<.36 ? 1. : 0.;
        power*=gain.y*fade*(.095+.565*afterglow)*smoothstep(0.,.13,ageTime);
        power*=1.+tail*.32+burst*(.46+1.35*spray);
        color = mix(color,vec3(1.,.86,.64),.58*burst*spray);
        power*=1.-.58*smoothstep(.26,.56,p.z);
        radius*=.79+.24*pow(k,8.);
        blur+=.013*smoothstep(.34,.71,p.z);
    }

    // Give the dispersed orbit a single continuous exposure across the cue.
    if (time>222. && time<231.9) {
        float flow = smoothstep(222.,225.6,time)*(1.-smoothstep(228.5,231.9,time));
        float widen = smoothstep(226.26,229.7,time);
        vec3 mist = mix(vec3(.075,.24,.88),vec3(.32,.64,1.),b);
        color = mix(color,mist,flow);
        float sparkle = .003+.054*pow(a,5.)+star*(.042+.021*music.x);
        power = mix(power,sparkle*(.88+3.1*widen),flow);
        radius = mix(radius,.00135+.00146*b,flow);
        activeShare = mix(activeShare,.34+.09*widen,flow);
        if (flow>a) kind=0;
    }

    // Perspective, finite shutter time and a depth-dependent circle of confusion.
    float depth=1./max(.18,1.-p.z*.87);
    float sizeFactor=depth*sqrt(zoom);
    vec2 center=vec2(.888889,.5)+(p.xy-camera)*depth*zoom;
    float focus=smoothstep(.09,.59,abs(p.z));
    blur+=focus*(.003+.014*pow(a,4.));
    radius*=sizeFactor;
    float extent=max(1.05*pixel,radius+blur*sizeFactor);
    vec2 axis=vel.xy*inversesqrt(max(1.e-10,dot(vel.xy,vel.xy)));
    float trail=min(.042,.0067*length(vel.xy)*depth*zoom)*(1.-focus);
    local=position.xy;
    vec2 offset=extent*local;
    offset+=axis*dot(axis,local)*trail;
    power*=life*(1.-smoothstep(activeShare,activeShare+.04,hash(id+1u)));
    power*=pow(radius/extent,1.48)*extent/(extent+trail);
    power*=1.-smoothstep(.71,.91,p.z);
    if (phase==5 && time>=308.) {
        scatter(center,offset,color,power,blur);
        float focusLimit = mix(.005,.002,smoothstep(308.,314.,time));
        kind=blur>focusLimit ? 3 : 0;
    } else if (blur>.005 && kind==0) kind=3;
    tint=vec4(color,power);
    gl_Position=power<.00005 ? vec4(2.,2.,0.,1.) :
        vec4((center.x+offset.x)*1.125-1.,1.-2.*(center.y+offset.y),0.,1.);
}
