#!/bin/bash
# build.sh [T05] -- compila tools/shaderbake (Mac) contra out_mac/libv9.a (build_vk.sh mac) y out_mac/ms/libmojoshader_vk.a (build_mojoshader_vk.sh mac).
#   salida: out_mac/tests/shaderbake    uso del binario: ver shaderbake.cpp. Ejecutar con vk/run_vk.sh (MoltenVK + validacion).
set -e
T=$(cd "$(dirname "$0")" && pwd); V=$T/../..; V=$(cd $V && pwd); H=$V/..; N=$H/..; Z=$N/zdec; O=$V/out_mac
BREW=$(brew --prefix)
[ -f $O/libv9.a ] || $V/build_vk.sh mac
[ -f $O/ms/libmojoshader_vk.a ] || $V/build_mojoshader_vk.sh mac
mkdir -p $O/tests
clang++ -target arm64-apple-macos13 -std=c++20 -O1 -g -w -fPIC -I$V -I$H/compat -include $H/compat/prelude.h -I$Z -I$Z/src -I$N/third_party/volk -I$N/third_party/vma \
  -I$BREW/include -DVK_USE_PLATFORM_METAL_EXT -DD3D9_VK -DVK_ENABLE_BETA_EXTENSIONS $T/shaderbake.cpp $O/libv9.a $O/ms/libmojoshader_vk.a \
  -L$BREW/lib -lSPIRV-Tools -lz -framework Foundation -framework QuartzCore -framework Metal -Wl,-rpath,$BREW/lib -o $O/tests/shaderbake
echo "ok $O/tests/shaderbake"
