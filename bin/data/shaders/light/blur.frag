#version 330 core
uniform sampler2D image;
uniform vec2 offset;
uniform bool extract;
in vec2 uv;
out vec4 frag;

void main() {
    vec3 c = texture(image, uv).rgb * 0.227027;
    c += (texture(image, uv + offset * 1.384615).rgb
        + texture(image, uv - offset * 1.384615).rgb) * 0.316216;
    c += (texture(image, uv + offset * 3.230769).rgb
        + texture(image, uv - offset * 3.230769).rgb) * 0.070270;
    if (extract) {
        float peak = max(c.r, max(c.g, c.b));
        c *= smoothstep(0.015, 0.30, peak) / (1.0 + 0.08 * peak);
    }
    frag = vec4(c, 1.0);
}
