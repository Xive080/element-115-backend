#!/bin/bash
# t_cosmo.sh SALIDA: Ascension (zombie_cosmodrome). Caja de salida (-468 1477 253): giro con la Thundergun forzada, FX de vista
# (celdas y vapor) y disparo; granada frag; segunda tirada con la ballesta explosiva (luz intermitente del virote) y su explosion.
M=$(dirname "$0")
T="2:dvar zombie_cheat 1;3:dvar zombie_devgui money;4:dvar zombie_devgui power_on;5:dvar player_sustainAmmo 1"
T="$T;12:tpl -468 1545 290 -468 1477 253;13:shot;13.5:dvar scr_force_weapon thundergun_zm;14:usetn treasure_chest_use;14.4:shot;15:shot;15.6:shot;16.4:shot"
T="$T;20:usetn treasure_chest_use;22:shot;23:shot;24:fire 200;24.1:shot;24.3:shot;25:shot;27:shot"
T="$T;29:tpl -468 1420 290 -468 1700 260;30:frag 300;32.5:shot;33:shot;33.3:shot;33.6:shot"
T="$T;36:dvar zombie_devgui money;36.5:tpl -468 1545 290 -468 1477 253;37:dvar scr_force_weapon crossbow_explosive_zm;37.5:usetn treasure_chest_use;43:usetn treasure_chest_use;45:weap crossbow_explosive_zm"
T="$T;47:tpl -468 1420 290 -468 1800 250;48:fire 120;48.3:shot;48.8:shot;49.5:shot;50.5:shot;51.5:shot;52.5:shot;53.5:shot"
MAP=zombie_cosmodrome $M/run.sh "$1" ${SEG:-58} "$T" "${@:2}"
