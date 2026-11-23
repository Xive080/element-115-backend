#!/bin/bash
# t14.sh SALIDA: cadena principal de Ascension en solitario (pasos 1-6 y "sia"), version corregida de t4:
#  zombie_cheat 1 (apaga player_too_many_weapons_monitor, que quitaba armas y puntos), botones con 0,12 s,
#  letras del lander cogidas en el aire (trigger_radius r200 h150 en la letra) y combinacion de armas con la caja forzada.
M=$(dirname "$0")
T="2:dvar zombie_cheat 1;3:dvar zombie_devgui money;4:dvar zombie_devgui power_on;5:dvar zombie_devgui open_sesame;7:dvar player_sustainAmmo 1;13:dvar zombie_devgui give_black_hole_bomb"
# paso 1: agujero negro sobre el generador; paso 2: terminal
T="$T;14:tpl -1480 2686 -150 -1560 2686 -300;15:tact 300;18:shot;24:shot"
T="$T;26:tpl 611 -1340 -100 611.7 -1297.6 -121;27:use 1500;29:shot"
# ventaja comprada (perk_bought) y ronda de monos
t=31; for o in "0 -50" "50 0" "-50 0" "0 50"; do read a b <<< "$o"; T="$T;$t:tpl $(( -184 + $a )) $(( 830 + $b )) -459 -184 830 -480;$t.5:use 1200"; t=$((t+3)); done
T="$T;44:dvar zombie_devgui monkey_round"
# paso 3: 4 botones en 0,36 s (USAR mantenido), tres intentos
for s in 69 74 79; do
  T="$T;$s:use 900;$s:tpl -2385 2279 0 -2407 2279 -20;$s.12:tpl 936 923 430 958 923 414;$s.24:tpl 540 -78 -70 540 -56 -89;$s.36:tpl -307 748 -220 -329 748 -240"; done
T="$T;70:shot"
# paso 4: placa de presion 120 s
T="$T;85:tpl 1378 381 -300 1775 373 -265;88:shot;150:shot;200:shot;207:shot"
# paso 5: L (5->4), U (4->5), N (5->3), A (3->4): llamar desde la estacion de destino y tocar la letra en el aire
t=212
for leg in "237 -2156 -24|-285 -1164 940" "-817 216 -434|-282 -1160 940" "1585 1421 386|600 600 785" "237 -2156 -24|610 -570 830"; do
  IFS='|' read box let <<< "$leg"; read bx by bz <<< "$box"
  T="$T;$t:tpl $(echo "$bx+30" | bc) $by $(echo "$bz+40" | bc) $bx $by $bz;$t.05:usetn zip_call_box"
  for d in 4 5 6 7 8 9 10 11 12 13 14 15 16; do T="$T;$((t+d)):tp $let 0 0;$((t+d)).5:tp $let 0 0"; done
  T="$T;$((t+7)).2:shot"; t=$((t+45)); done
# paso 6: thundergun y ray gun de la caja (forzadas) y mejoradas con el devgui; agujero negro y muneca junto al punto focal
T="$T;$t:dvar zombie_devgui specialty_additionalprimaryweapon;$((t+1)):dvar zombie_devgui money;$((t+1)).5:dvar scr_force_weapon thundergun_zm;$((t+2)):tpl -468 1420 290 -468 1477 253;$((t+3)):usetn treasure_chest_use;$((t+9)):usetn treasure_chest_use;$((t+11)):dvar zombie_devgui pack_current_weapon"
t=$((t+14))
T="$T;$t:dvar zombie_devgui money;$t.5:dvar scr_force_weapon ray_gun_zm;$((t+1)):usetn treasure_chest_use;$((t+6)):weap thundergun_zm;$((t+7)):usetn treasure_chest_use;$((t+9)):dvar zombie_devgui pack_current_weapon;$((t+11)):shot"
t=$((t+14))
# combinacion (se puede repetir con otro Gersh): el cambio de arma tarda ~1,5 s y el Gersh dura ~8 s desde que se abre (~3,3 s tras pulsar)
# intento A: thundergun mejorada ya en la mano, Gersh y muneca desde encima del punto, thundergun a 200 u, ray gun al final
combo() { local t=$1 p=$2 q=$3
  T="$T;$t:dvar zombie_devgui give_black_hole_bomb;$t.5:weap $p;$((t+1)):tp -20 -1400 -150 90 80;$((t+2)):tact 300;$((t+4)).6:dvar zombie_devgui give_dolls;$((t+5)):tact 300"
  T="$T;$((t+7)).5:tpl 180 -1336 -120 -31 -1336 -150;$((t+8)).5:fire 300;$((t+8)).7:shot;$((t+9)).6:fire 300;$((t+10)):weap $q;$((t+11)).4:fire 400;$((t+12)).3:fire 400;$((t+12)).6:shot"; }
combo $t thundergun_upgraded_zm ray_gun_upgraded_zm
combo $((t+20)) ray_gun_upgraded_zm thundergun_upgraded_zm
combo $((t+40)) thundergun_upgraded_zm ray_gun_upgraded_zm
t=$((t+40))
for d in 13 15 18 22 30 40 50; do T="$T;$((t+d)):shot"; done
t=$((t+60))
$M/run.sh "$1" ${SEG:-$t} "$T" "${@:2}"
