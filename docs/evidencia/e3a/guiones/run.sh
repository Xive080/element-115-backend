#!/bin/bash
# run.sh SALIDA SEGUNDOS "GUION" [VAR=val...]: partida dirigida en Ascension (binario e3a) bajo el mutex de capturas
S=${E3A_TMP:-${TMPDIR:-/tmp}/e3a_tmp}; mkdir -p "$S/e3a"
H2=$(cd "$(dirname "$0")/../../../../native/h0/harness2" && pwd)
D=$(mkdir -p "$1" && cd "$1" && pwd); SEG=$2; T=$3; shift 3; rm -f "$D"/*.png "$D"/*.jpg
L=$S/lock_captura
n=0; until mkdir "$L" 2>/dev/null; do sleep 5; n=$((n+1)); [ $n -gt 1440 ] && { echo "lock: tiempo agotado"; exit 99; }; done
echo "e3a $$ $(date)" > "$L/owner"; trap 'rm -rf "$L"' EXIT INT TERM
cd $H2
env P3_GAMEDATA=$(cd ../../gamedata && pwd) H5_MAP=zombie_cosmodrome H18_NOVIDEO=1 P3_TRACE=off V9_CACHE_DIR=$S/e3a/v9cache V9_SHADERCACHE=$S/e3a/v9.spvc V9_MAXTEX=512 V9_MAX_MB=1200 V9_RESMAX_MB=64 V9_VALIDATE=0 \
  H5_GAME=1 H5_PLAY=1 H5_PLAY_SCRIPT=${SCRIPT:-0} H5_VIEW=1 H5_SET="bo1_testclient_god 1" H6A_DEVICE=null P4_OUT="$D/m.png" H5_PLAY_SHOT=0 H5_PLAY_SECONDS=$SEG H15_MEMPROFILE="$D/mem.csv" H5_DEV=1 H5_TIMED="$T" "$@" \
  perl -e "alarm $((SEG*8+300)); exec @ARGV" ../vk/run_vk.sh ${BIN:-$H2/out_vk_e3a_h5/p3} > /dev/null 2> "$D/log.txt"
echo "rc=$?"
