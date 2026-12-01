#version 440
// All layers of the preview in one pass, at the resolution of the screen. Same formulas as preparedGradient(), warpRaster(),
// preparedMask() and composeLighting(); test_gpu_preview compares them at 640x400. Very similar, not identical: the preview
// may be sharper than the raster the LED colors come from (owner decision 2026-12-01).
layout(location=0) out vec4 result;
const int maxEntries=64;
struct Entry {
    vec4 axes;     // cosine, sine, origin
    vec4 shape;    // extent, phase (one turn), repetitions
    vec4 motion;   // warp, warpY, warp time, opacity
    vec4 info;     // kind (EffectKind), stop count, site count, operation: 0 draw, 1 begin group, 2 end group
    vec4 layer;    // blend (0 normal, 1 multiply, 2 screen, 3 overlay), mask slot or -1, mask linked, clip to frame
    vec4 a;        // width, amplitude, cells, fill order
    vec4 b;        // detail, height, frequency, contrast
    vec4 c;        // pattern warp, wavelength, distance metric, seed
    vec4 d;        // gradient offset, travelling, phase*4 as an angle, sum of lights
    vec4 noiseFraction; // moving part of the noise coordinate per octave ...
    ivec4 noiseBase;    // ... and its whole part: a float loses it after some hours
    vec4 back;     // color where a pattern does not cover
    vec4 frame;    // center of the clip frame, layer picture slot or -1, its hue rotation in turns
    vec4 maskX, maskY; // canvas point -> mask point
    vec4 stops[17];    // premultiplied
    vec4 positions[5]; // four per vector
    vec4 sites[24];    // two per vector
};
layout(std140,binding=0) uniform Scene {
    vec4 view;  // canvas origin in target pixels, target pixels per canvas unit
    vec4 flip;  // target height when the framebuffer's y axis points up, else 0; checkerboard tile, checkerboard on, picture on
    vec4 count; // entries
    Entry entries[maxEntries];
} u;
layout(binding=1) uniform sampler2D picture; // the whole canvas picture from the processor
layout(binding=2) uniform sampler2DArray masks;
layout(binding=3) uniform sampler2DArray rasters; // pictures of single layers without a formula here
layout(binding=4) uniform sampler2DArray lights;  // sums of glowing particles (light.frag)
const float pi=3.14159265358979;
const float tau=6.28318530718;

float stopPosition(int e,int i) { return u.entries[e].positions[i>>2][i&3]; }
vec2 site(int e,int i) { vec4 pair=u.entries[e].sites[i>>1]; return (i&1)==0 ? pair.xy : pair.zw; }
vec4 palette(int e,float t)
{
    int count=int(u.entries[e].info.y);
    float before=stopPosition(e,0);
    if(t<before) return u.entries[e].stops[0];
    for(int i=1;i<count;++i) {
        float next=stopPosition(e,i);
        if(t<next) return mix(u.entries[e].stops[i-1],u.entries[e].stops[i],(t-before)/(next-before));
        before=next;
    }
    return u.entries[e].stops[count-1];
}
float lattice(int x,int y,uint seed)
{
    uint hash=uint(x)*374761393u+uint(y)*668265263u+seed*1442695041u;
    hash=(hash^(hash>>13))*1274126177u; hash^=hash>>16;
    return float(hash&0xffffffu)/16777215.0;
}
float noise(vec2 p,int baseY,uint seed)
{
    vec2 whole=floor(p),f=p-whole; f=f*f*(3.0-2.0*f);
    int x=int(whole.x),y=int(whole.y)+baseY;
    return mix(mix(lattice(x,y,seed),lattice(x+1,y,seed),f.x),mix(lattice(x,y+1,seed),lattice(x+1,y+1,seed),f.x),f.y);
}
float remainderOf(float value,float size) { return value-size*floor(value/size+0.5); }
vec2 warped(int e,vec2 point)
{
    vec4 motion=u.entries[e].motion;
    if(motion.x<=0.0 && motion.y<=0.0) return point;
    // Edges are extended, not wrapped. The raster's sines use whole pixels, hence the half.
    vec2 at=point-0.5;
    return clamp(at-vec2(motion.x*sin(tau*(at.y/100.0+motion.z)),motion.y*sin(tau*(at.x/100.0+motion.z))),vec2(0.0),vec2(639.0,399.0))+0.5;
}
vec4 turnedHue(vec4 color,float turns)
{
    float high=max(max(color.r,color.g),color.b),low=min(min(color.r,color.g),color.b),range=high-low;
    if(range<=0.0) return color; // gray has no hue
    float hue=high==color.r ? (color.g-color.b)/range : high==color.g ? (color.b-color.r)/range+2.0 : (color.r-color.g)/range+4.0;
    vec3 wheel=abs(mod(vec3(hue)+turns*6.0+vec3(0.0,4.0,2.0),6.0)-3.0)-1.0;
    return vec4(low+range*clamp(wheel,0.0,1.0),color.a); // premultiplied: value and saturation scale alike
}
vec4 source(int e,vec2 point)
{
    if(u.entries[e].d.w>0.5) { // as glowPixel()
        vec3 sum=textureLod(lights,vec3(point/vec2(640.0,400.0),u.entries[e].frame.z),0.0).rgb;
        float brightest=max(max(sum.r,sum.g),sum.b);
        if(brightest<1e-5) return vec4(0.0);
        sum=sqrt(sum*(1.0-exp(-1.6*brightest))/brightest);
        return vec4(sum,max(max(sum.r,sum.g),sum.b));
    }
    if(u.entries[e].frame.z>-0.5) {
        vec4 color=textureLod(rasters,vec3(point/vec2(640.0,400.0),u.entries[e].frame.z),0.0);
        return u.entries[e].frame.w!=0.0 ? turnedHue(color,u.entries[e].frame.w) : color;
    }
    int kind=int(u.entries[e].info.x);
    if(kind==0) return u.entries[e].back; // Static Color
    vec4 axes=u.entries[e].axes,shape=u.entries[e].shape,a=u.entries[e].a,b=u.entries[e].b,c=u.entries[e].c,d4=u.entries[e].d;
    vec2 d=point-axes.zw;
    vec2 p=vec2(d.x*axes.x+d.y*axes.y,-d.x*axes.y+d.y*axes.x)/shape.xy;
    float phase=shape.z,repetitions=shape.w;
    if(u.entries[e].layer.w>0.5) {
        vec2 f=point-u.entries[e].frame.xy;
        if(abs(f.x*axes.x+f.y*axes.y)>shape.x*0.5 || abs(-f.x*axes.y+f.y*axes.x)>shape.y*0.5) return vec4(0.0);
    }
    float t=p.x+0.5-d4.x,coverage=1.0;
    if(kind==1) { if(d4.y>0.5) t=fract(t); }                                  // Linear
    else if(kind==2) { t=2.0*length(p); if(d4.y>0.5) t=fract(t); }            // Radial
    else if(kind==3) { t=atan(p.y,p.x)/tau; if(t<0.0) t+=1.0; }               // Conical
    else if(kind==4) {                                                        // Stripes
        float n=u.entries[e].info.y; t=min(floor(fract(t*repetitions)*n),n-1.0)/(n-1.0);
    }
    else if(kind==5) t=(1.0-cos(tau*t*repetitions))*0.5;                      // Waves
    else if(kind==22) t=fract(atan(p.y,p.x)/tau*repetitions-phase);           // Pinwheel
    else if(kind==23) t=fract(atan(p.y,p.x)/tau+length(p)*repetitions-phase); // Spiral
    else if(kind==24) {                                                       // Visor
        float center=0.5+0.5*sin(tau*phase);
        coverage=clamp(1.0-abs(p.x+0.5-center)/a.x,0.0,1.0);
        t=clamp(0.5+(p.x+0.5-center)/(2.0*a.x),0.0,1.0);
    }
    else if(kind==25 || kind==26) {                                           // Sine Wave, DNA
        float repeats=repetitions/(kind==26 ? c.y : 1.0);
        float wave=(p.x+0.5)*repeats-phase,height=a.y*sin(tau*wave),distance=abs(p.y-height);
        if(kind==26) {
            distance=min(distance,abs(p.y+height));
            if(abs(p.y)<=abs(height)) distance=min(distance,abs(remainderOf(wave-0.25,0.5))/repeats*2.0);
        }
        coverage=clamp(1.0-distance/a.x,0.0,1.0); t=fract(wave);
    }
    else if(kind==27) {                                                       // Pixel Fill
        int cells=int(a.z);
        int cx=clamp(int(floor((p.x+0.5)*a.z)),0,cells-1),cy=clamp(int(floor((p.y+0.5)*a.z)),0,cells-1);
        int order=cy*cells+cx;
        if(a.w>0.5 && a.w<1.5) order=cy*cells+((cy&1)==1 ? cells-1-cx : cx);
        else if(a.w>1.5) {
            int ring=min(min(cx,cy),min(cells-1-cx,cells-1-cy)),side=cells-2*ring;
            order=cells*cells-side*side;
            if(cy==ring) order+=cx-ring;
            else if(cx==cells-1-ring) order+=side-1+cy-ring;
            else if(cy==cells-1-ring) order+=2*(side-1)+cells-1-ring-cx;
            else order+=3*(side-1)+cells-1-ring-cy;
        }
        coverage=p.x<-0.5 || p.x>=0.5 || p.y<-0.5 || p.y>=0.5 ? 0.0 : clamp(phase*a.z*a.z-float(order),0.0,1.0);
        t=float(order)/(a.z*a.z-1.0);
    }
    else if(kind==28) {                                                       // Voronoi
        float nearest=1e20; int found=0;
        for(int i=0;i<int(u.entries[e].info.z);++i) {
            vec2 s=abs(p-site(e,i));
            float distance=c.z>1.5 ? max(s.x,s.y) : c.z>0.5 ? s.x+s.y : dot(s,s);
            if(distance<nearest) { nearest=distance; found=i; }
        }
        t=float(found)/(u.entries[e].info.z-1.0);
    }
    else if(kind==29) {                                                       // Fireplace
        if(abs(p.x)>0.5 || abs(p.y)>0.5) return vec4(0.0);
        vec4 moving=u.entries[e].noiseFraction; ivec4 base=u.entries[e].noiseBase; uint seed=uint(c.w);
        vec2 q=vec2((p.x+0.5)*b.x*3.0+0.3*sin(p.y*8.0+d4.z),(p.y+0.5)*b.x);
        float value=0.65*noise(q+vec2(0.0,moving.x),base.x,seed)+0.25*noise(q*2.0+vec2(0.0,moving.y),base.y,seed+1u)
            +0.1*noise(q*4.0+vec2(0.0,moving.z),base.z,seed+2u);
        coverage=clamp((0.5-abs(p.x))*30.0,0.0,1.0)*clamp((0.5-abs(p.y))*30.0,0.0,1.0);
        float bottom=clamp(1.0-(0.5-p.y)/b.y,0.0,1.0);
        t=clamp((bottom*1.15-(1.0-value)*0.85)*1.15,0.0,1.0)*clamp((0.5-abs(p.x))*8.0,0.0,1.0);
    }
    else if(kind==30) {                                                       // Radar
        float radius=length(p);
        if(radius>=0.5) return u.entries[e].back;
        float age=fract(phase-fract(atan(p.y,p.x)/tau)),beam=clamp(1.0-age/a.x,0.0,1.0);
        float ring=abs(remainderOf(radius*2.0*repetitions,1.0));
        float grid=ring<0.018 || min(abs(p.x),abs(p.y))<0.002 ? 0.16 : 0.0;
        coverage=max(beam,grid)*clamp((0.5-radius)*200.0,0.0,1.0);
        t=clamp(age/a.x,0.0,1.0)*0.7;
    }
    else if(kind==32) {                                                       // Plasma
        float s=tau*phase;
        float x=p.x*b.z+c.x*0.3*sin(p.y*9.0+s),y=p.y*b.z+c.x*0.3*sin(p.x*9.0-s);
        t=0.5+b.w*(sin(x*12.0+s)+sin(y*12.0-s)+sin((x+y)*9.0+s)+sin(length(vec2(x,y))*18.0-s))/8.0;
    }
    else if(kind==33) t=fract(length(p)*repetitions-phase);                   // Ripples
    else if(kind==34) {                                                       // Aurora
        float value=noise(vec2((p.x+0.5)*b.x,u.entries[e].noiseFraction.w),u.entries[e].noiseBase.w,uint(c.w));
        float curtain=a.y*sin(p.x*10.0+phase*tau)+0.12*(value-0.5);
        coverage=exp(-abs(p.y-curtain)/max(0.01,a.x))*(0.55+0.45*value);
        t=clamp(0.5+p.y+value*0.25,0.0,1.0);
    }
    else if(kind==35) {                                                       // Lava Lamp
        float field=0.0;
        for(int i=0;i<int(u.entries[e].info.z);++i) { vec2 s=p-site(e,i); field+=0.012/(dot(s,s)+0.008); }
        t=clamp((field-0.35)*0.7,0.0,1.0);
    }
    else if(kind==36) {                                                       // Checkerboard
        vec2 cell=floor(fract(p+0.5+phase)*a.z); t=mod(cell.x+cell.y,2.0);
    }
    else {                                                                    // Kaleidoscope
        float radius=length(p)*b.z,sector=cos((atan(p.y,p.x)+c.x*radius*4.0)*repetitions);
        t=0.5+b.w*0.25*(sin(sector*radius*20.0+tau*phase)+sin(radius*16.0-tau*phase));
    }
    vec4 color=palette(e,t);
    return coverage<1.0 ? mix(kind==29 ? vec4(0.0) : u.entries[e].back,color,coverage) : color;
}
float maskAt(int e,vec2 point)
{
    float slot=u.entries[e].layer.y;
    if(slot<0.0) return 1.0;
    if(u.entries[e].layer.z>0.5) {
        vec3 at=vec3(warped(e,point),1.0);
        point=vec2(dot(u.entries[e].maskX.xyz,at),dot(u.entries[e].maskY.xyz,at));
    }
    return textureLod(masks,vec3(point/vec2(640.0,400.0),slot),0.0).r;
}
// QPainter's premultiplied formulas.
vec4 blended(int mode,vec4 s,vec4 under)
{
    float alpha=s.a+under.a-s.a*under.a;
    if(mode==0) return s+under*(1.0-s.a);
    if(mode==2) return vec4(s.rgb+under.rgb-s.rgb*under.rgb,alpha);
    vec3 outside=s.rgb*(1.0-under.a)+under.rgb*(1.0-s.a);
    if(mode==1) return vec4(s.rgb*under.rgb+outside,alpha);
    vec3 low=2.0*s.rgb*under.rgb,high=vec3(s.a*under.a)-2.0*(under.a-under.rgb)*(s.a-s.rgb);
    return vec4(mix(high,low,vec3(lessThan(2.0*under.rgb,vec3(under.a))))+outside,alpha);
}
void main()
{
    vec2 fragment=gl_FragCoord.xy;
    if(u.flip.x>0.0) fragment.y=u.flip.x-fragment.y;
    vec2 point=(fragment-u.view.xy)/u.view.zw;
    if(point.x<0.0 || point.y<0.0 || point.x>=640.0 || point.y>=400.0) discard;
    vec4 color=vec4(0.0);
    if(u.flip.w>0.5) color=textureLod(picture,point/vec2(640.0,400.0),0.0);
    else {
        // Groups and trails are composed on their own first; below them waits what was there before.
        vec4 below0=vec4(0.0),below1=vec4(0.0),below2=vec4(0.0);
        for(int e=0;e<int(u.count.x);++e) {
            int operation=int(u.entries[e].info.w);
            if(operation==1) { below2=below1; below1=below0; below0=color; color=vec4(0.0); continue; }
            vec4 s,under;
            if(operation==2) { s=color; under=below0; below0=below1; below1=below2; }
            else { s=source(e,warped(e,point)); under=color; }
            s*=u.entries[e].motion.w*maskAt(e,point);
            color=blended(int(u.entries[e].layer.x),s,under);
        }
    }
    if(u.flip.z>0.5) {
        vec2 tile=floor(point/u.flip.y);
        vec3 board=mod(tile.x+tile.y,2.0)<0.5 ? vec3(53.0,56.0,61.0)/255.0 : vec3(72.0,75.0,80.0)/255.0; // as LightingCanvas
        color=vec4(color.rgb+board*(1.0-color.a),1.0);
    }
    result=color;
}
