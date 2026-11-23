#!/bin/bash
# build.sh [outdir] -- compila texcache_build para el Mac (arm64, NEON). Sin instalar nada. Rutas calculadas en ejecucion.
#   uso: build.sh [outdir]   (por defecto ./out junto a este script)  -> <outdir>/texcache_build
set -e
D=$(cd "$(dirname "$0")" && pwd); N=$(cd "$D/../../../.." && pwd); T=$N/third_party; O=${1:-$D/out}; mkdir -p $O/obj
CXX="clang++ -target arm64-apple-macos13 -std=c++20 -O2 -w"
AST="-I$T/astcenc/Source -DASTCENC_NEON=1 -DASTCENC_SSE=0 -DASTCENC_AVX=0 -DASTCENC_POPCNT=0 -DASTCENC_F16C=0 -DASTCENC_SVE=0"
objs=""
for f in $T/astcenc/Source/astcenc_*.cpp; do b=$(basename $f .cpp); $CXX $AST -c $f -o $O/obj/$b.o & objs="$objs $O/obj/$b.o"; done
for b in ProcessRGB Dither Tables Decode; do $CXX -I$T/etcpak -c $T/etcpak/$b.cpp -o $O/obj/etc_$b.o & objs="$objs $O/obj/etc_$b.o"; done
$CXX $AST -I$T/etcpak -I$D/../.. -c $D/texcache_build.cpp -o $O/obj/texcache_build.o &
wait
$CXX $objs $O/obj/texcache_build.o -o $O/texcache_build -lpthread -lz
echo "ok $O/texcache_build"
