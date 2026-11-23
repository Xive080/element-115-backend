#!/bin/bash
# r2.sh SALIDA: Der Riese, barrido de 48 poses (anillos de 110/200/300 u) disparando al oso de perks tras el flytrap
M=$(dirname "$0")
$M/run.sh "$1" zombie_cod5_factory ${SEG:-92} "$(cat $M/r2.timed)" "${@:2}"
