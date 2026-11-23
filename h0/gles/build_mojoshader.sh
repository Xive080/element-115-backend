#!/bin/bash
# MojoShader (perfil glsles3 + backend GL) para el backend GLES del P4. Aplica el parche local a una copia del perfil GLSL
# (third_party queda intacto) y compila a $OUT/libmojoshader.a. Uso: build_mojoshader.sh [ndk|mac]
set -e
cd "$(dirname "$0")"; G=$PWD; M=$G/../../third_party/mojoshader; T=${1:-ndk}
O=$G/out_$T/ms; mkdir -p $O/src
NDK=~/Library/Android/sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/darwin-x86_64/bin
if [ $T = ndk ]; then CC="$NDK/aarch64-linux-android26-clang"; AR="$NDK/llvm-ar"; else CC="clang -target arm64-apple-macos13"; AR=ar; fi
cp $M/profiles/mojoshader_profile_glsl.c $O/src/mojoshader_profile_glsl.c
patch -s $O/src/mojoshader_profile_glsl.c < patches/mojoshader_profile_glsl.patch
D="-DMOJOSHADER_NO_VERSION_INCLUDE=1 -DMOJOSHADER_FLIP_RENDERTARGET -DMOJOSHADER_DEPTH_CLIPPING -DMOJOSHADER_HALF_PIXEL -DMOJOSHADER_ALPHA_TEST"
objs=""
for f in $M/mojoshader.c $M/mojoshader_common.c $M/mojoshader_effects.c $M/mojoshader_opengl.c $O/src/mojoshader_profile_glsl.c $M/profiles/mojoshader_profile_{common,arb1,bytecode,d3d,hlsl,metal,spirv}.c; do
  b=$(basename $f .c); $CC -O2 -fPIC -w $D -I$M -I$M/profiles -c $f -o $O/$b.o & objs="$objs $O/$b.o"; done; wait
rm -f $O/libmojoshader.a; $AR rcs $O/libmojoshader.a $objs; echo "ok $O/libmojoshader.a"
