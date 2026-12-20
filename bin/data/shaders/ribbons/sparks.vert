#version 330 core
uniform sampler2D paths;
uniform float aspect, px, scale, time, seed, light, force, split;
uniform int layer;
uniform vec3 eventData;
uniform float trailSeconds;
uniform vec2 origin;
in vec4 position;
out vec3 emission;
out vec2 local;
out float cut;

const float tau = 6.28318530718;
float hash(float p) {
    p = fract(p * 0.1031);
    p *= p + 33.33;
    return fract(p * (p + p));
}
vec2 orbit(float t, float power, float angle, float speed, float bend, vec2 destination) {
    float r = force*(0.32+2.3*power) * (1.-exp(-6.5*t)) * (0.18+speed);
    float back = smoothstep(0.36+0.32*speed, 1.75, t);
    float swirl = angle + bend*(0.19*sin(4.*r) + 0.16*r + 2.9*back);
    vec2 pos = origin + vec2(1.25*cos(swirl), 0.82*sin(swirl))*r;
    return mix(pos,destination,back);
}

void main() {
    float id = float(gl_InstanceID) + seed + eventData.z*17.4;
    float speed = hash(id);
    float j = hash(id+12.46);
    float shade = hash(id+153.6);
    float power = eventData.y;
    float angle = tau * floor(j*21.)/21. + split * (shade-0.5)*0.23 + eventData.z;
    float bend = 0.86*sin(3.*angle + eventData.z) + split*0.47*(speed-0.5);
    float age = max(0., eventData.x - 0.033*hash(id+7.1));
    float life = 1.-smoothstep(0.42+0.55*speed, 1.88, age);
    float depth = 0.16 + 0.84*hash(id+42.);
    int family = int(hash(id+88.)*float(textureSize(paths,0).y/3));
    vec3 goal = texture(paths, vec2(0.14+0.72*shade,(3.*float(family)+0.5)/float(textureSize(paths,0).y))).xyz;
    vec2 dest = goal.xy*3.65/max(1.7,3.65-goal.z);
    bool head = layer == 4;
    float along = head ? 1. : position.x/32.;
    float tail = min(0.52, trailSeconds*(0.13+0.48*shade))*min(1.,power+0.2);
    float t = max(0.,age-tail*(1.-along));
    vec2 p = orbit(t,power,angle,speed,bend,dest)*scale;
    float brightness = (0.28+0.72*light) * power * depth*depth * life *
                       smoothstep(0.,0.25,force);
    vec3 color = mix(vec3(0.008,0.26,1.),vec3(0.10,0.94,1.),speed);
    color = mix(color,vec3(0.89,0.009,0.54),smoothstep(0.31,0.88,shade));
    color = mix(color,vec3(0.70,0.94,1.),0.78*exp(-7.*t));
    if (head) {
        local = vec2(2.*position.x-1.,position.y);
        float size = (0.0021+0.0074*pow(speed,5.))*(0.72+0.62*depth);
        // Foreshortened, tumbling glints during inward flight.
        float turn = id + time * (0.75 + speed);
        float pull = smoothstep(0.70,1.24,t) * smoothstep(0.64,1.0,j);
        mat2 spin = mat2(cos(turn),sin(turn),-sin(turn),cos(turn));
        vec2 facet = vec2(1.+pull*2.1,1.-pull*0.49);
        p += spin * (local*facet) * max(1.55*px,size);
        emission = color*brightness*(1.+3.9*pow(shade,4.) + 3.0*pull);
    } else {
        vec2 d = orbit(t+0.002,power,angle,speed,bend,dest)*scale-p;
        float size = (0.00054+0.0012*shade)*depth;
        float aa = max(px,1.65*size);
        local = vec2(position.y,0.);
        p += vec2(-d.y,d.x) * inversesqrt(max(dot(d,d),1.e-12)) * aa * position.y;
        emission = color*brightness*along*along*(size/aa)*(0.24+0.88*speed);
    }
    cut = 1.-smoothstep(0.,0.024,t);
    gl_Position = vec4(p.x/aspect, p.y, 0., 1.);
}
