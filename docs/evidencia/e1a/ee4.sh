#!/bin/bash
# ee4.sh SALIDA: oso de perks y phono_one (pose alternativa y, si no, usetn)
M=$(dirname "$0")
T="3:dvar zombie_devgui open_sesame;4:dvar player_sustainAmmo 1;5:dvar zombie_devgui pack_current_weapon;6:dvar zombie_devgui money"
T="$T;8:tpsee trig_ee_flytrap 250;9:shot;10:fire 300"
T="$T;28:tpsee 946 -508 72 300;28.5:shot;29:fire 300;30.5:shot;31:fire 300;33:usetn trig_ee_perk_bear;34:shot"
T="$T;36:tpsee 1403 940 100 70;36.5:shot;37:use 1500;40:usetn phono_one;42:shot"
$M/run.sh "$1" ${SEG:-44} "$T" "${@:2}"
