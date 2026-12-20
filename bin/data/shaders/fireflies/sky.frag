#version 330 core
in vec2 uv;
uniform float time, light;
uniform bool released;
out vec4 frag;

void main() {
    vec2 p = vec2(uv.x, 1.-uv.y);
    vec2 d = p - vec2(.52,.46);
    float edge = dot(d,d);
    float haze = .48 + .24*sin(7.*p.x-4.*p.y+.11*time) + .18*sin(11.*p.y+.06*time);
    vec3 night = vec3(.00065,.0062,.009) + vec3(.0004,.009,.007)*haze*smoothstep(.12,.82,p.y);
    vec3 water = vec3(.0005,.001,.004) + vec3(.002,.004,.017)*exp(-18.*(p.y-.53)*(p.y-.53));
    vec3 apricot = mix(vec3(.69,.235,.145),vec3(1.24,.54,.315),.14+.76*haze);
    vec3 wine = mix(vec3(.036,.008,.021),vec3(.092,.025,.054),haze);
    vec3 c = night;
    if (released) {
        c = mix(wine,night,smoothstep(295.,318.23,time));
        c *= 1.-smoothstep(353.,358.,time);
    } else if (time >= 60.33) {
        c = water;
        if (time >= 145.18 && time < 158.38) {
            // The warm sky survives beneath the advancing layer of dark grains.
            float dusk = time-145.18 - 1.54*p.y + .44*(haze-.5);
            vec3 ember = mix(vec3(.12,.036,.058),vec3(.46,.13,.048),haze);
            c = mix(apricot,ember,smoothstep(1.82,5.18,dusk));
            c = mix(c,vec3(.019,.019,.067),smoothstep(3.45,6.1,dusk));
            c = mix(c,water,smoothstep(5.,7.16,dusk));
        } else if (time < 226.26) {
            vec2 lens = d + vec2(.26*sin(.21*time),.22*cos(.29*time));
            vec3 interior = mix(vec3(.004,.069,.075),apricot,
                smoothstep(.04,.61,dot(lens,lens)+.09*haze));
            c = mix(apricot,interior,step(158.38,time)*(1.-smoothstep(188.55,203.,time)));
            if (time>=158.38 && time<162.66) {
                // Warm the troughs first. Let the last indigo recede as
                // the camera enters the amber orbit.
                float lag = .81*(1.-p.y)+.47*haze;
                float rise = smoothstep(158.38+lag,162.66,time);
                vec3 dawn = mix(water,vec3(.008,.065,.081),smoothstep(0.,.55,rise));
                c = mix(dawn,c,smoothstep(.13,1.,rise));
            }
            float cool = smoothstep(188.55,224.,time);
            c = mix(c,vec3(.041,.084,.17),smoothstep(0.,.57,cool));
            c = mix(c,water,smoothstep(.46,1.,cool));
        }
    }
    frag = vec4(light*c*(1.-.78*edge),1.);
}
