#!/bin/bash
# F15: barrido de camaras (F15_SWEEP) con captura sincronizada por las lineas [F15V] del log.
cd "$(dirname "$0")"; T=$1; SEC=$2; ENVS=$3; L=out_fold/log_$T.txt; D=out_fold/sw_$T; mkdir -p $D
( ./run_env.sh $T $SEC 9999 "$ENVS" > out_fold/run_$T.txt 2>&1 ) &
sleep 3; n=0
while kill -0 $! 2>/dev/null; do
  c=$(grep -ac "\[F15V\]" $L 2>/dev/null); c=${c:-0}
  if [ "$c" -gt "$n" ]; then n=$c; k=$(grep -a "\[F15V\]" $L | tail -1 | sed -n 's/.*vista \([0-9]*\)\/.*/\1/p'); sleep 1.1
    adb -s $FOLD exec-out screencap -p -d ${SHOTD:-4619827677550801153} > $D/v$(printf %03d $k).png; fi
  sleep 0.2
done
cat out_fold/run_$T.txt | tail -3
