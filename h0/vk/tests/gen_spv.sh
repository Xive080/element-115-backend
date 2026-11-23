#!/bin/bash
# gen_spv.sh [T06] -- regenera t_state_spv.h (SPIR-V del VS/PS de prueba) con glslangValidator de Homebrew. uso: gen_spv.sh
set -e; D=$(cd "$(dirname "$0")" && pwd); T=$(mktemp -d)
cat > $T/t.vert <<'G'
#version 450
layout(location=0) in vec3 pos; layout(location=1) in vec4 col; layout(location=0) out vec4 vcol;
void main() { gl_Position = vec4(pos, 1.0); vcol = col; }
G
cat > $T/t.frag <<'G'
#version 450
layout(location=0) in vec4 vcol; layout(location=0) out vec4 o;
void main() { o = vcol; }
G
glslangValidator -V --vn g_t_vs $T/t.vert -o $T/vs.h >/dev/null; glslangValidator -V --vn g_t_ps $T/t.frag -o $T/ps.h >/dev/null
{ echo "// generado por gen_spv.sh (glslangValidator) -- no editar"; cat $T/vs.h $T/ps.h; } > $D/t_state_spv.h; rm -rf $T; echo "ok $D/t_state_spv.h"
