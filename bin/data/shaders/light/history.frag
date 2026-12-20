#version 330 core
uniform sampler2D radiance, previous;
uniform float retain;
in vec2 uv;
out vec4 frag;

void main() {
    vec3 light = texture(radiance, uv).rgb;
    vec3 old = texture(previous, uv).rgb;
    // Bounded peak hold avoids runaway accumulation at high frame rates.
    frag = vec4(max(min(light, vec3(3.0)), old * retain), 1.0);
}
