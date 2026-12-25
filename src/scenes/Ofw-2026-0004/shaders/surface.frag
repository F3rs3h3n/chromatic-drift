#version 330 core
in vec2 uv;
out vec4 frag;

uniform vec4 ink;
uniform float echoStart;
uniform vec2 pulse;
uniform vec4 hits[16];
uniform float time, seed, intensity, density, refraction, reflection, pixel;
uniform int look;
uniform bool inkOnly, splitResponse;

// Coordinates in picture heights, y down. Both fields extend past the frame.
float sq(float x) { return x*x; }
float bell(float x) { return exp(-x*x); }
vec2 turn(vec2 p, float angle) {
    float s = sin(angle), c = cos(angle);
    return vec2(c*p.x - s*p.y, s*p.x + c*p.y);
}
float hash(vec2 p) {
    vec3 q = fract(p.xyx * vec3(.1031,.1030,.0973));
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
float grain(vec2 p) {
    vec2 cell = floor(p), f = fract(p);
    f = f*f*(3.-2.*f);
    return mix(mix(hash(cell),hash(cell+vec2(1,0)),f.x),
               mix(hash(cell+vec2(0,1)),hash(cell+1.),f.x), f.y)-.5;
}

#pragma include "dye.glsl"
#pragma include "film.glsl"

// Invert the shared LightPass shoulder for the display-referred pigment swatches.
vec3 radiance(vec3 rgb) {
    vec3 y = pow(clamp(rgb,0.,1.),vec3(2.2));
    vec3 a = 2.51 - 2.43*y, b = .59*y - .03;
    return (b + sqrt(b*b + .56*a*y)) / (2.*a);
}

void main() {
    vec2 p = (vec2(uv.x,1.-uv.y)-.5)*vec2(16./9.,1.);
    Film plate = membrane(p);
    // A rotated grid integrates the thinnest folds. Keep offsets uniform
    // because the profile filters inside pigment() take screen derivatives.
    vec2 q = p + plate.bend;
    vec2 u = vec2(.375,.125)*pixel, v = vec2(.125,-.375)*pixel;
    vec3 rgb = .25*(pigment(q+u,plate.thickness)+pigment(q-u,plate.thickness)
                  + pigment(q+v,plate.thickness)+pigment(q-v,plate.thickness));
    rgb = rgb * plate.transmission + plate.light;
    rgb += .006 * (hash(gl_FragCoord.xy)-.5);
    frag = vec4(radiance(rgb),1.);
}
