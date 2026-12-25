#version 330 core
uniform vec2 shake;
in vec4 position, color;
in vec2 texcoord;
out vec2 local;
out vec4 tint;
flat out int kind;

void main() {
    vec2 p=position.xy+shake;
    gl_Position = vec4(p.x*1.125-1.,1.-2.*p.y,0.,1.);
    local = texcoord;
    tint = color;
    kind = int(position.z);
}
