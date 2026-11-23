#!/bin/bash
# run.sh SALIDA MAPA SEGUNDOS "GUION" [VAR=val...]: partida dirigida (H5_TIMED) con el binario out_vk_${F1BIN:-f1rt}_h5.
# GPULOCK=<directorio>: candado de GPU opcional (mkdir atomico) para no solapar con otras pruebas.
E=$(cd "$(dirname "$0")" && pwd); H2=$(cd "$E/../../../native/h0/harness2" && pwd)
D=$(mkdir -p "$1" && cd "$1" && pwd); MAP=$2; SEG=$3; T=$4; shift 4; rm -f "$D"/*.png "$D"/*.jpg
if [ -n "$GPULOCK" ]; then until mkdir "$GPULOCK" 2>/dev/null; do sleep 5; done; trap 'rm -rf "$GPULOCK"' EXIT INT TERM; fi
cd "$H2"
env P3_GAMEDATA=$(cd ../../gamedata && pwd) H5_MAP=$MAP H18_NOVIDEO=1 P3_TRACE=off V9_CACHE_DIR=$D/v9cache V9_SHADERCACHE=$D/v9.spvc V9_MAXTEX=512 V9_MAX_MB=1200 V9_RESMAX_MB=64 V9_VALIDATE=0 \
  H5_GAME=1 H5_PLAY=1 H5_PLAY_SCRIPT=0 H5_VIEW=1 H5_SET="bo1_testclient_god 1" H6A_DEVICE=null H6A_LOG=30000 P4_OUT="$D/m.png" H5_PLAY_SHOT=0 H5_PLAY_SECONDS=$SEG H15_MEMPROFILE="$D/mem.csv" H5_DEV=1 H5_TIMED="$T" "$@" \
  perl -e "alarm $((SEG*8+300)); exec @ARGV" ../vk/run_vk.sh "$H2/out_vk_${F1BIN:-f1rt}_h5/p3" > /dev/null 2> "$D/log.txt"
echo "rc=$?"
