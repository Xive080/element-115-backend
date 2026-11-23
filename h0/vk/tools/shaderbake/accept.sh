#!/bin/bash
# accept.sh [T05] -- criterio de aceptacion completo en el Mac. Uso: accept.sh [dir_shaders] [dir_trabajo]
#   dir_shaders: carpeta con los .vs/.ps volcados con H0_SHADER_DIR (por defecto native/h0/out/shaders)
#   1) bake #1 (cache vacia): spirv-val + modulos + pipelines   2) bake #2 (cache llena): 100 % acierto, traduccion ~0
#   3) spirv-val y spirv-dis|grep RelaxedPrecision con las HERRAMIENTAS de linea de comandos sobre el SPIR-V volcado   4) prueba de pixel exacta
set -e
T=$(cd "$(dirname "$0")" && pwd); V=$(cd $T/../.. && pwd); SH=${1:-$V/../out/shaders}; W=${2:-$V/out_mac/accept}
mkdir -p $W; rm -rf $W/dump $W/bake.spvc; mkdir $W/dump
$V/build_mojoshader_vk.sh mac >/dev/null; $V/build_vk.sh mac >/dev/null; $T/build.sh >/dev/null
SB=$V/out_mac/tests/shaderbake
echo "=== bake #1 (cache vacia) ==="; $V/run_vk.sh $SB bake $SH --cache $W/bake.spvc --dump $W/dump | tee $W/bake1.log | grep -v "^\[bake\]   "
echo "=== bake #2 (cache llena; sin pipelines: la compilacion Metal es lenta y ya se midio en #1) ===";  $V/run_vk.sh $SB bake $SH --cache $W/bake.spvc --no-pipeline | tee $W/bake2.log | grep -v "^\[bake\]   "
echo "=== spirv-val / spirv-dis (CLI) sobre $(ls $W/dump | wc -l) ficheros volcados ==="
ls $W/dump/*.spv | xargs -P 8 -n 50 sh -c 'for f in "$@"; do spirv-val --target-env vulkan1.3 "$f" >/dev/null 2>&1 || echo "FALLA $f"; done' sh > $W/val_cli.txt || true; echo "spirv-val CLI: $(ls $W/dump/*.spv | wc -l) ficheros, fallos: $(wc -l < $W/val_cli.txt)"
ls $W/dump/*.spv | xargs -P 8 -n 50 sh -c 'for f in "$@"; do spirv-dis "$f" 2>/dev/null | grep -q RelaxedPrecision && echo "$f"; done' sh > $W/relaxed_cli.txt || true; echo "spirv-dis | grep RelaxedPrecision: $(wc -l < $W/relaxed_cli.txt) ficheros con RelaxedPrecision (debe ser 0)"
echo "=== pixel ==="; $V/run_vk.sh $SB pixel $SH --png $W/pixel.png
