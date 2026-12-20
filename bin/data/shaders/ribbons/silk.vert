#version 330 core
// Three rows per guide: spine, transported width axis, depth axis.
uniform sampler2D paths;
uniform float aspect, px, scale, time, seed, light, force, split, turbulence;
uniform int density, layer;
uniform vec4 phases, sound, pulse;
in vec4 position;
out vec3 emission;
out vec2 local;
out float cut;

const float tau = 6.28318530718;
float hash(float p) {
    p = fract(p * 0.1031);
    p *= p + 33.33;
    return fract(p * (p + p));
}
float square(float x) { return x*x; }
vec2 normal2(vec2 p) {
    return vec2(-p.y,p.x) * inversesqrt(max(1.e-12,dot(p,p)));
}

// Cohesive sheets split into smaller locks, with a few loose flyaways.
vec3 pointAt(int i, int f, float v, float stray, float id, float hair) {
    vec4 c = texelFetch(paths, ivec2(i, 3*f), 0);
    vec4 n = texelFetch(paths, ivec2(i, 3*f+1), 0);
    vec4 b = texelFetch(paths, ivec2(i, 3*f+2), 0);
    float u = c.w;
    float phase = 2.39996*float(f) + seed;
    float w = 5.8*u + time*1.31 + phase;
    float lock = floor(v * 3.5) + phase;
    float splitAmt = split * (phases.y * (0.28 + 0.68 * abs(u))
                   + (0.23*sound.z + 0.14*pulse.z) * phases.z);
    float loose = hair * (stray + splitAmt) * sin(7.*u + id + time);
    float flutter = (0.004 + 0.023*sound.w) * turbulence *
                    sin(71.*u + 15.*time + id) * hair;
    float arc = v + 0.085*sin(6.*v + w) + 0.18*loose + flutter;
    float depth = 0.36*(1.-v*v)*sin(2.1*w + v) + 0.24*v*v +
                  0.19*loose + 0.08*stray*sin(11.*u - id);
    vec3 p = c.xyz + n.xyz*arc + b.xyz*depth;
    p += splitAmt * hair * (n.xyz*sin(4.1*lock + w) + b.xyz*cos(3.7*lock + w));
    // Splice along the tangent of the spreading wave. Adjacent ends separate.
    float fissure = tanh(20.*(u - 0.19*sin(lock*1.8)));
    p.xy += (0.053 * force * splitAmt * hair * fissure) *
            vec2(cos(lock),sin(lock));
    float magnification = 3.65 / max(1.7, 3.65 - p.z);
    return vec3(p.xy * scale * magnification, p.z);
}

void main() {
    bool sheet = layer == 0;
    bool bead = layer == 2;
    int f = sheet ? gl_InstanceID : gl_InstanceID / density;
    float index = float(gl_InstanceID) + 13.7*seed;
    float h = hash(index);
    float j = hash(index + 158.7);
    float a = hash(index + 307.4);
    float id = hash(index + 821.9)*tau;
    float v = sheet ? position.y : h*2.-1.;
    float stray = sheet ? 0.0 : 0.10 + 2.3*pow(j, 10.);
    int last = textureSize(paths, 0).x - 1;
    float travel = fract(hash(index+97.6) + time*(0.028+0.052*j));
    int i = bead ? int(travel*float(last)) : int(position.x);
    float u = 2.*float(i)/float(last)-1.;
    float family = float(f);
    float hair = sheet ? 0. : 1.;
    vec3 p = pointAt(i, f, v, stray, id, hair);
    if (bead && i < last) {
        vec3 next = pointAt(i+1,f,v,stray,id,hair);
        p = mix(p,next,fract(travel*float(last)));
    }
    vec2 screen = p.xy;
    float depth = smoothstep(-0.84, 0.94, p.z);
    float twist = texelFetch(paths, ivec2(i, 3*f+2),0).w;
    float edge = abs(v);
    float breath = 0.5 + 0.5 * cos(5.*u - 1.34*time + family + 0.8*v);
    float peak = exp(-square((abs(u)-pulse.y) * 9.));
    float nucleus = exp(-square(u*5.5));
    float energy = 1. + pulse.x*(1.4*peak + 3.0*nucleus);
    float taper = 1. - smoothstep(0.75, 1., abs(u));
    float lit = light * energy * (0.14+1.18*depth) * (0.46 + 0.54*breath);
    float tint = 0.46 + 0.32*cos(1.85*u+family*2.19+seed+0.21*time)
               + 0.17*sin(2.5*v + twist*0.58 + 0.32*sin(0.27*time)) + 0.042*(j-0.5);
    float motif = 0.52 + 0.48*cos(5.18*family+time*0.35+0.7*u);
    // Keep the darkest, back-facing locks in the blue shadows.
    lit *= (0.33 + 0.90*motif) * (1.0-0.36*phases.x);
    lit *= 1.0 - 0.26 * phases.z * (1.0-depth);
    lit *= 1.-0.45*nucleus*(phases.y+phases.w)*(1.-min(1.,pulse.x));
    // Spectral pigments in linear RGB. Let highlights bleach only locally.
    vec3 color = mix(vec3(0.004,0.023,0.85), vec3(0.002,0.54,1.0),
                     smoothstep(0.14,0.39,tint));
    color = mix(color, vec3(0.30,0.009,1.),smoothstep(0.39,0.56,tint));
    color = mix(color, vec3(0.94,0.004,0.43),smoothstep(0.68,0.90,tint));
    color = mix(color, vec3(0.012,0.09,0.52),0.52*square(1.-depth));
    color = mix(color, vec3(0.01,0.76,1.), phases.w * 0.21);
    color = mix(color, vec3(0.64,0.84,1.), 0.054*phases.x + 0.080*pulse.x*nucleus);
    cut = 0.;
    local = vec2(position.y,0.);
    if (sheet) {
        float glint = pow(abs(cos(twist + 1.42*v)), 9.);
        float rim = smoothstep(0.76,1.,edge);
        float edgeSheen = exp(-square(38.*(edge-0.942)));
        float contour = 0.5 + 0.5*sin(2.3*v + 1.2*twist + family);
        float shade = 0.015 + 0.18*glint + 0.17*rim*rim + 0.84*edgeSheen;
        shade *= 0.35 + 0.95*contour;
        color *= mix(vec3(0.48,0.3,0.68),vec3(1.0),glint);
        color += vec3(0.15,0.10,0.22)*edgeSheen;
        emission = color * shade * lit * taper * (1.-0.40*phases.y);
    } else if (!bead) {
        int k = i == last ? i - 1 : i + 1;
        vec2 dq = pointAt(k,f,v,stray,id,1.).xy - screen;
        float jewel = pow(a, 15.);
        float radius = (0.00054 + 0.0022*jewel + 0.00029*j) * (0.68+0.56*depth);
        float aa = max(0.85*px, 1.65*radius);
        screen += normal2(dq) * (i == last ? -aa : aa) * position.y;
        float modulate = 0.57 + 0.43*sin(13.*u + 2.*v + id - 2.2*time);
        float bright = 0.037 + 1.14*jewel + 0.079*modulate;
        bright *= (0.48 + 0.52*modulate) * (0.42 + 0.58*smoothstep(0.,0.72,pulse.w+j));
        float stream = exp(-square(15.*(travel - 0.5 - 0.5*u)));
        bright += (0.38 + 1.5*sound.w) * stream * pow(j, 3.);
        float gap = 0.5 + 0.5*sin(16.*u + 2.8*sin(7.*u+id) + floor(v*3.5) + family);
        cut = clamp(split*(0.89*phases.y + 0.16*sound.z + 0.18*pulse.z),0.,1.)
            * (1.-smoothstep(0.03,0.24,gap));
        color = mix(color, vec3(0.72,0.90,1.),0.07*jewel + 0.05*peak);
        emission = color * bright * lit * taper * (radius / aa) * 1.75;
    } else {
        // Punctual lights travel along fibers, fading before they wrap.
        local = vec2(2.*position.x-1.,position.y);
        float size = 0.0024 + 0.0068*pow(a,8.);
        float focus = smoothstep(0.08,0.58,depth);
        screen += local * max(px*1.3, size*(2.8 - 1.5*focus));
        float glint = (0.36 + 5.1*pow(j,4.)) * (0.075+sound.w+0.32*phases.y);
        emission = mix(color, vec3(0.40,0.87,1.),0.28) * lit * glint *
            (0.18+0.82*focus) * taper * smoothstep(0.24,0.88,a);
    }
    gl_Position = vec4(screen.x/aspect, screen.y, 0., 1.);
}
