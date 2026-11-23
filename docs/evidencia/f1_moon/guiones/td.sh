#!/bin/bash
# td.sh SALIDA [VAR=val]: la Tierra (p_zom_moon_earth, CSC do_show_earth) vista desde fuera del biodomo y desde dentro.
# Con H19_MOON_SKYDIAG=1 se listan su material, texturas y tecnicas; con H7C_FOG=0 se ve sin la niebla (comparacion).
M=$(dirname "$0")
E="-22060 -121800 34463"
T="2:dvar zombie_cheat 1;4:dvar zombie_devgui power_on;6:dvar zombie_devgui give_gasmask;8:tp 14057 -15356 -590 90 0"
T="$T;32:tpl -4842 7000 300 $E;34:shot;36:tpl -1200 7600 400 $E;38:shot;40:tpl 54 21 300 $E;42:shot"
$M/run.sh "$1" ${SEG:-46} "$T" H19_MOON_SKYDIAG=1 "${@:2}"
