#version 450
layout(location=0) in vec2 uv; layout(location=0) out vec4 o;
layout(set=0, binding=2) uniform samplerCube s;
layout(push_constant) uniform PC { vec4 a; uint b; float c; uvec2 d; } pc;   // a.x = lod, b = cara
void main(){
  vec2 st = uv * 2.0 - 1.0; float sc = st.x, tc = st.y; vec3 dir;
  if (pc.b == 0u) dir = vec3(1.0, -tc, -sc); else if (pc.b == 1u) dir = vec3(-1.0, -tc, sc);
  else if (pc.b == 2u) dir = vec3(sc, 1.0, tc); else if (pc.b == 3u) dir = vec3(sc, -1.0, -tc);
  else if (pc.b == 4u) dir = vec3(sc, -tc, 1.0); else dir = vec3(-sc, -tc, -1.0);
  o = textureLod(s, dir, pc.a.x);
}
