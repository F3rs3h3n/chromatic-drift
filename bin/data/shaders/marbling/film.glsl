struct Film {
    vec2 bend;
    float thickness;
    float transmission;
    vec3 light;
};

Film membrane(vec2 p) {
    Film plate = Film(vec2(0.),0.,1.,vec3(0.));
    if (inkOnly) return plate;
    float t = max(0.,min(time,402.)-3.);
    vec3 stage = arrivals(time);
    float blue = (stage.x-stage.y)*smoothstep(114.,163.,time);
    float red = stage.y-stage.z, opal = stage.z;
    if (look == 2) blue = 1.;
    float echo = echoStart < 0. ? 20. : time-echoStart;
    float coda = smoothstep(390.35,391.,time)*(1.-smoothstep(0.,.85,
                   time-(echoStart < 0. ? 395. : echoStart)));
    float still = (1.-.83*coda)*(1.-smoothstep(401.35,403.5,time));
    float shine = (1.-.67*coda)*(1.-smoothstep(401.35,402.2,time));
    float memory = intensity*exp(-4.5*echo)*bell(3.6*(p.x-.23));

    // The long waves displace both the dye below and the film above it.
    // Two different directions let opposite sides of the frame move out of phase.
    vec2 water = vec2(0.);
    if (splitResponse) {
        vec2 axis = turn(vec2(.58,.815), .46*sin(.071*t));
        vec2 crossAxis = vec2(-axis.y,axis.x);
        for (int i=0; i<16; ++i) {
            float dt = time-hits[i].x;
            if (hits[i].y<=0. || dt<0. || dt>.68) continue;
            float force = hits[i].y * (.28+.72*smoothstep(0.,.042,dt))
                        * exp(-6.2*dt)*(1.-smoothstep(.48,.68,dt));
            float phase = hits[i].w*3.7;
            water += force*(axis*sin(6.4*dot(p,axis)-15.*dt+phase)
                     + .62*crossAxis*cos(8.1*dot(p,crossAxis)+18.*dt-phase));
        }
        water *= .018*still*intensity*refraction;
        p += water;
    }

    // Coordinates across and along the existing oblique swell.
    float angle = .74 + .21*sin(t*.054) + .28*blue - 1.46*red + .44*opal;
    vec2 across = vec2(cos(angle),sin(angle));
    vec2 along = vec2(-across.y,across.x);
    float s = dot(p,along);
    float phase = 6.2*s + .22*t;
    float d = dot(p,across) - .062 - .13*sin(.083*t) + .036*sin(phase)
            + .012*sin(.31*t-12.*s);
    vec2 normal = across + along*(.2232*cos(phase)-.144*cos(.31*t-12.*s));

    // Each hit excites the same ridge. Short counter-motion and a traveling
    // packet survive into the next attack, including at low render rates.
    float kick = 0., echoWave = 0., glint = 0., ripple = 0.;
    for (int i=0; i<16; ++i) {
        vec4 hit = hits[i];
        float dt = time-hit.x;
        if (dt<0. || dt>.68) continue;
        float path = s-hit.w;
        float tick = hit.z*exp(-12.*dt);
        if (splitResponse) {
            // Capillary motion stays on a short stretch of the existing crest.
            float travel = path+.18-2.3*dt;
            float packet = tick*bell(5.2*travel);
            ripple += 2.5*packet*sin(51.*travel+64.*dt);
            glint += packet*(.63+2.1*bell(13.*travel));
        } else {
            float beat = hit.y*exp(-7.*dt);
            kick += beat*cos(32.*dt)*(.4+.6*bell(2.8*path));
            echoWave += beat*bell(3.1*(path-1.4*dt))*sin(13.*path-25.*dt);
            glint += tick*(.065+1.7*bell(9.*(path+.28-3.*dt)));
            ripple += tick*bell(4.*path)*sin(37.*path+43.*dt);
        }
    }
    kick *= still*intensity;
    ripple *= still*intensity;
    glint *= intensity;
    d += .013*kick + .003*ripple + .008*echoWave*still*intensity;
    // Local flex, reverse flex and recovery of the same reflecting surface.
    // Differentiate the displacement along the crest so the ink bends with it.
    float dt = time-pulse.x;
    float flex = 0.;
    if (pulse.y > 0. && dt >= 0. && dt < .18) {
        float u = s-.29*sin(.73*pulse.x+.63*seed)-.60*dt;
        float tip = bell(25.*u), back = bell(22.*(u+.057));
        float tap = smoothstep(0.,.021,dt)*bell((dt-.034)*28.)
                  - .50*bell((dt-.099)*31.) + .11*bell((dt-.148)*49.);
        float push = pulse.y*intensity*still*tap;
        flex = push*(tip-.49*back);
        d -= .057*flex;
        normal += along*.057*push*(1250.*u*tip-.49*968.*(u+.057)*back);
        glint += abs(push)*(1.4*tip+.36*back);
    }
    float width = .056+.013*sin(4.6*s-.143*t) + .024*blue + .06*opal;
    float z = d/width;
    float crest = (.65-.24*opal)*still + .87*kick + .19*ripple + .88*memory;
    crest += .33*abs(flex);
    // Slope of Gaussian thickness H = amplitude*w*w*exp(-d*d/(2*w*w)).
    // The central derivative of the refracted coordinate can change sign.
    float slope = -crest*d*exp(-.5*z*z);
    plate.bend = water + refraction*(normal*slope);
    // A slightly diffuse image through thick liquid at a caustic.
    plate.thickness = refraction*abs(crest)*bell(z*.81);

    float spot = .46+.40*sin(9.*s+.34*t)+.14*cos(25.*s-.25*t);
    float facing = .58+.37*sin(13.*s-.34*t)+.21*cos(37.*s+.09*t);
    float ridge = z+.58-.14*sin(phase)+.038*ripple;
    float lamp = shine*(.047+.86*spot)*(.53+.69*facing)+glint+.23*abs(kick);
    float line = stroke(ridge,.009+.019*facing)+.32*stroke(ridge+.079+.08*spot,.013)
               + .23*bell(8.*ridge);
    float shineBack = .12*bell(11.*(z-1.42))*(.5+.5*sin(7.*s-.19*t));
    vec2 fold = vec2(10.*d,13.*s-.19*t);
    float caustic = grain(fold+grain(2.*fold)) + .18*grain(3.*fold);
    shineBack *= .7+.54*sin(21.*s+z-.31*t);
    shineBack += .057*bell((z-2.)*.64)*bell(12.*caustic);
    // A shallower counter-current crosses the main lens in the blue passage.
    float side = p.y-.36*p.x+.14+.16*cos(p.x*3.5+.095*t)+.07*sin(.123*t);
    vec2 other = vec2(-.36-.56*sin(p.x*3.5+.095*t),1.);
    plate.bend -= blue*refraction*(.57*still+.29*kick)*side*exp(-.5*sq(side/.095))*other;
    float crossing = blue*(stroke(side-.039,.0012)+.14*bell(71.*(side-.039)));
    float glancing = .3+.7*sq(sin(7.1*p.x-.21*t));
    float light = line*lamp + shine*shineBack;
    light += crossing*(glancing*shine+.28*glint);
    light += (blue+red)*(.14*bell(5.*ridge)+.055*bell(2.*ridge))*lamp;
    light += shine*sq(facing)*(.08+.11*red)*bell(7.*(ridge+.17*cos(7.*s+.21*t)));
    float shade = (.086*bell((z+.24)*1.5)+.08*bell(7.*(ridge+.16)))*abs(crest);
    plate.transmission = 1.-shade;
    vec3 tint = mix(vec3(1.,.934,.837),vec3(.55,.89,1.2),blue);
    tint = mix(tint,vec3(1.31,.90,.54),red);
    float iridescence = 11.*z + 3.*sin(8.*s+.19*t) + 1.7*caustic;
    vec3 pearl = .027+.037*cos(iridescence+vec3(0.,2.094,4.189));
    plate.light = tint*min(.94,reflection*light)
                + reflection*opal*shine*pearl*(bell(ridge*1.4)+.32*bell(z*.6))*(.53+.56*facing);
    return plate;
}
