#!/bin/bash
# build_mojoshader_vk.sh [T05] -- MojoShader (perfil "spirv") con el parche local de V9 -> $OUT/libmojoshader_vk.a
#   Copia third_party/mojoshader a un directorio de trabajo, aplica patches/mojoshader_profile_spirv.patch (third_party queda INTACTO)
#   y compila. Uso: build_mojoshader_vk.sh [mac|ndk]     (OUT por defecto: <vk>/out_<mac|ndk>/ms)
#   Sin MOJOSHADER_FLIP_RENDERTARGET ni MOJOSHADER_DEPTH_CLIPPING (Vulkan: z en [0,1], el flip va por viewport negativo).
set -e
V=$(cd "$(dirname "$0")" && pwd); M=$V/../../third_party/mojoshader; T=${1:-mac}
O=${OUT:-$V/out_$T/ms}; mkdir -p $O; rm -rf $O/src; mkdir -p $O/src
cp -R $M/. $O/src/
( cd $O/src && patch -s -p0 < $V/patches/mojoshader_profile_spirv.patch )
if [ $T = ndk ]; then
  NDKR=$(ls -d "$HOME"/Library/Android/sdk/ndk/28.* 2>/dev/null | tail -1); B=$NDKR/toolchains/llvm/prebuilt/darwin-x86_64/bin
  CC="$B/aarch64-linux-android26-clang -ffile-prefix-map=$(cd $V/../.. && pwd)/="; AR="$B/llvm-ar"   # OLA 15F: sin rutas del Mac en __FILE__ del .so
else CC="clang -target arm64-apple-macos13"; AR=ar; fi
D="-DMOJOSHADER_NO_VERSION_INCLUDE=1"
S=$O/src; objs=""
for f in $S/mojoshader.c $S/mojoshader_common.c $S/mojoshader_effects.c $S/profiles/mojoshader_profile_{common,arb1,bytecode,d3d,hlsl,metal,spirv,glsl}.c; do
  b=$(basename $f .c); $CC -O2 -fPIC -w $D -I$S -I$S/profiles -c $f -o $O/$b.o & objs="$objs $O/$b.o"; done; wait
rm -f $O/libmojoshader_vk.a; $AR rcs $O/libmojoshader_vk.a $objs; echo "ok $O/libmojoshader_vk.a"
