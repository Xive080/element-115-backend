#!/bin/bash
# build_vk.sh [T00] -- compila libv9.a (backend Vulkan) y los tests. Sin instalar nada global; rutas calculadas en ejecucion.
#   uso: build_vk.sh mac|ndk [test ...]      (sin tests => solo libv9.a)
#   WSI=none|mac|android (por defecto none; mac/android requieren vk_wsi_mac.mm / vk_wsi_android.cpp de T08a/T08b)
#   OPT=-O2 (defecto -O1 -g)   ASAN=1 => -fsanitize=address en tests
#   salida: out_<mac|ndk>/libv9.a, out_<mac|ndk>/tests/<test>   (V9_OUT=dir cambia la carpeta de salida)
#   [Integracion O1] libv9.a INCLUYE MojoShader parcheado (perfil spirv, build_mojoshader_vk.sh -> <salida>/ms/libmojoshader_vk.a):
#   vk_shader.o lo necesita y g9::Shutdown lo enlaza siempre (ShaderShutdown). Quien enlace libv9.a NO debe enlazar otra MojoShader.
#   Se recompila MojoShader solo si falta la .a o el parche/script es mas nuevo.
set -e
V=$(cd "$(dirname "$0")" && pwd); H=$V/..; N=$H/..; Z=$N/zdec; T=${1:-mac}; shift || true
WSI=${WSI:-none}; OPT=${OPT:--O1 -g}; O=${V9_OUT:-$V/out_$T}; mkdir -p $O/obj $O/tests
# ---- toolchain / cabeceras Vulkan
if [ $T = mac ]; then
  BREW=$(brew --prefix); CC="clang -target arm64-apple-macos13"; CXX="clang++ -target arm64-apple-macos13"; AR=ar
  VKINC="-I$BREW/include -DVK_USE_PLATFORM_METAL_EXT"; SYS="-lz -framework Foundation -framework QuartzCore -framework Metal"
elif [ $T = ndk ]; then
  NDKR=$(ls -d "$HOME"/Library/Android/sdk/ndk/28.* 2>/dev/null | tail -1); [ -n "$NDKR" ] || { echo "falta el NDK 28 en ~/Library/Android/sdk/ndk"; exit 1; }
  B=$NDKR/toolchains/llvm/prebuilt/darwin-x86_64/bin; CC="$B/aarch64-linux-android26-clang"; CXX="$B/aarch64-linux-android26-clang++"; AR=$B/llvm-ar
  PFX="-ffile-prefix-map=$(cd $N && pwd)/="; CC="$CC $PFX"; CXX="$CXX $PFX"   # OLA 15F: sin rutas del Mac (__FILE__, asserts de VMA) en el .so
  VKINC="-DVK_USE_PLATFORM_ANDROID_KHR"; SYS=""
else echo "uso: $0 mac|ndk [tests]"; exit 1; fi
# Mismo entorno de cabeceras que harness2/build.sh (compat D3D9): -I compat -include prelude.h -I zdec(/src)
CF="$OPT -fPIC -w -I$V -I$H/compat -include $H/compat/prelude.h -I$Z -I$Z/src -I$N/third_party/volk -I$N/third_party/vma $VKINC -DD3D9_VK -DVK_ENABLE_BETA_EXTENSIONS"
CXXF="-std=c++20 $CF -fno-exceptions-disabled"; CXXF=${CXXF/-fno-exceptions-disabled/}
mods="vk_device vk_frame vk_ring vk_buffer vk_texture vk_formats vk_texcache vk_shader vk_state vk_pipeline vk_pass vk_draw vk_budget vk_present"
objs=""
$CC -O2 -fPIC -w -I$N/third_party/volk $VKINC -c $N/third_party/volk/volk.c -o $O/obj/volk.o & objs="$O/obj/volk.o"
for m in $mods; do $CXX $CXXF -c $V/$m.cpp -o $O/obj/$m.o & objs="$objs $O/obj/$m.o"; done
case $WSI in
  none) $CXX $CXXF -c $V/vk_wsi_none.cpp -o $O/obj/vk_wsi.o & objs="$objs $O/obj/vk_wsi.o";;
  mac) $CXX $CXXF -x objective-c++ -c $V/vk_wsi_mac.mm -o $O/obj/vk_wsi.o & objs="$objs $O/obj/vk_wsi.o";;
  android) $CXX $CXXF -c $V/vk_wsi_android.cpp -o $O/obj/vk_wsi.o & objs="$objs $O/obj/vk_wsi.o";;
esac
MS=$O/ms/libmojoshader_vk.a
if [ ! -f $MS ] || [ $V/patches/mojoshader_profile_spirv.patch -nt $MS ] || [ $V/build_mojoshader_vk.sh -nt $MS ]; then OUT=$O/ms $V/build_mojoshader_vk.sh $T >/dev/null & fi
wait
[ -f $MS ] || { echo "falta $MS"; exit 1; }
msobjs=$(ls $O/ms/*.o)
rm -f $O/libv9.a; $AR rcs $O/libv9.a $objs $msobjs; echo "ok $O/libv9.a (+MojoShader spirv)"
# ---- tests (solo Mac: ejecutables)
for t in "$@"; do
  [ $T = mac ] || { echo "los tests solo se enlazan en mac"; exit 1; }
  SAN=""; [ -n "$ASAN" ] && SAN="-fsanitize=address"
  $CXX $CXXF $SAN $V/tests/$t.cpp $O/libv9.a $SYS -o $O/tests/$t; echo "ok $O/tests/$t"
done
