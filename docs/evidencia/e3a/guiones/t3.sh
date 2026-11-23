#!/bin/bash
# t3.sh SALIDA: radios 1-6, osos (musica egg), munecas 0-3, huevo paso 1 (agujero negro sobre el generador) y paso 2 (terminal),
# agujero negro entre zombis (efectos y vision). Todo despues de la intro (antes de 12,3 s el jugador esta bloqueado).
M=$(dirname "$0")
T="3:dvar zombie_devgui money;4:dvar zombie_devgui power_on;5:dvar zombie_devgui open_sesame;13:dvar zombie_devgui give_black_hole_bomb"
t=14
for r in "-1641.5 1736.3 -194.3" "-222.4 -1678.6 -128" "222.6 555 -469.1" "742.1 626.5 -382" "826.3 1290.5 422.5" "575.5 -650.6 -145.6"; do
  T="$T;$t:tpsee $r 60;$t.3:use 1500"; t=$((t+3)); done
T="$T;$((t-2)):shot"
for b in "675.2 -1913.3 -143" "1368.1 920.6 462" "250.7 603.8 -261"; do
  T="$T;$t:tpsee $b 40;$t.3:use 1500"; t=$((t+3)); done
T="$T;$((t+3)):shot;$((t+8)):shot"; t=$((t+10))
for d in 0 1 2 3; do T="$T;$t:tpsee doll_egg_$d 50;$t.3:use 1500"; t=$((t+4)); done
T="$T;$t:tpl -1480 2686 -150 -1560 2686 -300;$((t+1)):shot;$((t+2)):tact 300;$((t+3)):shot;$((t+4)):shot;$((t+6)):shot;$((t+8)):shot;$((t+10)):shot"; t=$((t+14))
T="$T;$t:tpl 611 -1340 -100 611.7 -1297.6 -121;$((t+1)):shot;$((t+2)):use 1500;$((t+4)):shot"; t=$((t+8))
T="$T;$t:dvar zombie_devgui give_black_hole_bomb;$((t+1)):tpl -300 300 -420 -160 365 -470;$((t+2)):tact 300;$((t+3)):shot;$((t+5)):shot;$((t+7)):shot;$((t+9)):shot;$((t+12)):shot"; t=$((t+16))
$M/run.sh "$1" ${SEG:-$t} "$T" "${@:2}"
