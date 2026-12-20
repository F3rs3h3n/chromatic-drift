#version 330 core
in vec2 local;
in vec4 tint;
flat in int kind;
uniform float light, time;
out vec4 frag;

void main() {
    float r2=dot(local,local);
    float footprint=.76*exp(-3.8*r2)+.24*(1.-smoothstep(.08,.99,r2));
    if (kind==1) footprint=exp(-5.8*r2);
    if (kind==3 || kind==5) footprint=(1.-smoothstep(.31,1.,r2))*(.74+.39*r2);
    float density=tint.a*footprint;
    // As the sky dims, the very same crests go from absorbing to emitting.
    float ink = kind==2 ? 1. : 0.;
    if (kind==4 || kind==5) ink = 1.-smoothstep(147.4,150.6,time);
    float coverage = 1.-exp(-density);
    frag=vec4(light*tint.rgb*mix(density,coverage,ink),coverage*ink);
}
