uniform vec4 motion, sound, landing;
const float tau = 6.2831853;
const vec3 honey = vec3(1.,.41,.022);
vec2 polar(float a) { return vec2(cos(a),sin(a)); }

// Close-up spray at the chorus only. The lights over the hills are single points.
vec2 goldGrain(uint seed,int slot,float clock,out float heat) {
    uint key = seed+uint(slot)*547u;
    float a = hash(key+87u), b = hash(key+962u);
    float angle = tau*hash(key+441u)+clock*(.83+1.46*b);
    float z = .84*(2.*a-1.)+.14*sin(2.1*clock+tau*b);
    float wave = sin(3.*angle+4.4*z-2.56*clock);
    float r = (.34+.6*b+.22*wave)*sqrt(1.-z*z);
    vec2 xy = polar(angle)*r;
    heat = clamp(.42+.21*wave+.36*sin(1.46*clock+6.*b),0.,1.);
    return vec2(xy.x,.82*xy.y+.51*z)*(1.+.19*z);
}

// Both passes evaluate the same world-space column and moving crest.
void terrainPoint(int id, out vec2 p, out float radius, out vec3 color,
                  out float weight, out float blur) {
    float pan = motion.x, zoom = motion.y, aerial = motion.z;
    // Integrate a smooth reduction of the flow speed near the final rest.
    float progress = clamp((time-348.5)/7.7,0.,1.);
    float clock = time-6.1*progress*progress*(1.-progress/3.);
    // Wrap only outside the frustum. Each physical grain keeps its own seed.
    int column = id%600 + int(floor(pan*150.))-300;
    int row = id/600;
    bool gold = id>=600*180;
    if (gold) {
        int light = id-600*180;
        // Keep a fixed destination for each light until the camera has arrived.
        float anchor = time>=308. && time<318.23 && pan>0. ? 7.84 : pan;
        column = 2*(light+int(floor(anchor*75.))-150);
        row = int(180.*hash(uint(column)+11u));
    }
    uint key = uint(column + 1709*row);
    float a = hash(key), b = hash(key+19u), k = hash(key+300u);
    float x = (float(column)+.88*a)/150.;
    float z = (float(row)+.86*b)/180.;
    // Advect every grain through crossing currents. Each depth stratum
    // advances at a different rate and folds locally at a moving shear line.
    float t=clock*.47;
    float current=sin(x*3.8+5.2*z-1.15*t);
    float warp=sin(x*6.1-7.3*z+.84*t+.89*current);
    float tide=cos(8.4*z+2.7*x-.57*t);
    x+=.114*current+.086*tide+.054*warp;
    z+=.133*warp+.095*tide+.02*sin(16.*x+15.*z+2.*t);
    float perspective=1.+.82*(z-.55)*(1.-aerial);
    float y = .63 + .22*(z-.55) + 2.27*sq(max(z-.55,0.)) + .103*sin(3.6*x+7.*z) + .064*sin(6.4*x-10.*z)
        + .032*cos(2.8*x+22.*z);
    y += .088*warp+.112*current+.058*sin(8.*x-6.*z+.81*t+warp);
    y += (.013+.016*sound.x)*sin(12.*x+17.*z+1.49*clock);
    y += (.01+.084*pow(b,6.))*(a-.5);
    p = vec2(.888889+zoom*(x-pan)*perspective,
        .60+zoom*(mix(y,.53+1.05*(z-.55),aerial)-.60)+motion.w*.083*sin(3.*x+clock*1.9));
    float dof = smoothstep(.11,.52,abs(z-.55))*(1.-.8*aerial);
    float crest=.5+.5*cos(3.8*x+16.*z+warp+.41*clock);
    float packet=.5+.5*cos(9.*x+5.*z-2.8*clock+1.4*current);
    float sparkle = pow(.5+.5*sin(7.*k+3.*clock+24.*x),9.);
    weight=(.009+.13*pow(crest,3.)+.53*pow(b,14.))*(.19+1.08*z);
    weight*=.33+.63*sq(current)+.91*pow(packet,6.);
    color=mix(vec3(.001,.48,.49),vec3(.036,.94,.19),sq(crest));
    color+=vec3(.65,.43,.035)*pow(packet,11.)*sq(crest);
    radius = (.0012+.0022*sq(a))*zoom*perspective;
    weight *= .57+sparkle*(1.3+sound.y*2.);
    if (gold) {
        // A single soft point, drifting at its own pace above the current.
        float pulse = .5+.5*cos((.94+.87*k)*clock+tau*a+current);
        color = mix(vec3(1.,.25,.014),vec3(1.,.72,.26),.28*k+.72*pulse);
        weight = (.13+1.38*sq(a)*(.55+.36*pulse+.24*sound.y))*(.62+.63*pulse);
        radius *= 2.24;
        float u = clock*(.53+.59*a)+tau*b;
        float breeze = u+.78*sin(.68*u+9.*a)+.48*current;
        vec2 sway = vec2(cos(breeze),1.12*sin(.84*breeze+tau*a))
                  + .29*vec2(sin(1.89*u+warp),cos(2.06*u+4.*b));
        p += zoom*perspective*(vec2(0.,-.033)+(.031+.054*b)*sway);
        dof *= .35;
    }
    blur = dof*(.002+.009*z+.035*pow(a,14.));
    if (landing.z>0.) {
        float dx = p.x-landing.x;
        float localCalm = landing.z*exp(-2.35*dx*dx);
        float depth = z-.53;
        // Draw the surrounding layers into a quiet trough at the same
        // height as the descending light. Warmth travels into its edges.
        float basin = .053*(cos(9.*dx)-1.)+.026*sin(13.*dx+5.*depth);
        float target = landing.y+basin+.34*depth+.009*(a-.5);
        p.y = mix(p.y,target,localCalm*(.65+.35*exp(-18.*depth*depth)));
        float rim = exp(-30.*depth*depth-5.*dx*dx);
        weight *= (1.-.54*landing.z)*(1.+2.5*localCalm*rim);
        if (gold) weight *= 1.-.94*landing.z;
        float glow = landing.w*exp(-sq(dx/.155)-sq((p.y-landing.y-.016)/.036));
        color = mix(color,vec3(.92,.64,.075),glow);
        weight += .39*glow*sq(b);
    }
}
