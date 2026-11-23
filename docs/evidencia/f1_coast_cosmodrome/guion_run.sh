#!/bin/bash
# run.sh SALIDA SEGUNDOS "GUION" [VAR=val...]: partida dirigida (MAP=zombie_coast por defecto) con el binario f1cc, bajo gpu.lock
S=${S:-${TMPDIR:-/tmp}}   # carpeta temporal (candado gpu.lock y caches)
H2=${H2:-$(cd "$(dirname "$0")/../../../native/h0/harness2" && pwd)}   # arnes, relativo a este guion
D=$1; SEG=$2; T=$3; shift 3; mkdir -p "$D" $S/f1cc_v9cache; rm -f "$D"/*.png "$D"/*.jpg
L=$S/gpu.lock
until mkdir $L 2>/dev/null; do sleep 5; done
echo "f1cc $$ $(date)" > $L/owner; trap 'rm -rf $L' EXIT INT TERM
cd $H2
env P3_GAMEDATA=$(cd ../../gamedata && pwd) H5_MAP=${MAP:-zombie_coast} H18_NOVIDEO=1 P3_TRACE=off V9_CACHE_DIR=$S/f1cc_v9cache V9_SHADERCACHE=$S/f1cc_v9.spvc V9_MAXTEX=512 V9_MAX_MB=1200 V9_RESMAX_MB=64 V9_VALIDATE=0 \
  H5_GAME=1 H5_PLAY=1 H5_PLAY_SCRIPT=${SCRIPT:-0} H5_VIEW=1 H5_SET="${SET:-bo1_testclient_god 1}" H6A_DEVICE=null P4_OUT="$D/m.png" H5_PLAY_SHOT=0 H5_PLAY_SECONDS=$SEG H15_MEMPROFILE="$D/mem.csv" H5_DEV=1 H6A_LOG=30000 H5_TIMED="$T" "$@" \
  perl -e "alarm $((SEG*8+300)); exec @ARGV" ../vk/run_vk.sh ${BIN:-$H2/out_vk_h5/p3} > /dev/null 2> "$D/log.txt"
echo "rc=$?"
