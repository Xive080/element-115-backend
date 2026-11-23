#!/bin/bash
# t10.sh SALIDA: paso 3 (botones sincronizados) aislado: un boton solo, y los 4 con teletransportes cada 0,15 / 0,12 s
M=$(dirname "$0")
T="3:dvar zombie_devgui money;4:dvar zombie_devgui power_on;5:dvar zombie_devgui open_sesame;13:dvar zombie_devgui give_black_hole_bomb"
T="$T;14:tpl -1480 2686 -150 -1560 2686 -300;15:tact 300;24:tpl 611 -1340 -100 611.7 -1297.6 -121;25:use 1500"
t=28; for o in "0 -50" "50 0" "-50 0" "0 50"; do read a b <<< "$o"; T="$T;$t:tpl $(( -184 + $a )) $(( 830 + $b )) -459 -184 830 -480;$t.5:use 1200"; t=$((t+3)); done
T="$T;41:dvar zombie_devgui monkey_round"
T="$T;60:tpl -2385 2279 0 -2407 2279 -20;60.5:use 1000;61.5:shot"
T="$T;66:use 900;66:tpl -2385 2279 0 -2407 2279 -20;66.15:tpl 936 923 430 958 923 414;66.3:tpl 540 -78 -70 540 -56 -89;66.45:tpl -307 748 -220 -329 748 -240;66.6:shot"
T="$T;71:use 900;71:tpl -2385 2279 0 -2407 2279 -20;71.12:tpl 936 923 430 958 923 414;71.24:tpl 540 -78 -70 540 -56 -89;71.36:tpl -307 748 -220 -329 748 -240"
T="$T;76:use 900;76:tpl -2385 2279 0 -2407 2279 -20;76.2:tpl 936 923 430 958 923 414;76.4:tpl 540 -70 -60 540 -56 -89;76.6:tpl -307 748 -220 -329 748 -240;77:shot"
$M/run.sh "$1" ${SEG:-82} "$T" "${@:2}"
