#version 330 core
uniform sampler2D imageNow;
in vec2 uv;
out vec4 frag;

void main() {
    frag=texture(imageNow,uv);
}
