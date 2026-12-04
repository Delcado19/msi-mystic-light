#version 440
// One quad per LED, with a margin for the soft edge.
layout(location=0) in vec4 place; // center, half size in target pixels
layout(location=1) in vec4 form;  // corner radius, cosine, sine of the rotation
layout(location=2) in vec4 color;
layout(location=0) out vec2 local;
layout(location=1) out vec2 target;
layout(location=2) flat out vec4 light;
layout(location=3) flat out vec3 box;
layout(std140,binding=0) uniform View { mat4 clip; vec4 size; } u;
void main()
{
    vec2 corner=vec2(float(gl_VertexIndex&1),float(gl_VertexIndex>>1))*2.0-1.0;
    local=corner*(place.zw+1.5);
    target=place.xy+vec2(local.x*form.y-local.y*form.z,local.x*form.z+local.y*form.y);
    light=color; box=vec3(place.zw,form.x);
    gl_Position=u.clip*vec4(target.x/u.size.x*2.0-1.0,1.0-target.y/u.size.y*2.0,0.0,1.0);
}
