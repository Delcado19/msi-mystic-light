#version 440
// One effect layer in canvas pixels. Same formulas as preparedGradient() and warpRaster() in EffectRenderer.cpp;
// test_gpu_preview compares both. The target is 640x400, so a fragment is one canvas pixel.
layout(location=0) out vec4 result;
layout(std140,binding=0) uniform Layer {
    vec4 axes;    // cosine, sine, origin
    vec4 shape;   // extent, phase, repetitions
    vec4 motion;  // warp, warpY, warp time, opacity
    vec4 info;    // kind (0 Pinwheel, 1 Lava Lamp), stop count, site count
    vec4 stops[17]; // premultiplied
    vec4 positions[17];
    vec4 sites[48];
} u;
const float tau=6.28318530718;
vec4 palette(float t)
{
    int count=int(u.info.y);
    if(t<u.positions[0].x) return u.stops[0];
    for(int i=1;i<count;++i) if(t<u.positions[i].x)
        return mix(u.stops[i-1],u.stops[i],(t-u.positions[i-1].x)/(u.positions[i].x-u.positions[i-1].x));
    return u.stops[count-1];
}
vec4 source(vec2 pixel)
{
    vec2 d=pixel+0.5-u.axes.zw;
    vec2 p=vec2(d.x*u.axes.x+d.y*u.axes.y,-d.x*u.axes.y+d.y*u.axes.x)/u.shape.xy;
    if(u.info.x<0.5) return palette(fract(atan(p.y,p.x)/tau*u.shape.w-u.shape.z));
    float field=0.0;
    for(int i=0;i<int(u.info.z);++i) { vec2 s=p-u.sites[i].xy; field+=0.012/(dot(s,s)+0.008); }
    return palette(clamp((field-0.35)*0.7,0.0,1.0));
}
void main()
{
    vec2 pixel=floor(gl_FragCoord.xy);
    vec4 color;
    if(u.motion.x>0.0 || u.motion.y>0.0) {
        vec2 s=clamp(pixel-vec2(u.motion.x*sin(tau*(pixel.y/100.0+u.motion.z)),u.motion.y*sin(tau*(pixel.x/100.0+u.motion.z))),
            vec2(0.0),vec2(639.0,399.0));
        vec2 a=floor(s),b=min(a+1.0,vec2(639.0,399.0)),f=s-a;
        color=mix(mix(source(a),source(vec2(b.x,a.y)),f.x),mix(source(vec2(a.x,b.y)),source(b),f.x),f.y);
    } else color=source(pixel);
    result=color*u.motion.w;
}
