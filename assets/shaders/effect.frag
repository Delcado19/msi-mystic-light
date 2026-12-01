#version 440
// One effect layer at the resolution of the screen. Same formulas as preparedGradient() and the warp in EffectRenderer.cpp;
// test_gpu_preview compares both at 640x400. Only very similar, not identical: the preview may be sharper than the raster
// the LED colors come from (owner decision 2026-12-01).
layout(location=0) out vec4 result;
layout(std140,binding=0) uniform Layer {
    vec4 view;    // canvas origin in target pixels, target pixels per canvas unit
    vec4 flip;    // target height when the framebuffer's y axis points up, else 0; checkerboard tile in canvas units
    vec4 axes;    // cosine, sine, origin
    vec4 shape;   // extent, phase, repetitions
    vec4 motion;  // warp, warpY, warp time, opacity
    vec4 info;    // kind (0 Pinwheel, 1 Lava Lamp, 2 checkerboard behind the layers, 3 picture), stop count, site count
    vec4 stops[17]; // premultiplied; the checkerboard uses the first two
    vec4 positions[17];
    vec4 sites[48];
} u;
layout(binding=1) uniform sampler2D picture; // canvas picture from the processor, for effects without a formula here
const float tau=6.28318530718;
vec4 palette(float t)
{
    int count=int(u.info.y);
    if(t<u.positions[0].x) return u.stops[0];
    for(int i=1;i<count;++i) if(t<u.positions[i].x)
        return mix(u.stops[i-1],u.stops[i],(t-u.positions[i-1].x)/(u.positions[i].x-u.positions[i-1].x));
    return u.stops[count-1];
}
void main()
{
    vec2 fragment=gl_FragCoord.xy;
    if(u.flip.x>0.0) fragment.y=u.flip.x-fragment.y;
    vec2 point=(fragment-u.view.xy)/u.view.zw;
    if(point.x<0.0 || point.y<0.0 || point.x>=640.0 || point.y>=400.0) discard;
    if(u.info.x>2.5) { result=texture(picture,point/vec2(640.0,400.0)); return; }
    if(u.info.x>1.5) { vec2 tile=floor(point/u.flip.y); result=u.stops[int(mod(tile.x+tile.y,2.0))]; return; }
    if(u.motion.x>0.0 || u.motion.y>0.0) {
        // Edges are extended, not wrapped, as in warpRaster(). Its sines use whole pixels, hence the half.
        vec2 at=point-0.5;
        point=clamp(at-vec2(u.motion.x*sin(tau*(at.y/100.0+u.motion.z)),u.motion.y*sin(tau*(at.x/100.0+u.motion.z))),
            vec2(0.0),vec2(639.0,399.0))+0.5;
    }
    vec2 d=point-u.axes.zw;
    vec2 p=vec2(d.x*u.axes.x+d.y*u.axes.y,-d.x*u.axes.y+d.y*u.axes.x)/u.shape.xy;
    float t;
    if(u.info.x<0.5) t=fract(atan(p.y,p.x)/tau*u.shape.w-u.shape.z);
    else {
        float field=0.0;
        for(int i=0;i<int(u.info.z);++i) { vec2 s=p-u.sites[i].xy; field+=0.012/(dot(s,s)+0.008); }
        t=clamp((field-0.35)*0.7,0.0,1.0);
    }
    result=palette(t)*u.motion.w;
}
