#!/bin/bash
# F15: run_env.sh ETIQUETA SEGUNDOS SHOT "VAR=v;VAR2=v2"  -> escribe f15env.txt (con V9_UPLOAD_MB_S=400) y lanza run_h5_fold.sh 0
cd "$(dirname "$0")"; T=$1; SEC=$2; SH=$3; ENVS=$4; F=f15env_$T.txt
echo "V9_UPLOAD_MB_S=400" > $F; echo "$ENVS" | tr ';' '\n' | grep . >> $F
adb -s $FOLD push $F /sdcard/Android/data/app.bo1native/files/f15env.txt >/dev/null || exit 2
SHOT=$SH SHOTEVERY=${SHOTEVERY:-100} SHOTD=${SHOTD:-4619827677550801153} ./run_h5_fold.sh 0 $SEC $T 2>&1 | grep -aE "fps=|SIGNAL|MATADO|terminada|no arranco|ADB" | tail -4
