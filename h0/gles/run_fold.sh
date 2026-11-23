#!/bin/bash
# P4: compila (NDK), sube al Fold, ejecuta el marco con el backend GLES real (EGL pbuffer), recoge el PNG y comprueba pixeles.
# Uso: gles/run_fold.sh [--no-build] [--trace]   (--trace: P3_BACKEND=trace, solo traza, sin GL; no produce PNG)
cd "$(dirname "$0")"; G=$PWD; H=$G/..; ADB="adb -s ${FOLD:-<serie-adb>}"; D=/data/local/tmp/p4; OUT=$G/out_fold; mkdir -p $OUT
[ "$1" = --no-build ] || (cd $H && TARGET=ndk ./harness2/build.sh) || exit 1
$ADB shell mkdir -p $D/gamedata
# gamedata: solo si falta (zone + main); ver README del P4 para subirlo a mano
if [ "$($ADB shell "ls $D/gamedata/zone/Common 2>/dev/null | wc -l" | tr -d '\r')" -lt 4 ]; then $ADB push $H/../gamedata/zone $H/../gamedata/main $D/gamedata/ >/dev/null || exit 1; fi
$ADB push $H/harness2/out_ndk/p3 $D/p3 >/dev/null
ENVS="P3_GAMEDATA=$D/gamedata P3_TRACE=$D/trace.log P4_OUT=$D/frame.png P4_LOGVERTS=1"
[ "$1" = --trace ] && ENVS="$ENVS P3_BACKEND=trace"
$ADB shell "cd $D && rm -f frame.png && chmod +x p3 && $ENVS timeout 300 ./p3 > out.txt 2> err.txt; echo exit=\$?"
$ADB pull $D/out.txt $OUT/out.txt >/dev/null; $ADB pull $D/err.txt $OUT/err.txt >/dev/null; $ADB pull $D/trace.log $OUT/trace.log >/dev/null
grep -E "^\[gles\]|^\[P4\]|\[P3\]" $OUT/err.txt $OUT/out.txt | tail -25
$ADB pull $D/frame.png $OUT/frame.png >/dev/null 2>&1 || { echo "NO hay PNG (ver $OUT/err.txt)"; exit 2; }
echo "PNG: $OUT/frame.png"; python3 -I $G/check_png.py $OUT/frame.png
