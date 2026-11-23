#!/bin/bash
# kr.sh OUTDIR SECONDS [VAR=val ...]: partida dirigida en Shangri-La, binario e2a, bajo el mutex de capturas
E=$(cd "$(dirname "$0")" && pwd); H2=$(cd "$E/../../../native/h0/harness2" && pwd)   # CONLOCK: cerrojo de capturas propio (opcional)
D=$1; SEG=$2; shift 2; mkdir -p "$D"; rm -f "$D"/*.png
cd $H2
${CONLOCK:-} env P3_GAMEDATA=$(cd ../../gamedata && pwd) H5_MAP=zombie_temple H18_NOVIDEO=1 P3_TRACE=off V9_CACHE_DIR=$D/v9cache V9_SHADERCACHE=$D/v9.spvc V9_MAXTEX=512 V9_MAX_MB=1200 V9_RESMAX_MB=64 V9_VALIDATE=0 \
  H5_GAME=1 H5_PLAY=1 H5_PLAY_SCRIPT=${SCRIPT:-0} H5_VIEW=1 H5_SET="bo1_testclient_god 1" H6A_DEVICE=null H6A_LOG=30000 P4_OUT="$D/m.png" H5_PLAY_SHOT=0 H5_PLAY_SECONDS=$SEG H15_MEMPROFILE="$D/mem.csv" "$@" \
  perl -e "alarm $((SEG*8+300)); exec @ARGV" ../vk/run_vk.sh $H2/out_vk_e2a_h5/p3 > /dev/null 2> "$D/log.txt"
echo "rc=$?"
