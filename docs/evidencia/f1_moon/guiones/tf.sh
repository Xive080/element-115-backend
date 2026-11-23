#!/bin/bash
# tf.sh SALIDA: gas Nova 6 de los quads. El quad solo explota al morir en gravedad normal (override_quad_explosion: en baja gravedad
# no hay gas); sus spawners estan en enter_forest_east_zone (dentro del biodomo, con aire y gravedad normal mientras no haya brecha)
# y generator_exit_east_zone. El jugador se queda en el bosque del biodomo y el piloto (SCRIPT=2) mata; round_next adelanta rondas.
M=$(dirname "$0")
T="2:dvar zombie_cheat 1;3:dvar zombie_devgui money;4:dvar zombie_devgui power_on;5:dvar zombie_devgui open_sesame;8:dvar player_sustainAmmo 1;14:dvar zombie_devgui give_gasmask"
T="$T;9:tp 14057 -15356 -590 90 0"
t=34
for r in 1 2 3 4 5; do
  T="$T;$t:tpl 1918 5616 200 2068 5638 137;$((t+1)):dvar zombie_devgui round_next"
  for d in 8 16 24 32; do T="$T;$((t+d)):tpl 1918 5616 200 2068 5638 137;$((t+d)).5:shot"; done
  t=$((t+36)); done
$M/run.sh "$1" ${SEG:-$t} "$T" H19_MOON_DIAG=5000 H6A_LOG=200000 "${@:2}"
