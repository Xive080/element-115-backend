#version 450
layout(location=0) in vec2 uv; layout(location=0) out vec4 o;
layout(set=0, binding=2) uniform sampler2D s;
layout(push_constant) uniform PC { vec4 a; uint b; float c; uvec2 d; } pc;   // a.x = lod
void main(){ o = textureLod(s, uv, pc.a.x); }
