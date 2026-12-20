#version 330 core
in vec4 position, color;
in vec2 texcoord;
out vec2 local;
out vec4 tint;
flat out int kind;

void main() {
    gl_Position = vec4(position.x*1.125-1.,1.-2.*position.y,0.,1.);
    local = texcoord;
    tint = color;
    kind = int(position.z);
}
