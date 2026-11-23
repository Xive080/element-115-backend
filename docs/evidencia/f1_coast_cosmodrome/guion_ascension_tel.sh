#!/bin/bash
# tel.sh SALIDA [SEG] [VAR=val]: Ascension, telefonos rojos: acude a los 3 egg_phone_N cuando suena su looper; "sia" inyectado (H7E_NOTIFY) para el snapshot
M=$(dirname "$0")
T="3:dvar zombie_devgui open_sesame;13:acude -490.5 -289.5 -440 -193 1471.5 73 -2269.5 2368.5 -28"
MAP=zombie_cosmodrome $M/guion_run.sh "$1" ${2:-960} "$T" H7E_NOTIFY=20000:sia "${@:3}"
