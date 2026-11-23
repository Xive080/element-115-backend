#!/bin/bash
# t3.sh SALIDA: Shangri-La, cadena con cheat_sq (radios 2-8 con «use» real y un segundo intento 3,5 s despues por si la radio aun no habia salido), recompensa, las 4 placas del PaP (10 s cada una), espera al flush y radio 9
M=$(dirname "$0")
$M/run.sh "$1" zombie_temple ${SEG:-340} "$(cat $M/t3.timed)" "${@:2}"
