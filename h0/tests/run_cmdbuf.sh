#!/bin/bash
# Compila tests/cmdbuf_layout.cpp (arm64 Mac, mismas cabeceras/shims que check_gfx.sh) y lo ejecuta.
H=$(cd "$(dirname "$0")/.." && pwd); Z=$H/../zdec
mkdir -p $H/out
clang++ -std=c++20 -I $H/compat -include $H/compat/prelude.h -I $Z -I $Z/src -I $Z/src/libs -DBO1_MP -fpermissive -w -Wno-c++11-narrowing -ferror-limit=0 \
  $H/tests/cmdbuf_layout.cpp -o $H/out/cmdbuf_layout 2>&1 | grep -E "error" | head -20
$H/out/cmdbuf_layout
