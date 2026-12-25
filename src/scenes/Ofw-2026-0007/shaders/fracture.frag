#version 330 core
uniform sampler2D imageNow, beforeBeat, beforeNote, older;
uniform float time, freedom, tail;
uniform vec3 effects; // displacement, edge light, temporal mix
in vec2 uv;
out vec4 frag;
float sq(float a) {return a*a;}
#pragma include "response.glsl"

float energy(vec3 c) {return dot(c,vec3(.28,.61,.11));}
// Reflect only samples from torn edges. The full plate always covers the frame.
vec2 edge(vec2 q) {return 1.-abs(1.-abs(q));}
// Signed distance to two edges with different slopes. The heavy end is
// off centre and both tips have zero thickness. y returns a single lip.
vec2 blade(float u,float d,float span,float width,float peak,float px) {
    float t=u/span;
    float taper=min((1.+t)/(1.+peak),(1.-t)/(1.-peak));
    float side=d-.26*width*taper;
    float inside=min(width*taper-abs(side),span-abs(u));
    float edgeLight=1.-smoothstep(.0,1.37*px,abs(side-width*taper));
    return vec2(smoothstep(-.63*px,.63*px,inside),edgeLight*smoothstep(0.,.23,taper));
}

// Bound the displacement in both directions, in picture-height units.
float fragmentMask(float u,float d,float span,float width,float px) {
    float outside=max(abs(u)-span,abs(d)-width);
    return 1.-smoothstep(-.6*px,.6*px,outside);
}

// Look for a grain against the local sky, including dark ink on apricot.
// A nearly uniform neighbourhood has no reliable hue, so use white there.
vec3 grainTint(vec2 p,vec3 center) {
    vec2 stepUV=vec2(.5625,1.)*.008;
    vec3 a=texture(imageNow,edge(p+stepUV)).rgb;
    vec3 b=texture(imageNow,edge(p-stepUV)).rgb;
    vec3 c=texture(imageNow,edge(p+vec2(stepUV.x,-stepUV.y))).rgb;
    vec3 d=texture(imageNow,edge(p-vec2(stepUV.x,-stepUV.y))).rgb;
    vec3 field=(a+b+c+d)*.25;
    vec3 grain=center;
    if (length(a-field)>length(grain-field)) grain=a;
    if (length(b-field)>length(grain-field)) grain=b;
    if (length(c-field)>length(grain-field)) grain=c;
    if (length(d-field)>length(grain-field)) grain=d;
    float peak=max(grain.r,max(grain.g,grain.b));
    float confidence=smoothstep(.005,.067,length(grain-field))*smoothstep(.006,.049,peak);
    return mix(vec3(1.),grain/max(.001,peak),.94*confidence);
}

void main() {
    vec3 now=texture(imageNow,uv).rgb;
    vec3 prior=texture(beforeBeat,uv).rgb;
    vec3 paused=texture(beforeNote,uv).rgb;
    vec3 old=texture(older,uv).rgb;
    float bass=rhythm.x;
    float fine=rhythm.z;
    float bright=energy(now);
    // A local edge estimate from the density of the *previous* particles
    // fixes the fracture direction during an attack, even after camera recoil.
    vec2 grad=vec2(energy(texture(beforeBeat,uv+vec2(.012,0.)).rgb),
                   energy(texture(beforeBeat,uv+vec2(0.,.012)).rgb))-energy(prior);
    grad=clamp(3.1*grad,vec2(-1.),vec2(1.));
    // The sky can be brighter than the ink. A smooth sky alone should
    // never turn a whole strip into opaque paint.
    float contrast=abs(energy(paused)-energy(old))+.65*abs(bright-energy(prior));
    float live=smoothstep(.018,.27,contrast+.79*length(grad));
    vec2 q=vec2(1.778*(uv.x-.5),uv.y-.5);
    float inset=smoothstep(.038,.11,min(.889-abs(q.x),.5-abs(q.y)));
    float quiet=smoothstep(225.95,226.33,time)*(1.-smoothstep(255.8,257.4,time));
    float close=smoothstep(94.27,102.,time)*(1.-smoothstep(120.67,129.,time));
    float inversion=smoothstep(188.55,202.,time)*(1.-smoothstep(222.,226.26,time));
    float dusk=smoothstep(140.,146.8,time)*(1.-smoothstep(160.,165.,time));
    float choir=smoothstep(305.,318.23,time);
    float opening=1.-smoothstep(45.,52.8,time);
    float gap=smoothstep(49.,53.,time)*(1.-smoothstep(59.8,60.52,time));
    // At the aerial handoff the fragments briefly share one viewpoint.
    float meet=1.-smoothstep(.03,.84,abs(time-301.67));
    float settle=(1.-.86*meet)*(1.-smoothstep(353.8,356.2,time));
    vec2 slip=vec2(0.);
    float freeze=0., torn=0., motion=0.;
    float glint=0., white=0.;
    float px=1./float(textureSize(imageNow,0).y);
    float hair=max(px,.00086);

    // Each impact cuts along its own oblique plane. Plates next to the
    // fault stay displaced longer than the camera, across subsequent hits.
    for (int i=0;i<5;++i) {
        vec4 h=hits[i];
        if (h.y<=0. || h.x>1.41) continue;
        float dir=h.w>.5 ? 1. : -1.;
        float angle=(h.w-.5)*1.41+inversion*.67;
        angle*=1.-.68*choir;
        vec2 normal=vec2(sin(angle),cos(angle));
        float d=dot(q,normal)-.73*(h.z-.48)-.19*(h.w-.46);
        vec2 along=vec2(normal.y,-normal.x);
        float age=h.x-.085*inversion*(.5+q.y);
        float impact=h.y*(1.-quiet)*smoothstep(-.018,.009,age);
        float snap=impact*exp(-9.*max(0.,age));
        float hold=impact*(1.-smoothstep(.17,1.4,age))*exp(-(2.36-.84*h.y)*max(0.,age));
        // The returning kick picks one seam between 30% and 70% of the
        // frame. Its position stays fixed throughout this displacement.
        vec4 previous=hits[i+1];
        bool divide=previous.y>0. && previous.x-h.x>1.28 && (time<226.26 || time>=264.35);
        if (divide) {
            vec2 axis=h.z>.48 ? vec2(1.,0.) : vec2(0.,1.);
            float seam=.5+.20*sin(11.*h.z+8.3*h.w);
            float side=step(0.,dir*(dot(uv,axis)-seam));
            float shift=h.y*smoothstep(-.012,.018,h.x)*(1.-smoothstep(.07,.32,h.x));
            slip+=side*dir*axis.yx*vec2(.144,.21)*shift;
            continue;
        }
        // The three pieces share the strike's direction but have separate
        // lengths and staggered ends. No seam crosses the full image.
        float u=dot(q,along)-.29*sin(9.*h.z+4.*h.w);
        float weight=min(1.,h.y);
        float width=.023+.026*weight+.012*bass+.006*choir;
        float span=.23+.118*weight+.036*bass;
        // Keep the original dimensions as a floor. A strong attack can
        // stretch the plate lengthwise or deepen it across the strike.
        float push=smoothstep(.53,.94,weight);
        float aspect=smoothstep(.18,.82,h.w);
        span*=1.+push*mix(.12,.56,aspect);
        width*=1.+push*mix(.89,.17,aspect);
        float mainCut=fragmentMask(u,d,span,width,px);
        float shard=fragmentMask(u+dir*span*1.21,d-dir*width*1.08,.32*span,.49*width,px);
        float plate=(mainCut+.79*shard)*inset;
        float rim=fragmentMask(u-.59*span*dir,d+dir*width*1.54,.63*span,.25*width,px)*inset;
        float cell=plate+.53*rim;
        slip+=dir*along*(plate*(.126*snap+.084*hold)-rim*(.072*snap+.047*hold));
        slip+=normal*plate*(.023+.042*bass+.032*choir)*hold;
        freeze=max(freeze,cell*(snap+.84*hold));
        torn+=rim*hold+plate*.56*snap*(.24+.76*live);
        motion+=dir*cell*hold;
    }

    // Smaller attacks cut across a travelling bundle. The secondary cut
    // diverges from the first and tapers away before the recoil has ended.
    for (int j=0;j<6;++j) {
        vec4 n=notes[j];
        if (n.y<=0. || n.x>.74) continue;
        float dir=n.z<.5 ? -1. : 1.;
        float age=n.x;
        float attack=n.y*exp(-age*(17.-10.*freedom));
        float life=n.y*(1.-smoothstep(.08,.74,age))*exp(-(5.3-2.7*freedom)*age);
        float bearing=sin(19.*n.z+8.2*n.w+4.7*n.y);
        vec2 axis=normalize(vec2(1.,.94*bearing+.45*inversion-.28*choir));
        float center=.263*sin(12.9*n.z+5.4*n.w)-.092*(opening+choir);
        vec2 offset=q-vec2(1.19*(n.z-.5),center);
        float u=dot(offset,axis);
        float d=dot(offset,vec2(-axis.y,axis.x))+.012*dot(grad,axis);
        d+=(.011+.035*freedom)*abs(3.*u+.36*dir)+.006*live*dir;
        float hard=smoothstep(.31,.79,n.y+.22*n.w);
        float span=.085+.085*min(1.,n.y)+.027*close+.043*freedom+.049*hard;
        float width=(.006+.013*n.w+.010*n.y+.012*freedom)*(1.-.68*quiet);
        vec2 cut=blade(u,d,span,width,.57*bearing,hair);
        float lip=blade(u+.43*span*dir,d-dir*(width*1.62+.09*u),.76*span,.34*width,-.42*dir,px).x;
        float echo=blade(u-.58*span*bearing,d+dir*(width*2.3-.16*u),span*.67,.64*width,.4*dir,px).x;
        float gate=(1.-.81*gap)*(.66+.39*fine+.52*freedom+.36*close);
        gate*=.69+.34*live+.29*hard+.42*opening+.24*quiet;
        float detail=echo*(freedom+.43*fine);
        float affected=(cut.x+lip+detail)*gate;
        float shift=(.082+.17*n.w+.18*freedom)*(attack+.31*life);
        slip+=axis*(dir*shift*(affected-1.75*lip*gate)+u*affected*life*(.36+.49*freedom));
        slip+=vec2(-axis.y,axis.x)*affected*attack*.052*bearing;
        freeze=max(freeze,cut.x*life*gate*(1.18+.56*opening));
        torn+=affected*life*(.65+.86*freedom);

        // Sustained treble leaves a short offset next to a lit incision.
        float sweep=freedom*smoothstep(.29,.72,n.w+.31*n.y);
        float growth=smoothstep(.38,.97,n.y);
        float plate=fragmentMask(u-.12*dir,dot(offset,vec2(-axis.y,axis.x)),
                                 .218+.097*hard+.14*growth*n.w,
                                 (1.37+.96*growth)*width,px)*sweep*inset;
        slip+=axis*dir*shift*plate*.51;
        freeze=max(freeze,plate*life);
        torn+=plate*life;
        float spark=(attack+.16*life)*gate*(.35+.86*live+.28*hard)*(1.-.79*quiet);
        float slash=(.35*cut.x+.86*lip+.54*detail+.44*cut.y)*spark;
        glint+=slash;
        white+=slash*smoothstep(.24,.79,bearing);
    }

    float ink=clamp(freeze+.55*torn,0.,1.);
    vec2 at=edge(uv-effects.x*slip*settle);
    vec3 c=texture(imageNow,at).rgb;
    vec3 source=c;
    float held=energy(texture(beforeBeat,edge(at+effects.x*vec2(.035*motion,-.024*bass))).rgb);
    float shard=mix(energy(texture(beforeNote,at).rgb),held,smoothstep(.16,.72,bass));
    float layers=clamp(torn+.37*freedom*live+.26*ink*(dusk+inversion),0.,1.);
    layers*=1.-.88*quiet;
    vec2 across=edge(uv+effects.x*vec2(.118*motion+.66*slip.x,
                           .31*slip.y+.071*inversion*sign(q.y)-.07*choir*bass));
    float ghost=energy(texture(older,across).rgb);

    // One displaced RGB sample. History carries luminance only. Bright
    // fragments modulate that sample and leave a neutral echo on dark ink.
    float reflectance=energy(c);
    float retain=clamp(effects.z*freeze*(1.+.43*freedom)*settle,0.,.94);
    float overlap=clamp(effects.z*layers*settle,0.,1.);
    float past=mix(shard,ghost,.59*overlap);
    float change=max(retain,.72*overlap);
    c*=mix(1.,clamp((past+.03)/(reflectance+.03),.08,2.12),change);
    float after=change*max(0.,past-1.45*reflectance)*.35;
    after+=overlap*abs(ghost-shard)*(.15+.15*freedom);
    c+=vec3(after*(1.-.71*smoothstep(.1,.82,reflectance)));
    if (glint>.001) {
        vec3 local=bright>reflectance ? grainTint(uv,now) : grainTint(at,source);
        vec3 tint=mix(local,vec3(1.),white/glint);
        float shine=min(1.12,glint)*(.29+1.94*min(1.,bright+reflectance));
        c+=tint*effects.y*settle*shine;
    }

    // A single stationary, fading fragment at the end of the score.
    float last=smoothstep(354.47,356.2,time)*smoothstep(.01,.09,notes[0].y);
    float trace=blade(q.x+.17,q.y+(.08+.15*notes[0].w)*q.x+.10,.36,.031,-.34,px).x;
    c+=vec3(last*tail*effects.z*trace*energy(old));
    frag=vec4(max(c,vec3(0.)),1.);
}
