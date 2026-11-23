#!/bin/bash
# t2.sh SALIDA: Shangri-La, dia frente a eclipse con la misma pose (SetSunlight + r_lightTweakSunLight + r_skyTransition)
M=$(dirname "$0")
P="tpl -9.6 -500 40 -9.6 -959.5 300"
T="3:dvar zombie_devgui power_on;4:dvar zombie_devgui open_sesame;4.5:$P;5.5:shot"
T="$T;6:tp -124.8 -715 40 90;6.3:use 400;7:tp 123.5 -895 40 270;7.3:use 400;8:tp 124.5 -715 40 90;8.3:use 400;9:tp -125 -895 40 270;9.3:use 400"
T="$T;10.5:$P;17:shot;21:shot"
$M/run.sh "$1" zombie_temple ${SEG:-23} "$T" "${@:2}"
