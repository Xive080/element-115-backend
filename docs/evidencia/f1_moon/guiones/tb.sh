#!/bin/bash
# tb.sh SALIDA: Wave Gun en modo microondas, astronauta, quads y Nova 6. Piloto (SCRIPT=2) para que mate y avancen las rondas.
#  - Wave Gun: caja forzada (scr_force_weapon microwavegundw_zm) en la luna; "weap microwavegun_zm" = cambio al arma alternativa
#    (altWeaponIndex, lo que hace la tecla de modo/accesorio); "ads" para ver que apuntar con las pistolas no cambia de modo.
#  - Astronauta: astro_zombie_manager solo en la luna, a partir de next_astro_round (1 + 0..2) y cuando quedan por salir menos de
#    zombies_left_before_astro_spawn; round_next (devgui original) adelanta rondas.
#  - Quads: sus spawners (quad_zombie_spawner) solo estan en enter_forest_east_zone y generator_exit_east_zone: el jugador se queda alli.
M=$(dirname "$0")
T="2:dvar zombie_cheat 1;3:dvar zombie_devgui money;4:dvar zombie_devgui power_on;5:dvar zombie_devgui open_sesame;7:dvar zombie_devgui give_gasmask;8:dvar player_sustainAmmo 1"
T="$T;9:tp 14057 -15356 -590 90 0"
T="$T;30:dvar zombie_devgui money;31:dvar scr_force_weapon microwavegundw_zm;32:usetn treasure_chest_use;38:usetn treasure_chest_use;40:shot"
T="$T;42:weap microwavegun_zm;45:shot;46:fire 400;46.3:shot;48:ads 1500;48.6:shot"
t=52
for r in 1 2 3 4 5; do
  T="$T;$t:tpl 1507 3977 -150 2042 4900 -121;$((t+1)):dvar zombie_devgui round_next"
  for d in 6 12 18 24 30 36; do T="$T;$((t+d)):tpl 1600 4300 -150 2042 4900 -121;$((t+d)).5:shot"; done
  t=$((t+40)); done
$M/run.sh "$1" ${SEG:-$t} "$T" H19_MOON_DIAG=5000 "${@:2}"
