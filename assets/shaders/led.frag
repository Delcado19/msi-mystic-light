#version 440
// Circle or keyboard key in the color of its LED, with its number: the number mask is painted once by QPainter, its color
// follows the light here (same rule as LightingCanvas::paintComponents).
layout(location=0) in vec2 local;
layout(location=1) in vec2 target;
layout(location=2) flat in vec4 light;
layout(location=3) flat in vec3 box;
layout(location=0) out vec4 result;
layout(std140,binding=0) uniform View { mat4 clip; vec4 size; } u;
layout(binding=1) uniform sampler2D numbers;
void main()
{
    vec2 q=abs(local)-box.xy+box.z;
    float distance=length(max(q,vec2(0.0)))+min(max(q.x,q.y),0.0)-box.z;
    float coverage=clamp(0.5-distance,0.0,1.0);
    float lightness=(max(max(light.r,light.g),light.b)+min(min(light.r,light.g),light.b))*0.5;
    vec3 ink=lightness>0.55 ? vec3(11.0,18.0,32.0)/255.0 : vec3(244.0,248.0,255.0)/255.0;
    float number=u.size.z>0.5 ? texture(numbers,target/u.size.xy).r : 0.0;
    result=vec4(mix(light.rgb,ink,number),1.0)*coverage;
}
