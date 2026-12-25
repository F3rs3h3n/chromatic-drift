// Shared exposure at a point on the screen. Ink and light can trade
// places in shadow without changing the exposure of the entire scene.
uniform vec3 sun; // phrase envelope, integrated flow, background gain
// The kick at 02:45.5125 brings back the moving amber sky.
bool blackSky() { return time>=60.33 && time<165.5125; }
float warmthAt(vec2 p) {
    if (blackSky()) return 0.;
    vec2 d=p-vec2(.52,.47);
    float slow=sun.y*.143;
    vec2 axis=vec2(cos(slow),sin(slow*.73+1.6));
    float shadow=dot(d,axis)+.19*sin(3.7*d.x-2.6*d.y+slow*1.14);
    vec2 center=vec2(.43*sin(.57*slow),.36*cos(1.29*slow));
    vec2 lens=(d-center)*vec2(1.02,.83);
    float opening=exp(-4.2*dot(lens,lens));
    return clamp(1.0*sun.x+.49*shadow+.43*opening-.255,0.,1.);
}
vec3 amberSky(vec2 p) {
    float u=warmthAt(p);
    vec3 c=mix(vec3(.006,.0014,.0028),vec3(.117,.020,.007),smoothstep(.0,.43,u));
    c=mix(c,vec3(.66,.174,.032),smoothstep(.30,.69,u));
    c=mix(c,vec3(1.26,.54,.214),smoothstep(.59,.88,u));
    return sun.z*mix(c,vec3(1.47,1.02,.56),smoothstep(.79,1.,u));
}
