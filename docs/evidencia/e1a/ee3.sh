#!/bin/bash
# ee3.sh SALIDA: mono, oso de perks, radio_one, radio_four, phono_one y trig_ee (tpsee con 3 pasadas)
M=$(dirname "$0")
T="3:dvar zombie_devgui open_sesame;4:dvar player_sustainAmmo 1;5:dvar zombie_devgui pack_current_weapon;6:dvar zombie_devgui money"
T="$T;8:tpsee trig_ee_flytrap 250;9:shot;10:fire 300"
T="$T;28:tpsee trig_ee_exp_monkey 600;29:shot;30:fire 300;31.5:shot"
T="$T;33:tpsee trig_ee_perk_bear 600;34:shot;35:fire 300;36.5:shot"
T="$T;38:tpsee radio_one 70;38.5:shot;39:use 1500;41:tpsee radio_four 70;41.5:shot;42:use 1500"
T="$T;44:tpsee phono_one 70;44.5:shot;45:use 1500;47:tpsee trig_ee 70;47.5:shot;48:use 1500;50:shot;53:shot"
$M/run.sh "$1" ${SEG:-55} "$T" "${@:2}"
