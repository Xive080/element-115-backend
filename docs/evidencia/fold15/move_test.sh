#!/bin/bash
# F15: prueba de movimiento. Lanza la app (run_env.sh) y, a los 14 s, arrastra el joystick izquierdo hacia delante 3 s con
# adb input motionevent, comprobando antes el foco. Lee la superficie del log para las coordenadas. Nunca toca bordes.
cd "$(dirname "$0")"; T=${1:-f15_move}; A="adb -s $FOLD"
( ./run_env.sh $T 40 30 "${2:-}" > out_fold/run_$T.txt 2>&1 ) &
sleep 16
L=out_fold/log_$T.txt
sz=$(grep -a "superficie [0-9]*x[0-9]*" $L | tail -1 | sed -n 's/.*superficie \([0-9]*\)x\([0-9]*\).*/\1 \2/p'); W=${sz% *}; H=${sz#* }
echo "superficie $W x $H"
foc=$($A shell dumpsys window | grep mCurrentFocus); echo "$foc"; echo "$foc" | grep -q app.bo1native || { echo "SIN FOCO: no toco"; wait; exit 1; }
x=$((W/4)); y=$((H*6/10)); echo "toque $x,$y -> arrastre hacia arriba 160 px"
echo "t_toque $(date +%T)"
$A shell "input motionevent DOWN $x $y; for i in 1 2 3 4 5 6 7 8; do input motionevent MOVE $x $((y-20*i)); done; sleep 3; input motionevent UP $x $((y-160))"
echo "t_suelta $(date +%T)"
wait
grep -aE "\[H5D\] t=.*jugador \(" $L | tail -14 | cut -c1-200
