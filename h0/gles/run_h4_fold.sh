#!/bin/bash
# H4: mapa 3D en el Fold (harness p3, backend GLES). Uso: gles/run_h4_fold.sh [--no-build]  Env: P4_MAP (zombie_pentagon), H4_* (ver world_h4.cpp)
cd "$(dirname "$0")"; G=$PWD; H=$G/..; ADB="adb -s ${FOLD:-<serie-adb>}"; D=/data/local/tmp/p4; OUT=$G/out_fold; mkdir -p $OUT
[ "$1" = --no-build ] || (cd $H && TARGET=ndk ./harness2/build.sh | tail -3) || exit 1
$ADB shell mkdir -p $D/gamedata
if [ "$($ADB shell "ls $D/gamedata/zone/Common 2>/dev/null | grep -c zombie_pentagon.ff" | tr -d '\r')" -lt 1 ]; then $ADB push $H/../gamedata/zone $H/../gamedata/main $D/gamedata/ >/dev/null || exit 1; fi
$ADB push $H/harness2/out_ndk/p3 $D/p3 >/dev/null
ENVS="MG_RSS_MAX_MB=${MG_RSS_MAX_MB:-1500} G9_GLMAX_MB=${GLMAX:-300} G9_RESMAX_MB=64 P3_GAMEDATA=$D/gamedata P3_TRACE=off P4_OUT=$D/h4.png P4_MAP=${P4_MAP:-zombie_pentagon} $H4ENV"
$ADB shell "cd $D && rm -f h4*.png && chmod +x p3 && $ENVS timeout 400 ./p3 > out.txt 2> err.txt; echo exit=\$?"
$ADB pull $D/out.txt $OUT/h4_out.txt >/dev/null; $ADB pull $D/err.txt $OUT/h4_err.txt >/dev/null
grep -E "^\[H4\]|^   |STUB|ASSERT|SIGNAL|signal|abort" $OUT/h4_err.txt $OUT/h4_out.txt | tail -${TAILN:-25}
for f in $($ADB shell "ls $D/h4*.png 2>/dev/null" | tr -d '\r'); do $ADB pull $f $OUT/ >/dev/null && echo "PNG: $OUT/$(basename $f)"; done
