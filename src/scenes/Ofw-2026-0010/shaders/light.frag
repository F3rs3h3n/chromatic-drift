#version 330 core
uniform int layer;
in vec3 emission;
in vec2 local;
in float cut;
out vec4 frag;

void main() {
    float coverage = 1.;
    if (layer == 1 || layer == 3) {
        coverage = 1.-smoothstep(0.06, 1., abs(local.x));
    } else if (layer == 2 || layer == 4) {
        float r2 = dot(local, local);
        coverage = 0.75*exp(-4.5*r2) + 0.25*(1.-smoothstep(0.,1.,r2));
    }
    frag = vec4(emission * coverage * (1.-cut), 1.);
}
