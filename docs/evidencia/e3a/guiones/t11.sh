#!/bin/bash
# t11.sh SALIDA: radios 1-6 en orden y los 3 osos (musica "egg"); donde tpsee no encuentra sitio, varios tpl alrededor con USAR
M=$(dirname "$0")
T="3:dvar zombie_devgui money;4:dvar zombie_devgui power_on;5:dvar zombie_devgui open_sesame"
t=14
ring() { # x y z r zt: 8 intentos alrededor de (x,y) a radio r, cayendo desde zt
  for a in "1 0" "0.7 0.7" "0 1" "-0.7 0.7" "-1 0" "-0.7 -0.7" "0 -1" "0.7 -0.7"; do read cx cy <<< "$a"
    px=$(echo "$1+$4*$cx" | bc); py=$(echo "$2+$4*$cy" | bc)
    T="$T;$t:tpl $px $py $5 $1 $2 $3;$t.4:use 500"; t=$((t+1)); done; }
T="$T;$t:tpsee -1641.5 1736.3 -194.3 60;$t.3:use 1500"; t=$((t+3))
T="$T;$t:tpsee -222.4 -1678.6 -128 60;$t.3:use 1500"; t=$((t+3))
ring 222.6 555 -469.1 45 -430
for r in "742.1 626.5 -382" "826.3 1290.5 422.5" "575.5 -650.6 -145.6"; do T="$T;$t:tpsee $r 60;$t.3:use 1500"; t=$((t+3)); done
T="$T;$((t-1)):shot"
ring 675.2 -1913.3 -143 35 -143
ring 1368.1 920.6 462 35 462
ring 250.7 603.8 -261 35 -261
T="$T;$((t+3)):shot;$((t+8)):shot"; t=$((t+10))
$M/run.sh "$1" ${SEG:-$t} "$T" "${@:2}"
