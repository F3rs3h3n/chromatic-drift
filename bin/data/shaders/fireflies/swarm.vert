#version 330 core
uniform sampler2D locations, speeds;
uniform int phase;
uniform bool fixedCamera;
uniform float time, pixel, freedom;
uniform vec2 shake;
uniform vec2 gain, framing;
uniform float grainLight;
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

#pragma include "response.glsl"
#pragma include "terrain.glsl"
#pragma include "amber.glsl"
uniform vec4 shellGrains[168];
uniform vec3 shellColor;

// One point leaves the shell for each light on the hills. The finer
// filaments follow it, transferring their light into that single point.
void scatter(inout vec2 center, inout vec2 offset, inout vec3 color,
             inout float power, inout float blur) {
    int goldCount = terrainGrid.z;
    int light = gl_InstanceID % goldCount;
    bool leader = gl_InstanceID < goldCount;
    vec2 goal;
    vec3 gold;
    float radius, weight, defocus;
    terrainPoint(terrainGrid.x*terrainGrid.y+light,goal,radius,gold,weight,defocus);
    float size = max(1.03*pixel,radius+defocus);
    float intensity = weight*pow(radius/size,1.65);
    uint key = uint(light);
    float phaseAngle = tau*hash(key+692u);
    float delay = 3.83*hash(key+23u);
    float width = 4.16+1.19*hash(key+450u);
    float drift = hash(uint(gl_InstanceID)+965u);
    float u = (time-308.-delay-(leader ? .012*drift : .12+.8*drift))/width;
    float progress = smoothstep(0.,1.,u);
    float arc = 4.*progress*(1.-progress);
    int origin = light%shellGrains.length();
    vec4 seed = shellGrains[origin];
    float trail = hash(uint(gl_InstanceID)+408u);
    if (leader) {
        center = seed.xy;
        float scale = max(1.12*pixel,mix(seed.z,.0028,smoothstep(0.,.09,progress)));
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
    float curl = .16*sin(phaseAngle)+.036*cos(time*.87+phaseAngle);
    vec2 eddy = vec2(.063*cos(time*1.37+phaseAngle),-.072+.107*sin(time*.93+phaseAngle));
    vec2 wander = polar(tau*drift+time*(.84+drift))*(leader ? .0035 : .008+.066*(1.-trail));
    center += progress*d+arc*(curl*vec2(-d.y,d.x)+.60*eddy+.53*wander);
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

// Only a fraction of each group is eligible to pass the lens. Choose
// one strongest impulse per grain; consecutive hits never pile up in z.
float passLens(inout vec3 p,float family,float age,float key,float fraction,out float rack) {
    rack=0.;
    if (fraction<=0.) return 0.;
    float amount=0., total=0.;
    vec2 travel=vec2(0.);
    for (int i=0;i<6;++i) {
        vec4 h=hits[i];
        if (h.y<=0. || h.x>=.8) continue;
        float strength=smoothstep(.41,.83,h.y);
        // A single focus distance for the whole frame. The lens leads
        // the crossing and returns to the main bundle as the grains pass.
        rack=max(rack,strength*smoothstep(.0,.2,h.x)*(1.-smoothstep(.25,.58,h.x)));
        if (key>=fraction) continue;
        float t=h.x-.106*family;
        float u=age-h.z-.17*t;
        float envelope=smoothstep(.0,.18,t)*(1.-smoothstep(.19,.69,t));
        float approach=envelope*strength*exp(-9.8*u*u);
        amount=max(amount,approach);
        total+=approach;
        travel+=approach*vec2((h.w-.5)*2.,.44*sin(13.*family))*(t-.17)*1.44;
    }
    rack*=min(.52,2.18*fraction);
    amount*=1.-smoothstep(.64*fraction,fraction,key);
    p.xy+=travel*(amount/max(.0001,total));
    p.z=mix(p.z,.82*framing.x,amount);
    return amount;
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
    float life=smoothstep(0.,.072,age)*(1.-smoothstep(.82,1.,age));
    float star=pow(.5+.5*cos(33.*a+currents.y*(2.45+4.2*k)+13.*p.z),12.);
    float activeShare=.57+.33*currents.w;
    float lane=family<.44 ? -1. : family<.77 ? 0. : 1.;
    vec4 cut=folds(age,lane,p.z);
    float split=smoothstep(-.68,.92,rhythm.y);
    float speed=length(vel.xyz);
    vec3 color;
    float power, radius=.0011+.0018*sq(b)+.0033*pow(k,28.);
    float blur=0.;
    vec2 camera=vec2(.888889,.5);
    float rack;
    float fly=passLens(p,family,age,hash(id+3472u),framing.y,rack);
    float amber=0.;
    float chorus=smoothstep(262.,264.,time)*(1.-smoothstep(289.,292.,time));
    kind=0;
    bool orbitTail=phase==2 && time<147.6;
    bool returning=phase==3 && time<162.66;
    bool waterTail=phase==3 && time<162.66 && k>smoothstep(158.38,162.66,time);
    if (phase==0 || phase==6) {
        // Pass light between neighbouring grains as it travels through the flow.
        float wave=sin(11.*p.x+6.*p.z+4.*sin(4.3*p.y+currents.y*.48)-currents.x*3.9);
        float lit=pow(.5+.5*wave,9.);
        float gold=smoothstep(.79,.99,b+.19*lit+.08*rhythm.z);
        color=mix(vec3(.002,.81,.52),vec3(.56,1.,.085),lit);
        color=mix(color,vec3(1.,.44,.023),gold);
        power=(.023+.35*lit+.55*star*(.2+rhythm.z))*(.13+1.21*sq(a));
        if (family>.44) power*=.34;
        power*=phase==0 ? 1.-smoothstep(57.,60.33,time) : smoothstep(318.23,321.,time)*(1.-smoothstep(350.,354.47,time));
        activeShare*=phase==6 ? .75 : .37;
    } else if (phase==1 || (phase==3 && !waterTail) || orbitTail) {
        float inside=smoothstep(159.05,162.66,time)*(1.-smoothstep(188.55,206.,time));
        float overhead=smoothstep(120.67,129.,time)*(1.-smoothstep(145.18,158.38,time));
        float macro=smoothstep(94.27,103.6,time)*(1.-smoothstep(120.67,129.6,time));
        float cool=smoothstep(188.55,222.,time);
        float sink=smoothstep(214.94,226.26,time);
        float outline=smoothstep(140.,145.18,time)*overhead;
        float view=(1.-overhead)*(.42+macro*.66+inside);
        if (!fixedCamera) {
            camera+=vec2(.16*sin(.38*time),.078*cos(.52*time))*view*(1.-sink)*smoothstep(62.1,66.,time);
        }
        p.y-=.17*p.z*overhead;
        float hue=.52+.46*cos(7.3*family+1.44*age+currents.x*.19);
        vec3 jade=mix(vec3(.002,.029,.034),vec3(.012,.21,.155),hue);
        vec3 honeyInk=mix(vec3(.155,.014,.004),vec3(.59,.14,.012),hue);
        float lit=smoothstep(.932,.984,a+.093*star);
        color=mix(jade,honeyInk,.84*smoothstep(.52,.86,family));
        color=mix(color,vec3(.024,.084,.36),cool);
        power=(1.11+1.44*a+.84*star)*(.93-.67*sink);
        float dense=(1.-split)*rhythm.x;
        power*=.56+.55*split+.87*cut.x;
        radius*=1.09+.52*dense+.45*cut.x+.19*rhythm.z;
        // Gaps are material, so they travel with the broken strand.
        activeShare=mix(.42,.95,split)+.23*cut.z;
        kind=2;
        if (lit>.0 || a<.016 || (cool>.1 && b<.52*cool)) {
            kind=0;
            color=mix(vec3(1.,.52,.094),vec3(.41,1.,.87),step(.73,family));
            color=mix(color,vec3(.33,.48,1.),cool);
            power=(.061+.36*lit+star*(.68+rhythm.z*1.36))*(.6+.43*speed);
        }
        if (cut.w>.16 && k<.31) {
            kind=0;
            color=mix(color,vec3(1.),.57);
            power*=1.+3.2*cut.w;
        }
        if (returning) {
            float warmth = smoothstep(158.38,161.78,time);
            color = mix(vec3(.036,.38,.46),color,warmth);
            power *= warmth;
        }
        power*=1.-.975*sink;
        power*=1.-.32*outline;
        if (orbitTail) power*=1.-smoothstep(145.18,147.6,time);
        amber=(1.-smoothstep(188.55,208.,time))*(returning ? smoothstep(158.38,162.66,time) : 1.);
        blur+=inside*.004*smoothstep(.17,.47,abs(p.z));
    } else if (phase==2 || phase==4 || waterTail) {
        float gather=smoothstep(256.42,261.21,time);
        float interference=sin(18.*p.x-4.*currents.x+8.*p.z)*cos(16.*p.z+2.6*currents.y);
        color=mix(vec3(.024,.42,1.),vec3(.55,.17,1.),.5+.5*interference);
        power=(.002+.068*pow(abs(interference),6.)+.094*star*rhythm.z)*gain.x;
        if (phase==2) power*=smoothstep(147.4,149.1,time);
        if (waterTail) {
            float warmth = smoothstep(158.38,162.66,time);
            color = mix(color,vec3(.99,.43,.12),warmth);
            power *= 1.-warmth;
        }
        activeShare=mix(.23,.76,gather);
        power=mix(power,gain.x*(.014+.067*b*b+.23*star*(.25+cut.z)+.43*cut.w),gather);
        radius*=.81;
    } else {
        // Identical moving texture coordinates on both sides of the cut.
        // Gold changes on the score. The live upper band controls the
        // number, sharpness and freedom of the fragments independently.
        float shine=.5+.5*cos(8.*p.x-12.*p.y+6.*p.z+currents.y*1.5);
        color=mix(vec3(1.,.16,.073),vec3(1.,.71,.34),.78*shine+.22*b);
        color=mix(color,vec3(1.,.94,.81),pow(k,5.));
        float fleck=pow(.5+.5*cos(33.*a+46.*p.x+31.*p.y+currents.y*(4.+12.*k)),7.);
        power=(.014+.067*b*b+.23*star*(.25+cut.z)+.43*cut.w);
        float sparkle=mix(fleck,fleck*fleck,chorus);
        power+=freedom*(.048-.029*chorus+(.91+.13*chorus)*sparkle+.61*star+.39*pow(a,6.))*(.48+1.1*b);
        power*=gain.y*(1.-.16*smoothstep(301.67,308.,time));
        if (gl_InstanceID<terrainGrid.z) power*=1.-smoothstep(301.67,308.,time);
        activeShare=.76+.24*freedom;
        radius*=.81+.26*freedom*pow(b,3.);
        blur+=.005*smoothstep(.4,.78,p.z);
    }

    // Give the dispersed orbit a single continuous exposure across the cue.
    float tangle=smoothstep(226.43,227.32,time)*(1.-smoothstep(228.51,230.82,time));
    if (time>222. && time<231.9) {
        float flow = smoothstep(222.,225.6,time)*(1.-smoothstep(228.5,231.9,time));
        float widen = smoothstep(226.26,229.7,time);
        vec3 mist = mix(vec3(.075,.24,.88),vec3(.32,.64,1.),b);
        color = mix(color,mist,flow);
        float sparkle = .003+.054*pow(a,5.)+star*(.042+.021*rhythm.z);
        power = mix(power,sparkle*(.88+3.1*widen),flow);
        // Preserve bright knots among the sheared, loose grains.
        float knot=.5+.5*cos(23.*p.x-14.*p.z+1.6*sin(17.*p.y+currents.y)+currents.x);
        power*=1.+tangle*(.49+sq(knot)*(2.1+1.9*rhythm.w));
        radius = mix(radius,.00135+.00146*b,flow);
        activeShare = mix(activeShare,.34+.09*widen,flow);
        if (flow>a) kind=0;
    }

    // Perspective, finite shutter time and a depth-dependent circle of confusion.
    float depth=1./max(.18,framing.x-p.z*.87);
    float sizeFactor=depth*sqrt(framing.x);
    vec2 center=vec2(.888889,.5)+(p.xy-camera)*depth;

    // Expose the particles independently: dark ink holds the silhouette
    // against ivory, and a layer of luminous grains appears in the shadows.
    if (amber>0.) {
        float sky=warmthAt(center*vec2(.5625,1.))*sun.z;
        float shadow=1.-smoothstep(.12,.71,sky);
        if (kind==2) {
            color*=.35+.41*shadow;
            power*=1.15+1.26*sky;
            radius*=1.+.17*sky;
            if (a<shadow*amber*.46) {
                kind=0;
                color=mix(vec3(.14,.72,.67),vec3(1.,.49,.105),step(.42,family));
                power*=.15+.48*star+.25*cut.w;
            }
        } else {
            power*=.86+1.18*shadow;
        }
        if (kind==0) power*=mix(1.,grainLight,amber);
    }

    float sky=skyShare(hash(id+3472u));
    if (sky>0.) {
        // Light travels across the suspended grains even where their
        // velocities are low. Leave dark lanes between the lit clusters.
        float u=.5+.43*(p.x-.889)+.19*p.y+.11*p.z;
        vec4 pulse=folds(u,lane,p.z);
        float veil=.5+.5*sin(4.7*p.x+6.8*p.y+5.1*p.z+.39*currents.x+1.3*sin(6.*p.x-.21*currents.y));
        float flare=pow(.5+.5*sin(41.*b+(1.5+2.7*k)*currents.y),9.);
        float shine=(.039+.35*sq(veil)+.68*flare+.83*pulse.x+1.63*pulse.w)*(.24+1.36*sq(k));
        float channel=sin(3.48*p.x-4.5*p.y+.34*currents.x+1.4*sin(4.*p.y+currents.z));
        shine*=mix(.15,1.58,smoothstep(-.71,.95,channel+.46*veil));
        float hue=smoothstep(.33,.73,.61*family+.39*veil);
        vec3 dust=mix(vec3(.065,.7,.68),vec3(1.,.52,.105),hue);
        dust=mix(dust,vec3(1.,.92,.72),.68*flare);
        float share=smoothstep(.09,.77,sky);
        if (phase==6) {
            shine*=.53*smoothstep(318.23,322.,time)*(1.-smoothstep(347.,354.47,time));
            dust=mix(dust,vec3(.06,.77,.38),.38);
        }
        if (orbitTail) shine*=1.-smoothstep(145.18,147.6,time);
        if (phase!=6) shine*=grainLight;
        if (kind==0 || b<share) {
            kind=0;
            color=mix(color,dust,share);
            power=mix(power,shine,share);
        }
        radius=mix(radius,.0014+.0021*sq(a)+.0054*pow(b,23.),share);
        activeShare=mix(activeShare,.88,share);
    }

    if (phase==1 && time<62.71) {
        float flight=firstFlight(hash(id+3761u),hash(id+1810u));
        float gold=1.-smoothstep(.16,.74,flight);
        if (gold>a) {
            kind=0;
            color=mix(color,vec3(1.,.48+.31*b,.06+.24*k),gold);
            power=mix(power,.11+.54*star+.43*pow(b,4.),gold);
        }
        radius*=1.-.42*gold;
        power*=smoothstep(0.,.073,flight)*(.19+.81*smoothstep(.01,.44,flight));
        activeShare=mix(activeShare,1.,gold);
    }

    // A short exposure keeps grains on the focal plane legible even
    // while the surrounding filaments stretch. Focus rides the near pass.
    float focusError=abs(p.z/framing.x-rack);
    float focus=mix(smoothstep(.09,.59,abs(p.z)),smoothstep(.19,.65,focusError),amber);
    // Keep the high-band release in focus through the depth of the cloud.
    // A few close grains can still drift across the lens.
    float nearGrain=smoothstep(.46,.76,p.z/framing.x)*smoothstep(.75,.96,a);
    float sharp=chorus*(1.-nearGrain);
    focus=mix(focus,smoothstep(.32,.74,focusError),sharp);
    blur+=focus*(.003+.014*pow(a,4.))*(1.-.64*amber);
    blur*=(1.-.64*freedom)*(1.-.94*sharp);
    float distant=smoothstep(290.36,296.,time);
    blur*=(1.-.83*distant)*(1.-.72*sky)*(1.-.83*tangle);
    radius*=1.-.33*distant;
    radius*=sizeFactor*(1.+.63*fly)*(1.-.35*sharp);
    power*=1.+1.02*sharp;
    float extent=max(1.05*pixel,radius+blur*sizeFactor);
    vec2 axis=vel.xy*inversesqrt(max(1.e-10,dot(vel.xy,vel.xy)));
    float trail=min(.041,.0048*length(vel.xy)*depth)*(1.-focus);
    float crisp=amber*(1.-smoothstep(.66,.86,k));
    trail=mix(trail,min(.004,trail*.21),crisp);
    if (phase==5) trail*=1.-.89*freedom;
    trail=mix(trail,min(.0013,trail*.21),max(tangle,max(sharp,distant)));
    local=position.xy;
    vec2 offset=extent*local;
    offset+=axis*dot(axis,local)*trail;
    power*=life*(1.-smoothstep(activeShare,activeShare+.04,hash(id+1u)));
    power*=pow(radius/extent,1.48)*extent/(extent+trail);
    power*=1.-smoothstep(.71,.91,p.z)*(1.-fly);
    if (phase==5 && time>=308.) {
        scatter(center,offset,color,power,blur);
        float focusLimit = mix(.005,.002,smoothstep(308.,314.,time));
        kind=blur>focusLimit ? 3 : 0;
    } else if (blur>.005 && kind==0) kind=3;
    center+=shake;
    tint=vec4(color*particleLight(center),power);
    gl_Position=power<.00005 ? vec4(2.,2.,0.,1.) :
        vec4((center.x+offset.x)*1.125-1.,1.-2.*(center.y+offset.y),0.,1.);
}
