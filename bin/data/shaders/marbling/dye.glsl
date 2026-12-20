// Backtrace a succession of elliptical vortices and shears analytically.
// Each twist is the integrated flow of a tangential velocity with radial
// falloff. No repeated texture resampling, even six minutes into the take.
vec2 vortex(vec2 p, vec2 center, vec2 radii, float angle, float tilt) {
    vec2 q = turn(p-center, tilt) / radii;
    return center + turn(radii * turn(q, angle * exp(-dot(q,q))), -tilt);
}

// Filter a thin deposit by its footprint in material coordinates.
float stroke(float d, float w) {
    float aa = max(.00028, .82 * fwidth(d));
    return smoothstep(-aa,aa,d+w) - smoothstep(-aa,aa,d-w);
}

// Cumulative dye arrivals. The material on either side of a fold can be
// several seconds apart. A forced look uses the same flow clock and seed.
vec3 arrivals(float seconds) {
    if (look != 0) return step(vec3(2.,3.,4.),vec3(look));
    return vec3(smoothstep(68.,137.,seconds), smoothstep(220.,285.,seconds),
                smoothstep(308.,376.,seconds));
}

// Supply small, counter-rotating eddies inside a sheared sheet. Each
// velocity goes to zero at the cell wall. Successive sheets are oblique.
vec2 eddies(vec2 p, float k, float t, float amount) {
    vec2 cells = p*vec2(k*.74,k) + vec2(.12*t,.073*t);
    vec2 id = floor(cells);
    vec2 local = fract(cells)-.5;
    float spin = hash(id+seed);
    local -= .13*(vec2(hash(id+31.),hash(id-7.))-.5);
    float r = dot(local,local);
    float speed = (spin-.5)*11.+1.45*sin(.25*t+spin*35.);
    float angle = amount*speed*exp(-r*18.)*(1.-smoothstep(.10,.18,r));
    return p + (turn(local,angle)-local)/vec2(k*.74,k);
}

vec2 comb(vec2 p, float t, float amount) {
    float k = 3.8;
    for (int i=0; i<4; ++i) {
        vec2 drift = .13*vec2(sin(.093*t+float(i)),cos(.072*t-float(i)));
        p = turn(p, .81);
        p.x += .67*amount*grain(k*p+drift+seed)/k;
        p.y += .67*amount*grain(k*p.yx-drift+19.)/k;
        p = eddies(p,k,.36*t,amount*.84);
        k *= 2.09;
    }
    return turn(p,-3.24);
}

vec3 pigment(vec2 p, float lens) {
    float t = ink.x;
    float score = ink.w;
    vec3 stage = arrivals(score);
    float blue = stage.x-stage.y, red = stage.y-stage.z, opal = stage.z;
    float pool = smoothstep(111.,162.,score);
    if (look != 0) pool = stage.x;
    float a = .123*t + .2*sin(.17*t);
    float pressure = ink.y, phrase = ink.z;
    vec2 center = vec2(-.47 + .13*sin(.067*t),.196-.086*sin(.092*t));
    center += vec2(.13*blue+.39*red+.84*opal,.07*red-.33*blue+.05*opal)*pool;
    float tilt = -.053*blue - .89*red + .34*opal;
    vec2 q = turn(p,tilt*pool);
    q.y += pool*(.064*blue + .12*red + .018*opal);
    q.x += pool*(.14*sin(q.y*6.3+.08*t)+.09*sin(.046*t));
    vec2 inlet = vec2(.53+.15*sin(.061*t),-.11+.19*cos(.05*t));
    float bankDistance = q.y+.16*q.x-.13;
    float push = pool*(.92+.13*sin(a)+.15*phrase);
    float turbulence = blue*(.77+.19*sin(p.x*4.+.064*t)) + red*bell(2.9*bankDistance)
                     + opal*smoothstep(-.11,.21, bankDistance);
    q = comb(q,t,push*(.14+.86*turbulence));
    q = vortex(q,inlet,vec2(.28,.213),push*(-5.4*blue-3.8*red-4.4*opal),.48);
    q = vortex(q,vec2(.06*sin(.062*t),-.08),vec2(.37,.24),push*(2.9*blue-2.*red),-.51);
    q.x += red*.16*sin(17.*q.y+a)*bell(bankDistance*3.);
    q = eddies(q,8.3,.26*t,push*(blue+.71*red+.87*opal));
    q.y += .054*sin(q.x*6.2-.142*t) + .023*sin(3.5*q.x+.109*t);
    q.x += .044*sin(q.y*9.+a);
    q = vortex(q,center,vec2(.32+.036*pressure,.196+.033*sin(a)),
               6.8+1.36*sin(.10*t)+.65*phrase,.29+.18*sin(.074*t));
    q = vortex(q,center+vec2(.10,.015),vec2(.13,.072),-1.7-.86*cos(.16*t),-.45);
    q = vortex(q,vec2(.27+.18*sin(.08*t),.018+.12*cos(.091*t)),vec2(.24,.15),
               -1.14+.57*cos(a),.26);
    q.y += .019*sin(q.x*11.2+.154*t)+.023*sin(q.x*5.8-a);
    q.x += .03*sin(q.y*19.-.19*t);
    float fine = push*(.91*blue+red+.73*opal)*bell((q.y+.18*q.x-.067)*2.6);
    q = eddies(q,17.7,.27*t,fine);
    q = eddies(q,43.,-.14*t,fine*.81);
    q += fine * .012 * vec2(grain(q*20.),grain(q.yx*52.+.07*t));

    float x = q.x - .021*t;
    float d = q.y - .137 + .18*q.x + .044*sin(.08*t)
            + .007*sin(q.x*16.+q.y*9.+a) + .003*grain(16.*q+seed);
    float haze = grain(4.*q+seed)+.35*grain(9.*q)+.11*grain(28.*q);
    float fray = grain(q*vec2(12.,38.)+a)+.44*grain(q*vec2(27.,90.));
    float edge = d + .012*fray + .002*grain(137.*q);
    float heavy = .002 + .043*bell((q.x+.39-.005*t)*4.) + .021*bell(6.*(q.x-.08));
    float lane = d+.062+.019*sin(5.*x)+.004*fray;
    float carbon = .72*stroke(lane,heavy*density);
    carbon += .39*bell(lane/(heavy*density+.005));
    carbon += .86*stroke(d-.053+.018*cos(6.*x)+.003*fray,density*(.001+.012*sq(sin(4.*x))));
    float bank = edge+.153+.024*sin(x*7.);
    carbon += .37*stroke(bank,density*.0026)+.27*bell(bank*118.);
    carbon += .41*stroke(edge-.124-.015*cos(x*6.),density*.0019);
    float vein = d+.004*fray;
    carbon += .91*stroke(vein+.092+.014*sin(x*8.),.0024*density);
    carbon += .74*stroke(vein+.101+.014*sin(x*8.),.00085*density);
    carbon += .8*stroke(vein-.024+.01*cos(x*6.),.0011*density);
    float footprint = fwidth(edge);
    float feather = grain(vec2(x*3.,edge*92.))+.51*grain(vec2(q.x*8.,edge*221.))*(1.-smoothstep(.001,.006,footprint));
    float strands = mix(smoothstep(.04,.48,feather),.22,smoothstep(.002,.012,footprint));
    carbon += strands*(bell((d+.09)*17.)+.6*bell((d-.065)*26.))*density;
    carbon += .17*bell(78.*(edge+.102))+.13*bell(90.*(edge-.048));
    // Continuous concentrations, not a history of rendered RGB. Let the
    // deepest channels admit cobalt first and the thinnest pools clear last.
    float islands = sin(4.3*q.x+2.1*d-.042*t)+1.12*haze;
    float channel = bell((d+.061)*6.);
    float localTime = score + 13.*islands + 14.*channel - 10.;
    float navy = look == 0 ? smoothstep(25.,97.,score+11.*islands-11.) : stage.x;
    float flood = look == 0 ? smoothstep(94.,122.,localTime) : stage.x;
    float wine = look == 0 ? smoothstep(221.,275.,localTime+4.) : stage.y;
    float pearl = look == 0 ? smoothstep(304.,363.,localTime+7.*haze) : stage.z;
    float wash = clamp(carbon,0.,1.);
    float thread = stroke(d, .00134*(1.+.20*sin(8.*x))*(1.+lens));

    // Vary the widths and spacing of the thin layers in the current.
    float filament = d + .055*grain(vec2(q.x*3.,d*9.)) + .007*fray;
    float soft = grain(vec2(x*2.2,filament*31.));
    float filigree = grain(vec2(q.x*4.,filament*112.));
    filigree *= 1.-smoothstep(.002,.011,fwidth(filament));
    float lamina = .66*soft+.43*filigree+.21*feather*(1.-smoothstep(.002,.012,footprint));
    float stream = bell((d+.09+.09*sin(4.*x)) / (.32+.074*sin(a)));
    float blueInk = clamp(density*stream*(.74+lamina+.4*haze)+.16*wash,0.,1.);
    float side = d + .13*lamina+.11*haze + .02;
    float front = smoothstep(-.081,.07,side);
    float heat = bell(7.*side)*(.36+lamina)+.22*front+.23*haze;
    float silk = .5+.5*sin(d*8.+.4*sin(x*4.)+haze*1.7);

    vec3 base = vec3(.916,.883,.834)+.045*haze-.026*bell(d*6.);
    vec3 deep = mix(vec3(.105,.093,.083)+.05*haze,vec3(.003,.044,.107),navy);
    vec3 accent = vec3(.72,.256,.124);
    base = mix(base, vec3(.001,.045,.075),flood);
    base += vec3(.006,.047,.16)*4.*flood*(1.-flood);
    deep = mix(deep, vec3(.004,.093,.90),smoothstep(.17,.88,blueInk)*navy);
    vec3 edgeTint = vec3(.20,.66,1.);
    wash = mix(wash, smoothstep(.025,.72,blueInk),flood);
    float edgeLight = flood*stream*smoothstep(.18,.75,lamina+.19*wash+.15*strands);
    float threadBlue = look == 0 ? smoothstep(115.,139.,score+2.*islands) : stage.x;
    accent = mix(mix(accent,vec3(1.,.389,.125),flood),vec3(.15,.56,.97),threadBlue);

    base = mix(base,vec3(.088,.002,.037)+vec3(.32,.015,.096)*(.34+haze+.62*soft),wine);
    deep = mix(deep,mix(vec3(.65,.012,.032),vec3(1.,.094,.002),smoothstep(-.03,.38,heat)),wine);
    accent = mix(accent,vec3(1.,.52,.19),wine);
    edgeTint = mix(edgeTint,vec3(1.,.68,.21),wine);
    wash = mix(wash,clamp(front+.43*wash+.19*heat,0.,1.),wine);
    edgeLight = mix(edgeLight,bell(6.*side)*smoothstep(.24,.93,heat+.31*strands),wine);

    vec3 milky = mix(vec3(.712,.829,.762),vec3(.923,.802,.844),silk);
    float poolLight = smoothstep(385.,401.,score);
    base = mix(base,milky+.068*haze+poolLight*.064,pearl);
    deep = mix(deep,vec3(.518,.415,.652)+.13*soft+poolLight*.11,pearl);
    accent = mix(accent,mix(vec3(.362,.224,.51),vec3(.746,.343,.243),poolLight),pearl);
    float trace = .44*strands+.45*clamp(carbon,0.,1.)+.43*lamina;
    float lacquer = smoothstep(-.19,.09,bankDistance);
    wash = mix(wash,.15+.16*silk+(.17+.83*lacquer)*channel*trace+.11*lamina,pearl);
    edgeLight *= 1.-pearl;
    vec3 color = mix(base,deep,clamp(wash,0.,1.));
    color = mix(color,edgeTint,clamp(edgeLight,0.,1.));
    return mix(color,accent,thread);
}
