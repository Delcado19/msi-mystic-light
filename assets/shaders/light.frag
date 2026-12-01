#version 440
// Same formula as glowAt(); the lights add up here, effect.frag turns the sum into a color as glowPixel() does.
layout(location=0) in vec2 point;
layout(location=1) flat in vec4 segment;
layout(location=2) flat in vec4 glow;
layout(location=3) flat in vec4 spot;
layout(location=4) flat in float fade;
layout(location=0) out vec4 result;
void main()
{
    vec2 q=point-segment.xy;
    float length2=dot(segment.zw,segment.zw),along=length2>0.0 ? clamp(dot(q,segment.zw)/length2,0.0,1.0) : 0.0;
    vec2 e=q-along*segment.zw;
    float distance2=dot(e,e),left=1.0-fade*along;
    float halo=max(0.0,1.0-distance2*glow.w),core=max(0.0,1.0-distance2*spot.w);
    halo*=halo; core*=core;
    result=vec4((halo*halo*glow.rgb+core*core*spot.rgb)*left*left,0.0);
}
