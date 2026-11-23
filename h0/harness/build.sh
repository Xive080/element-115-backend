#!/bin/bash
# Harness H0: compila db_*.cpp para arm64 (Mac por defecto; TARGET=ndk para Android) + stubs autogenerados.
set -e
H=$(cd "$(dirname "$0")/.." && pwd); Z=$H/../zdec; O=$H/harness/out${TARGET:+_$TARGET}; mkdir -p $O/obj
if [ "$TARGET" = ndk ]; then
  CXX=~/Library/Android/sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/darwin-x86_64/bin/aarch64-linux-android26-clang++; LIBS="-lz -llog -static-libstdc++"
else CXX="clang++ -target arm64-apple-macos13"; LIBS="-lz"; fi
FL="-std=c++20 ${OPT:--O1} -g -I $H/harness/shim -I $H/compat -include $H/compat/prelude.h -I $Z -I $Z/src -I $Z/src/libs -DBO1_MP -DH0_HARNESS -fpermissive -w -Wno-c++11-narrowing -fno-strict-aliasing"
objs=""
for f in $Z/src/database/db_*.cpp $H/harness/rt.cpp $H/harness/main.cpp; do
  b=$(basename $f .cpp); o=$O/obj/$b.o; objs="$objs $o"
  if [ ! -f $o ] || [ $f -nt $o ] || [ -n "$(find $H/../zdec/src -name "*.h" -newer $o -print -quit)" ] || [ -n "$FORCE" ]; then echo "CC $b"; $CXX $FL -c $f -o $o & fi
done; wait
# stubs: simbolos indefinidos que no resuelve ningun objeto
python3 -I $H/harness/genstubs.py $O/obj $O/stubs.s "$CXX"
echo "AS stubs"; $CXX -c $O/stubs.s -o $O/obj/stubs.o
$CXX $O/obj/*.o $LIBS -o $O/ffload
echo built $O/ffload
