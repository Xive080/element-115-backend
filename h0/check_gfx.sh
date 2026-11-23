#!/bin/bash
# syntax-only arm64 de 19 ficheros gfx_d3d. Uso: check_gfx.sh [-v]. Logs en out/gfx/*.log, errores unicos en out/gfx/all.txt
H=$(cd "$(dirname "$0")" && pwd); Z=$H/../zdec
CXX=~/Library/Android/sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/darwin-x86_64/bin/aarch64-linux-android26-clang++
mkdir -p $H/out/gfx; tot=0
for b in r_rendercmds rb_backend rb_shade r_shade r_state r_state_utils r_buffers r_image r_image_load_common r_image_load_obj r_material r_font r_rendertarget rb_resource rb_stats r_utils r_dvars r_scene r_shader_constant_set; do
  ( $CXX -fsyntax-only -std=c++20 -I $H/compat -include $H/compat/prelude.h -I $Z -I $Z/src -I $Z/src/libs -DBO1_MP -fpermissive -w -Wno-c++11-narrowing -ferror-limit=0 $Z/src/gfx_d3d/$b.cpp >$H/out/gfx/$b.log 2>&1 )
  n=$(grep -c 'error:' $H/out/gfx/$b.log); tot=$((tot+n)); printf "%-28s %s\n" $b $n
done
echo "TOTAL $tot"
cat $H/out/gfx/*.log | grep 'error:' | sed "s#$Z/##" | sort | uniq > $H/out/gfx/all.txt; wc -l < $H/out/gfx/all.txt
