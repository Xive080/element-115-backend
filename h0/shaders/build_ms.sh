#!/bin/bash
# compila ms2glsl en Mac (MojoShader en ../../third_party/mojoshader, fuera de zdec)
cd "$(dirname "$0")"; M=../../third_party/mojoshader; O=${TMPDIR:-/tmp}/msobj; mkdir -p $O
for f in $M/mojoshader.c $M/mojoshader_common.c $M/mojoshader_effects.c $M/profiles/mojoshader_profile_{common,glsl,arb1,bytecode,d3d,hlsl,metal,spirv}.c; do
  clang -O1 -w -DMOJOSHADER_NO_VERSION_INCLUDE=1 -I$M -I$M/profiles -c $f -o $O/$(basename $f .c).o || exit 1; done
clang++ -O1 -DMOJOSHADER_NO_VERSION_INCLUDE=1 -I$M ms2glsl.cpp $O/*.o -o ms2glsl
