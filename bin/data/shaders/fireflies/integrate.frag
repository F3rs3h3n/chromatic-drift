#version 330 core
// One fixed 1/60 s integration step. Ping-pong avoids order dependence:
// daughters and their neighbours always read the previous generation.
uniform sampler2D locations, speeds;
uniform bool initialize, entering;
uniform int tick, phase;
uniform float time, scroll;
uniform vec3 lead, echo, distant;
uniform vec4 music; // bass, mid attack, transient, treble
uniform vec4 drive; // kick, mid sustain, spectral flux, long energy
layout(location=0) out vec4 nextPosition;
layout(location=1) out vec4 nextVelocity;

const float dt=1./60., tau=6.283185307;
const vec3 pool=vec3(.81,.603,0.);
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

// A soft core pushes grains apart. The outer force draws them in while
// a transverse component transfers angular momentum around a moving axis.
vec3 well(vec3 d,vec3 axis,float twist,float core) {
    float r2=dot(d,d)+.002;
    return (d*(1.-core/r2)+twist*cross(axis,d))/(.064+r2);
}

void main() {
    ivec2 cell=ivec2(gl_FragCoord.xy);
    uint id=uint(cell.y*textureSize(locations,0).x+cell.x);
    uint pairId=id/2u;
    float family=hash(pairId+741u);
    int group=family<.44 ? 0 : family<.77 ? 1 : 2;
    float k=hash(id+129u);
    // A minority of grains diffuse away from the narrow incoming jets.
    // The rest keep a shared velocity until shear separates them.
    float spread=.032+.968*smoothstep(.64,.995,hash(id+24312u));
    float clock=time*.72;
    vec3 src=group==0 ? lead : group==1 ? echo : distant;
    ivec2 partner=ivec2(cell.x^1,cell.y);
    vec4 pos=initialize ? vec4(0.) : texelFetch(locations,cell,0);
    vec4 vel=initialize ? vec4(0.) : texelFetch(speeds,cell,0);
    vec4 peer=initialize ? vec4(0.) : texelFetch(locations,partner,0);
    vec3 p=pos.xyz, v=vel.xyz;
    float age=pos.w+dt, life=vel.w;
    bool orbit=phase==1 || phase==3;
    bool water=phase==2 || phase==4;
    bool seeds=phase==5;
    float fold=smoothstep(256.42,263.4,time);
    float opening=time-264.;
    float settle=smoothstep(290.36,316.,time);

    // Keep each traveller alive with its original inertia while it joins
    // the moving wave. Recycling a slot here would break its trajectory.
    if (seeds && time>=308. && !initialize) {
        v = (v + .082*dt*curlNoise(3.7*p,clock))*exp(-1.52*dt);
        nextPosition = vec4(p+dt*v,pos.w);
        nextVelocity = vec4(v,life);
        return;
    }

    // Reuse a slot when its particle dies. All randomness is indexed by
    // slot and birth tick, never by wall clock or display-frame count.
    // Preserve position and momentum at both sides of the interlude and
    // across the low-energy release. The chorus has its own impulse below.
    bool carry=phase==2 || phase==3 || phase==4;
    bool resetCloud=entering && (!carry || initialize);
    bool birth=resetCloud || age>=life;
    // A common attractor carries the tight orbit out into shallow ripples.
    // Outer grains lead, then successively smaller radii follow them.
    float loosen = smoothstep(222.,225.6,time)*(1.-smoothstep(229.15,231.9,time));
    vec3 crest = vec3(.58,.59,0.);
    if (loosen>0.) {
        float shell = sqrt(hash(id+7512u));
        float angle = tau*hash(id+1257u);
        float t = max(0.,time-226.26-1.75*(1.-shell));
        float fringe = pow(hash(id+691u),7.);
        float distance = .014+.107*shell+.18*(t-.84*(1.-exp(-t/.84)));
        distance += .086*fringe;
        float theta = angle+.16*sin(.88*time+shell*3.)+.1*t;
        distance *= 1.+.059*sin(theta*3.+.73*time)+.04*cos(angle*5.-time);
        vec2 d = distance*vec2(cos(theta),sin(theta));
        float y = .013*sin(19.*distance-1.62*time+theta)+(.032+.063*fringe)*(k-.5);
        crest += vec3(d.x,.26*d.y+y+.016*sin(22.*d.x+1.47*time),.16*d.y);
    }
    if (birth) {
        uint seed=id+uint(tick)*15823u;
        float a=hash(seed+132u), b=hash(seed+513u), h=hash(seed+831u);
        vec3 ray=sphere(a*tau,2.*b-1.);
        life=1.35+3.45*h;
        age=resetCloud ? life*hash(id+452u)*.94 : 0.;
        if (orbit) {
            float jetId=floor(family*11.);
            float w=clock*1.26+float(group)*2.094+.43*sin(2.4*jetId+.48*clock);
            vec3 jet=vec3(cos(w),.58*sin(w*1.31),.46*sin(.67*w));
            p=src+ray*(.0015+.056*h*spread);
            v=(.38+.23*sin(.93*clock+.65*jetId))*jet+ray*(.003+.19*spread);
            if (resetCloud) {
                float turn=age*(.38+.36*family);
                p+=v*age*.23+.29*turn*vec3(cos(w+turn),sin(w+turn),.26*ray.z);
            }
        } else if (water) {
            p=vec3(1.95*a-.09,.48+.25*(b-.5),1.48*(h-.5));
            v=vec3(.08*sin(10.*b),.015*cos(tau*a),.056*cos(tau*h));
            p=mix(p,pool+ray*.035,fold);
        } else if (seeds && entering) {
            // Release the actual converged 3D cloud. No repeated impulse.
            if (initialize) p=pool+ray*.026;
            v=ray*vec3(2.85,1.96,2.53)*(.18+1.1*sq(h));
            v.y-=1.02*b;
            // A fraction of the cloud leaves on coherent, slightly curved
            // paths. Differential drag will separate the threads in depth.
            if (k<.36) {
                float jet = floor(23.*family);
                float angle = jet*2.39996+.16*sin(1.73*jet)+(.032+.32*spread)*(a-.5);
                float depth = .44*sin(2.61*jet)+.085*(a-.5);
                vec3 path = sphere(angle,depth);
                v = path*vec3(3.72,2.41,3.91)*(.36+1.08*h);
                v.y -= .61*h;
            }
            if (k>.97) v.z+=2.85;
            age=.13;
            life=1.35+3.1*h;
        } else if (seeds) {
            float born=smoothstep(1.34+1.64*float(group),3.2+1.64*float(group),opening);
            float rootAngle=floor(family*9.)*2.39996+.62*sin(clock*.71+float(group));
            vec3 branch=sphere(rootAngle,.66*sin(rootAngle*2.3));
            // Refill from curved streams of receding light so the opening
            // grows into the first branches without forming a stationary shell.
            float arc = rootAngle+.84*opening+1.16*h;
            vec3 tail = vec3(.58*cos(arc),.33*sin(arc*1.37),.26*cos(arc*.93));
            p=mix(pool+tail*(.32+.69*h),src,born)+ray*(.0008+.027*spread+.036*(1.-born));
            v=branch*(.17+.036*spread*h)+ray*(.002+.064*spread)+vec3(.07,-.04,.025);
            v+=(1.-born)*vec3(-.26*sin(arc),.22*cos(arc*1.37),.11*sin(arc*.93));
            life=2.86+2.47*h;
        } else {
            float drift=phase==6 ? -1. : 1.;
            p=src+ray*(.006+.063*sq(h));
            v=vec3(.135*drift,-.094,.02)+ray*(.044+.147*h);
            if (entering) p+=age*v*.24;
            life=1.16+2.84*h;
        }
        if (loosen>0.) {
            p=mix(p,crest+.006*ray,loosen);
            v=mix(v,.02*ray,loosen);
        }
        // Treble splits a living parent into two diverging paths.
        if (!entering && (id&1u)==1u && peer.w>.17 && h<.11+.61*music.w && !water) {
            p=peer.xyz+.0009*ray;
            v=texelFetch(speeds,partner,0).xyz+ray*(.018+.118*music.w)*(.27+.73*spread);
            life*=.67;
        }
    }

    vec3 twist=curlNoise(p*3.7,clock);
    vec3 detail=curlNoise(p*12.8+twist*.68,1.48*clock);
    vec3 eddy=curlNoise(41.*p,clock*2.7);
    vec3 flow=twist+(.24+.38*drive.w)*detail+(.052+.19*music.w)*eddy;
    vec3 force=vec3(0.);
    float drag=1.24;
    if (!birth) {
        vec3 d=peer.xyz-p;
        float d2=dot(d,d)+.00003;
        force+=d*(1.34-.00094/d2)*exp(-21.*d2)*(.042+.95*spread);
    }

    if (orbit) {
        float inversion=smoothstep(188.55,210.6,time);
        float top=smoothstep(120.67,131.,time)*(1.-smoothstep(145.18,158.38,time));
        float lock=smoothstep(214.94,226.26,time);
        vec3 axis=normalize(vec3(.54*sin(clock*.47),.81*cos(clock*.29)*(1.-top),.61+top));
        float spin=(.86+.64*drive.y+.27*music.y)*(1.-2.*inversion);
        vec3 g=well(lead-p,axis,spin,.009)+.72*well(echo-p,axis.yzx,-spin,.006)
              +.63*well(distant-p,axis.zxy,.74*spin,.005);
        float coherence=.5+.5*cos(.71*clock+.83*float(group));
        force+=g*(.117+.12*music.x)+(.12+.15*drive.z)*flow;
        force+=(.23+.23*coherence)*well(src-p,axis,spin*(group==1 ? -1.:1.),.018);
        force+=1.36*(vec3(.88889,.5,0.)-p);
        force.y+=.72*(.5-p.y);
        force.z-=p.z*(.92+top*6.);
        force=mix(force,(pool-vec3(.23,.037,0.)-p)*28.,lock);
        drag=mix(1.13,8.4,lock);
    } else if (water) {
        vec2 xz=p.xz;
        float d1=length(xz-vec2(.53,.32)), d2=length(xz-vec2(1.26,-.27));
        float w=sin(15.*d1-3.42*time)+.69*sin(21.*d2-4.05*time);
        float y=.5+.058*w+.033*detail.y;
        force+=vec3(.076*twist.x, (y-p.y)*22., .11*twist.z-p.z*.16);
        force+=.34*music.z*vec3(detail.x,twist.z,0.);
        force=mix(force,26.*(pool-p)+.11*flow,fold);
        drag=mix(1.68,8.1,fold);
        if (phase==2)
            force=mix(.18*flow,force,smoothstep(145.18,147.6,time));
    } else if (seeds) {
        float grow=smoothstep(1.4,3.7,opening);
        drag=mix(3.65,1.19,grow);
        if (k<.36 && opening<2.65) {
            float jet = floor(23.*family);
            float turn = 1.-smoothstep(.34,2.65,opening);
            vec3 lateral = vec3(-v.y,v.x,.28*v.x);
            force += turn*(lateral*(1.28*cos(jet)+.57*drive.y)+.29*flow);
            drag -= .58*turn;
        }
        vec3 axis=normalize(vec3(.49*sin(clock),.74*cos(.46*clock),1.));
        force+=flow*(.12+.13*drive.y+.071*music.y);
        // Coarse branches share a trunk. Finer branches separate later;
        // the tree is regenerated whenever any of its particles is born.
        if (opening>1.37) {
            vec3 forks=vec3(0.);
            for(int j=0;j<4;j++) {
                float level=float(j);
                float limb=floor(family*9.*exp2(level));
                float turn=limb*2.39996+sin(.43*clock+level);
                forks+=sphere(turn,.68*cos(limb))*exp2(-.49*level)
                    *smoothstep(.22+.41*level,.69+.41*level,age);
            }
            float rejoin=.5+.5*cos(1.2*opening+floor(family*9.)*.77);
            force+=grow*(.41*forks+vec3(.056,-.072,.02)+
                    (.092+.26*rejoin)*well(src-p,axis,.63,.0032));
            force-=grow*.78*(p-vec3(.91,.46,0.));
            force.y+=settle*3.4*(.56+.12*sin(5.3*p.x+clock)-p.y);
        }
    } else {
        float signX=phase==6 ? -1. : 1.;
        p.x-=scroll*(.92+.45*p.z);
        float crest=.57+.135*sin(4.*p.x+clock)+.094*sin(7.*p.x-2.66*p.z-clock*.64);
        force+=flow*(.18+.14*drive.y+.11*music.y);
        force+=vec3(signX*.083, (crest-p.y)*(1.62+music.x),-.56*p.z);
        force+=.08*well(src-p,vec3(0.,0.,1.),.89,.004);
    }
    if (loosen>0.) {
        force=mix(force,36.*(crest-p)+.064*flow,loosen);
        drag=mix(drag,10.4,loosen);
    }
    vec3 offset=p-src;
    float nearSource=exp(-14.*dot(offset,offset));
    force+=nearSource*(offset*5.1*drive.x+detail*drive.z*.27);
    v=(v+dt*force)*exp(-drag*dt);
    p+=v*dt;
    nextPosition=vec4(p,age);
    nextVelocity=vec4(v,life);
}
