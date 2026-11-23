#!/bin/bash
# r3.sh SALIDA: Der Riese, prueba final: flytrap, oso de perks a tiros desde (945,-710) (pose del barrido r2), phono_one y trig_ee con «use» real
M=$(dirname "$0")
T="3:dvar zombie_devgui open_sesame;4:dvar player_sustainAmmo 1;5:dvar zombie_devgui pack_current_weapon;6:dvar zombie_devgui money"
T="$T;8:tpsee trig_ee_flytrap 250;9:shot;10:fire 300"
T="$T;27:tpl 945 -710 90 945 -510 80;28:shot;29:fire 200;30.5:shot"
T="$T;34:tpsee phono_one 70;35:shot;35.5:use 1500"
T="$T;39:entpos auto397;40:tpsee trig_ee 70;41:shot;41.5:use 1500;44:entpos auto397;48:entpos auto397;49:shot"
$M/run.sh "$1" zombie_cod5_factory ${SEG:-52} "$T" H5E_SEEMASK=0x280E833 "${@:2}"
