#!/bin/bash
# t1.sh SALIDA: Shangri-La, cadena entera con cheat_sq (q2.timed de E2a) y visita con «use» real a las radios 2..9 de Brock
M=$(dirname "$0")
$M/run.sh "$1" zombie_temple ${SEG:-285} "$(cat $M/t1.timed)" "${@:2}"
