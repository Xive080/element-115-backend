#!/bin/bash
# tc.sh SALIDA: radios del huevo (los 5 egg_radios: el contador da vox_story_1_log_1..5) y los 6 datalogs (zombie_moon_sq_datalogs.gsc):
# el carrete aparece en un sq_datalog al azar (modelo p_glo_data_recorder01_static_reel, sin targetname: "tpsee MODELO"), se coge con USAR
# y se lleva al sq_reel_to_reel (1816 4656 -209); suena vox_story_2_log_N y el siguiente aparece tras su espera (40/28/29/52/37/138 s).
# H6A_LOG sube el tope de lineas "[H6A] play" (400 por defecto) para ver los vox_story_*.
# Radios: fake_use (pies a < 64 u en 3D, mirando, USAR); la de script_noteworthy "window" solo responde mientras siga entero un cristal
# a < 50 u (checkfor_radio_override devuelve true con damage_state 1): no se dispara antes de usarla.
M=$(dirname "$0")
T="2:dvar zombie_cheat 1;3:dvar zombie_devgui money;4:dvar zombie_devgui power_on;5:dvar zombie_devgui open_sesame;7:dvar zombie_devgui give_gasmask"
T="$T;8:tp 14057 -15356 -590 90 0"
t=30
for r in "1208 238.5 -253" "1341 3556 -285" "-897 1751.5 -189" "-132 6565 243" "1576 4697 121"; do
  T="$T;$t:tpsee $r 80;$((t+1)):use 800;$((t+1)).5:shot"; t=$((t+4)); done
for w in 40 28 29 52 37 138; do
  T="$T;$t:tpsee p_glo_data_recorder01_static_reel 48;$t.3:use 800;$((t+1)):shot;$((t+3)):tpsee 1816 4656 -209 50;$((t+3)).3:use 800;$((t+4)):shot"
  t=$((t+5+w)); done
$M/run.sh "$1" ${SEG:-$t} "$T" H6A_LOG=200000 "${@:2}"
