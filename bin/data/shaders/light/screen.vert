#version 330 core
uniform bool flipForReadback;
in vec4 position;
out vec2 uv;

void main() {
    uv = 0.5 * position.xy + 0.5;
    if (flipForReadback) uv.y = 1.0 - uv.y;
    gl_Position = vec4(position.xy, 0.0, 1.0);
}
