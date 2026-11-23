#!/bin/bash
# ee.sh SALIDA: huevos de Pascua y trampas de Der Riese con el GSC original
# (corriente, flytrap, escondite, meteoritos + musica, radios, fonografos, trig_ee, trampas warehouse/wuen)
M=$(dirname "$0")
U=56   # alcance de uso: 72 desde el centro del trigger (player_use_mp)
T="3:dvar zombie_devgui open_sesame;4:dvar player_sustainAmmo 1;5:dvar zombie_devgui pack_current_weapon;6:dvar zombie_devgui money"
T="$T;8:tpsee trig_ee_flytrap 250;9:shot;10:fire 300;11:tpl 422 1951 100 580 1834 222;11.5:shot;13:shot;15:shot;17:shot;19:shot;21:shot;23:shot;25:shot;26.5:shot"
T="$T;28:tpsee trig_ee_exp_monkey 400;29:shot;30:fire 300;31.5:shot"
T="$T;33:tpsee trig_ee_perk_bear 400;34:shot;35:fire 300;36.5:shot"
T="$T;38:tpsee trig_ee_bowie_bear 600;39:shot;40:fire 300;41.5:shot"
T="$T;44:tpsee meteor_one $U;44.5:shot;45:use 1500;47:tpsee meteor_two $U;48:use 1500;50:tpsee meteor_three $U;51:use 1500;52:shot;56:shot"
T="$T;58:tpsee radio_one $U;58.5:shot;59:use 1500;61:tpsee radio_three $U;62:use 1500;64:tpsee radio_four $U;65:use 1500;67:tpsee radio_five $U;68:use 1500"
T="$T;70:tpsee phono_one $U;70.5:shot;71:use 1500;73:tpsee phono_two $U;74:use 1500;76:tpsee phono_three $U;77:use 1500"
T="$T;79:tpsee trig_ee $U;79.5:shot;80:use 1500;82:shot;85:shot"
T="$T;87:tpl 532 -1830 110 531 -1760 130;88:use 1500;91:tpsee warehouse_electric_trap $U;92:use 1500;94:shot;97:tpsee wuen_electric_trap $U;98:use 1500;100:shot;103:shot"
$M/run.sh "$1" ${SEG:-106} "$T" "${@:2}"
