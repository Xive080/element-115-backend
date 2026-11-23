#!/bin/bash
# r4.sh SALIDA: Der Riese, zombify del cliente forzado con H19_FACTORY_ZOMBIFY (el servidor no lo manda: zombify_player=false).
# Capturas mirando al suelo (el FX zombie_grain sale en los pies del jugador): 9 y 14 s con zombify, 19 s sin el
M=$(dirname "$0")
T="3:dvar zombie_devgui open_sesame;4:tpl 945 -710 65 1000 -690 0;6:shot;9:shot;14:shot;19:shot"
$M/run.sh "$1" zombie_cod5_factory ${SEG:-22} "$T" H19_FACTORY_ZOMBIFY=5000,15000 "${@:2}"
