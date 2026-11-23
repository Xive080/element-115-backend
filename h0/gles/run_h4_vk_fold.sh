#!/bin/bash
# H4: mapa 3D en el Fold (harness p3, backend Vulkan). Uso: gles/run_h4_fold.sh [--no-build]  Env: P4_MAP (zombie_pentagon), H4_* (ver world_h4.cpp)
cd "$(dirname "$0")"; G=$PWD; H=$G/..; ADB="adb -s ${FOLD:-<serie-adb>}"; D=/data/local/tmp/p4vk; OUT=$G/out_fold; mkdir -p $OUT
[ "$1" = --no-build ] || (cd $H && TARGET=ndk BACKEND=vk ./harness2/build.sh | tail -3) || exit 1
$ADB shell mkdir -p /data/local/tmp/p4/gamedata
if [ "$($ADB shell "ls /data/local/tmp/p4/gamedata/zone/Common 2>/dev/null | grep -c zombie_pentagon.ff" | tr -d '\r')" -lt 1 ]; then $ADB push $H/../gamedata/zone $H/../gamedata/main /data/local/tmp/p4/gamedata/ >/dev/null || exit 1; fi
$ADB push $H/harness2/out_ndk_vk/p3 $D/p3 >/dev/null
[ -n "$PKG" ] && { $ADB push "$PKG" $D/tex.pkg >/dev/null || exit 1; TP="V9_TEXPKG=$D/tex.pkg"; }
ENVS="MG_RSS_MAX_MB=${MG_RSS_MAX_MB:-1500} $TP V9_VALIDATE=0 V9_MAXTEX=${MAXTEX:-512} V9_MAX_MB=${VKMAX:-400} V9_RESMAX_MB=64 P3_GAMEDATA=/data/local/tmp/p4/gamedata P3_TRACE=off P4_OUT=$D/h4.png P4_MAP=${P4_MAP:-zombie_pentagon} $H4ENV"
$ADB shell "cd $D && rm -f h4*.png && chmod +x p3 && $PRE read u0 x < /proc/uptime; u0=\${u0/./}; $ENVS timeout 400 ./p3 > out.txt 2> err.txt; e=\$?; read u1 x < /proc/uptime; u1=\${u1/./}; echo exit=\$e wall_ms=\$(( (u1-u0)*10 ))"
$ADB pull $D/out.txt $OUT/h4_out.txt >/dev/null; $ADB pull $D/err.txt $OUT/h4_err.txt >/dev/null
grep -E "^\[H4\]|^   |STUB|ASSERT|SIGNAL|signal|abort" $OUT/h4_err.txt $OUT/h4_out.txt | tail -${TAILN:-25}
for f in $($ADB shell "ls $D/h4*.png 2>/dev/null" | tr -d '\r'); do $ADB pull $f $OUT/ >/dev/null && echo "PNG: $OUT/$(basename $f)"; done
