#version 330 core
uniform sampler2D radiance, trail, glow0, glow1, glow2, glow3, glow4;
uniform float bloom, exposure;
in vec2 uv;
out vec4 frag;

void main() {
    vec3 core = texture(radiance, uv).rgb;
    vec3 ghost = max(texture(trail, uv).rgb - core, 0.0);
    vec3 halo = 0.32 * texture(glow0, uv).rgb + 0.38 * texture(glow1, uv).rgb
              + 0.45 * texture(glow2, uv).rgb + 0.53 * texture(glow3, uv).rgb
              + 0.62 * texture(glow4, uv).rgb;
    vec3 c = exposure * (core + ghost * vec3(0.044, 0.033, 0.085) + bloom * halo);
    // Shoulder above diffuse white, with a soft toe to keep the void black.
    vec3 film = c * (2.51*c + 0.03) / (c * (2.43*c + 0.59) + 0.14);
    frag = vec4(pow(clamp(film, 0.0, 1.0), vec3(0.454545)), 1.0);
}
