#!/bin/bash
H=$(cd "$(dirname "$0")" && pwd); Z=$H/../zdec
CXX=~/Library/Android/sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/darwin-x86_64/bin/aarch64-linux-android26-clang++
mkdir -p $H/out; ok=0; fail=0
for f in $Z/src/database/db_*.cpp; do
  b=$(basename $f .cpp)
  if $CXX -fsyntax-only -std=c++20 -I $H/compat -include $H/compat/prelude.h -I $Z -I $Z/src -I $Z/src/libs -DBO1_MP -fpermissive -w -Wno-c++11-narrowing -ferror-limit=0 $f >$H/out/$b.log 2>&1; then ok=$((ok+1)); echo "OK   $b"; else fail=$((fail+1)); echo "FAIL $b ($(grep -c 'error:' $H/out/$b.log) errores)"; fi
done
echo "ok=$ok fail=$fail total=$((ok+fail))"
