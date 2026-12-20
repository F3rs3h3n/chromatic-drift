#version 330 core
in vec2 uv;
uniform float time, light;
uniform bool released;
uniform vec2 shake;
out vec4 frag;
#pragma include "amber.glsl"

void main() {
    if (blackSky()) {
        frag=vec4(0.,0.,0.,1.);
        return;
    }
    vec2 p = vec2(uv.x, 1.-uv.y)-shake*vec2(.5625,1.);
    vec2 d = p - vec2(.52,.46);
    float edge = dot(d,d);
    float haze = .48 + .24*sin(7.*p.x-4.*p.y+.11*time) + .18*sin(11.*p.y+.06*time);
    vec3 night = vec3(.00065,.0062,.009) + vec3(.0004,.009,.007)*haze*smoothstep(.12,.82,p.y);
    vec3 water = vec3(.0005,.001,.004) + vec3(.002,.004,.017)*exp(-18.*(p.y-.53)*(p.y-.53));
    vec3 wine = mix(vec3(.036,.008,.021),vec3(.092,.025,.054),haze);
    vec3 c = night;
    if (released) {
        c = mix(wine,night,smoothstep(295.,318.23,time));
        c *= 1.-smoothstep(353.,358.,time);
    } else if (time >= 60.33) {
        c = water;
        if (time < 226.26) {
            vec3 apricot=amberSky(p);
            vec2 lens = d + vec2(.26*sin(.21*time),.22*cos(.29*time));
            vec3 interior = mix(apricot*.32+vec3(.004,.018,.016),apricot,
                smoothstep(.03,.43,dot(lens,lens)+.09*haze));
            c = mix(apricot,interior,1.-smoothstep(188.55,203.,time));
            float cool = smoothstep(188.55,224.,time);
            c = mix(c,vec3(.041,.084,.17),smoothstep(0.,.57,cool));
            c = mix(c,water,smoothstep(.46,1.,cool));
        }
    }
    frag = vec4(light*c*(1.-.78*edge),1.);
}
