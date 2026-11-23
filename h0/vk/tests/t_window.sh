#!/bin/bash
# t_window.sh [T08a] -- compila y enlaza los tests de WSI del Mac: t_window (ventana real o layer suelto, bucle de 600 frames) y
# t_present (blit con letterbox/rotacion sobre imagen propia). Necesitan Cocoa, que build_vk.sh no enlaza, y Cocoa choca con
# compat/Windows.h, asi que el ayudante de ventana (t_window_win.mm) se compila APARTE, sin el prelude.
# Usa la libv9.a con WSI=mac (este script la construye). uso: tests/t_window.sh [t_window|t_present ...]  (sin args: los dos)
set -e
V=$(cd "$(dirname "$0")/.." && pwd); H=$V/..; N=$H/..; Z=$N/zdec; O=$V/out_mac; BREW=$(brew --prefix); mkdir -p $O/tests $O/obj
WSI=mac "$V/build_vk.sh" mac >/dev/null
CF="${OPT:--O1 -g} -w -I$V -I$H/compat -include $H/compat/prelude.h -I$Z -I$Z/src -I$N/third_party/volk -I$N/third_party/vma -I$BREW/include -DVK_USE_PLATFORM_METAL_EXT -DD3D9_VK -DVK_ENABLE_BETA_EXTENSIONS"
clang++ -target arm64-apple-macos13 -std=c++20 -O1 -g -w -fobjc-arc -x objective-c++ -c $V/tests/t_window_win.mm -o $O/obj/t_window_win.o
for t in ${@:-t_window t_present}; do
  clang++ -target arm64-apple-macos13 -std=c++20 $CF $V/tests/$t.cpp $O/obj/t_window_win.o $O/libv9.a -lz -framework Cocoa -framework Foundation -framework QuartzCore -framework Metal -o $O/tests/$t
  echo "ok $O/tests/$t"
done
