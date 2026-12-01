#version 440
// One quad per glowing particle, around its head and tail.
layout(location=0) in vec4 place; // head, way to the end of the tail; canvas pixels
layout(location=1) in vec4 color; // as light, 1/radius^2 of the glow
layout(location=2) in vec4 core;  // as light, 1/radius^2 of the core
layout(location=3) in vec4 form;  // fade along the tail, reach
layout(location=0) out vec2 point;
layout(location=1) flat out vec4 segment;
layout(location=2) flat out vec4 glow;
layout(location=3) flat out vec4 spot;
layout(location=4) flat out float fade;
layout(std140,binding=0) uniform View { mat4 clip; vec4 up; } u; // up: 1 when the framebuffer's y axis points up, else -1
void main()
{
    float size=length(place.zw);
    vec2 along=size>0.0 ? place.zw/size : vec2(1.0,0.0),across=vec2(-along.y,along.x);
    float a=(gl_VertexIndex&1)==0 ? -form.y : size+form.y,b=(gl_VertexIndex>>1)==0 ? -form.y : form.y;
    point=place.xy+along*a+across*b;
    segment=place; glow=color; spot=core; fade=form.x;
    gl_Position=u.clip*vec4(point.x/320.0-1.0,(point.y/200.0-1.0)*u.up.x,0.0,1.0);
}
