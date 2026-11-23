#!/bin/bash
# caja.sh SALIDA: la caja se mueve (osito) y ronda de perros, con el GSC original
M=$(dirname "$0")
T="3:dvar zombie_devgui money;4:dvar zombie_devgui chest_move;5:tpl 572 -1490 96 572 -1553 96;6:shot;7:use 1500;9:shot;11:shot;13:shot;15:shot;17:shot;19:shot;22:shot;25:shot"
T="$T;28:dvar zombie_devgui dog_round_skip;45:shot;50:shot;55:shot;60:shot;65:shot"
$M/run.sh "$1" ${SEG:-68} "$T" "${@:2}"
