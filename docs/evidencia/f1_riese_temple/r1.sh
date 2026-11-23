#!/bin/bash
# r1.sh SALIDA: Der Riese, oso de perks (vista de bala), phono_one y trig_ee (vista de uso) con entpos del brush auto397
M=$(dirname "$0")
T="3:dvar zombie_devgui open_sesame;4:dvar player_sustainAmmo 1;5:dvar zombie_devgui pack_current_weapon;6:dvar zombie_devgui money"
T="$T;8:tpsee trig_ee_flytrap 250;9:shot;10:fire 300"
T="$T;27:tpsee trig_ee_perk_bear 600;28:shot;29:fire 300;30.5:shot;31:fire 300;32.5:shot"
T="$T;34:tpsee phono_one 70;35:shot;35.5:use 1500"
T="$T;39:entpos auto397;40:tpsee trig_ee 70;41:shot;41.5:use 1500;44:entpos auto397;48:entpos auto397;49:shot"
$M/run.sh "$1" zombie_cod5_factory ${SEG:-52} "$T" "${@:2}"
