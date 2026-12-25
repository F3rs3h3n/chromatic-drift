uniform vec4 motion, landing;
uniform ivec3 terrainGrid; // columns, rows, gold destinations
const float tau = 6.2831853;
const vec3 honey = vec3(1.,.41,.022);
vec2 polar(float a) { return vec2(cos(a),sin(a)); }

// Both passes evaluate the same world-space column and moving crest.
void terrainPoint(int id, out vec2 p, out float radius, out vec3 color,
                  out float weight, out float blur) {
    float pan = motion.x, zoom = motion.y, aerial = motion.z;
    bool returning = time>=293.7;
    float clock = currents.x*(returning ? .51 : 1.);
    // Widen the sampled world for the distant camera. A particle's seed
    // belongs to its world column even as new columns enter the frame.
    int columns=terrainGrid.x, rows=terrainGrid.y, lights=terrainGrid.z;
    int light = id-columns*rows;
    bool gold = light>=0;
    float width = returning ? 5.2 : 4.;
    float density = float(gold ? lights : columns)/width;
    int column = id%columns + int(floor(pan*density))-columns/2;
    int row = id/columns;
    if (gold) {
        float anchor = time>=308. && time<318.23 && pan>0. ? 7.84 : pan;
        column = 2*(light+int(floor(anchor*density))-lights/2);
        row = int(float(rows)*hash(uint(column)+11u));
    }
    uint key = uint(column + 1709*row);
    float a = hash(key), b = hash(key+19u), k = hash(key+300u);
    float x = (float(column)+.88*a)/(gold ? 2.*density : density);
    float z = (float(row)+.86*b)/float(rows);
    // Advect every grain through crossing currents. Each depth stratum
    // advances at a different rate and folds locally at a moving shear line.
    float t=clock*.47;
    float current=sin(x*3.8+5.2*z-1.15*t);
    float warp=sin(x*6.1-7.3*z+.84*t+.89*current);
    float tide=cos(8.4*z+2.7*x-.57*t);
    x+=.114*current+.086*tide+.054*warp;
    z+=.133*warp+.095*tide+.02*sin(16.*x+15.*z+2.*t);
    float reprise = smoothstep(300.,318.23,time);
    float nearGroup = smoothstep(26.,47.,time);
    float lane = floor(3.*k)-1.;
    float u = .5+.56*(x-pan);
    vec4 cut=folds(u,lane,z-.5);
    float focus = exp(-sq((z-.52)/(.15+.23*nearGroup)));
    float beat = (1.-landing.z)*reprise;
    // In the wide shot a beat sends light along a crest. The hanging
    // sparks take only a small part of the water's displacement.
    float response = returning ? (gold ? .085 : .31) : 1.;
    cut.xyz *= response;
    float drag = beat*rhythm.x*response;
    x += (.026+.14*nearGroup)*cut.z*(a-.5)*focus;
    x += beat*(.224*cut.y+.082*cut.x*lane);
    z += focus*(.11+.16*nearGroup)*cut.z*(k-.41)+beat*.096*cut.y;
    z += response*.07*lane*rhythm.y*nearGroup*(1.-landing.z);
    float perspective=1.+.82*(z-.55)*(1.-aerial);
    float y = .63 + .22*(z-.55) + 2.27*sq(max(z-.55,0.)) + .103*sin(3.6*x+7.*z) + .064*sin(6.4*x-10.*z)
        + .032*cos(2.8*x+22.*z);
    y += .088*warp+.112*current+.058*sin(8.*x-6.*z+.81*t+warp);
    y += (.013+.016*response*rhythm.x)*sin(12.*x+17.*z+1.49*clock);
    y += (.01+.084*pow(b,6.))*(a-.5);
    y -= (.137+.10*nearGroup)*cut.z*focus;
    y += beat*(.26*cut.y-.07*cut.x*lane)+drag*(.14-.21*(y-.5));
    y += response*.05*rhythm.z*lane*pow(b,4.)*focus;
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
    weight *= .57+sparkle*(1.3+rhythm.z*2.);
    weight *= 1.+focus*(9.*cut.w+1.56*cut.z)+beat*2.2*cut.x;
    color += vec3(.74,.52,.13)*focus*cut.w;
    radius *= 1.+.48*drag;
    if (returning) {
        dof *= .23;
        radius *= .79;
        weight *= 1.21;
    }
    if (gold) {
        // A single soft point, drifting at its own pace above the current.
        float pulse = .5+.5*cos((.94+.87*k)*clock+tau*a+current);
        color = mix(vec3(1.,.25,.014),vec3(1.,.72,.26),.28*k+.72*pulse);
        weight = (.13+1.38*sq(a)*(.55+.36*pulse+.24*rhythm.z))*(.62+.63*pulse);
        if (returning) {
            weight *= 1.53;
            p.y-=.58*pow(k,3.);
        }
        radius *= returning ? 1.74 : 2.24;
        float u = clock*(.53+.59*a)+tau*b;
        float breeze = u+.78*sin(.68*u+9.*a)+.48*current;
        vec2 sway = vec2(cos(breeze),1.12*sin(.84*breeze+tau*a))
                  + .29*vec2(sin(1.89*u+warp),cos(2.06*u+4.*b));
        p += zoom*perspective*(vec2(0.,-.033)+(returning ? .014+.025*b : .031+.054*b)*sway);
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
