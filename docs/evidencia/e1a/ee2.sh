#!/bin/bash
# ee2.sh SALIDA: lo que falto en f6 (mono, oso de perks, radios 1/4/5, fonografos, trig_ee) con tpsee estricto y alcance 70
M=$(dirname "$0")
U=70
T="3:dvar zombie_devgui open_sesame;4:dvar player_sustainAmmo 1;5:dvar zombie_devgui pack_current_weapon;6:dvar zombie_devgui money"
T="$T;8:tpsee trig_ee_flytrap 250;9:shot;10:fire 300"
T="$T;28:tpsee trig_ee_exp_monkey 600;29:shot;30:fire 300;31.5:shot"
T="$T;33:tpsee trig_ee_perk_bear 600;34:shot;35:fire 300;36.5:shot"
T="$T;38:tpsee radio_one $U;38.5:shot;39:use 1500;41:tpsee radio_four $U;41.5:shot;42:use 1500;44:tpsee radio_five $U;44.5:shot;45:use 1500"
T="$T;47:tpsee phono_one $U;47.5:shot;48:use 1500;50:tpsee phono_two $U;50.5:shot;51:use 1500;53:tpsee phono_three $U;53.5:shot;54:use 1500"
T="$T;56:tpsee trig_ee $U;56.5:shot;57:use 1500;59:shot;62:shot"
$M/run.sh "$1" ${SEG:-64} "$T" "${@:2}"
