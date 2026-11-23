#!/bin/bash
# t_factory.sh SALIDA: Der Riese (zombie_cod5_factory). Caja de salida (572 -1553 96): giro del arma (forzada a la Wunderwaffe),
# FX de vista de la tesla, disparo de la tesla; granada frag; ray gun (estela y explosion verde); segunda tirada de la caja.
M=$(dirname "$0")
T="2:dvar zombie_cheat 1;3:dvar zombie_devgui money;4:dvar zombie_devgui power_on;5:dvar player_sustainAmmo 1"
T="$T;13:tpsee 572 -1553 130 110;14:shot;14.5:dvar scr_force_weapon tesla_gun_zm;15:usetn treasure_chest_use;15.4:shot;16:shot;16.6:shot;17.3:shot;18.2:shot"
T="$T;21:usetn treasure_chest_use;23:shot;24:shot;25:fire 300;25.15:shot;25.5:shot"
T="$T;28:tp 572 -1300 96 180 20;29:frag 300;31.5:shot;32:shot;32.3:shot;32.6:shot;33:shot"
T="$T;36:dvar zombie_devgui money;36.5:tpsee 572 -1553 130 110;37:dvar scr_force_weapon ray_gun_zm;37.5:usetn treasure_chest_use;43:usetn treasure_chest_use;45:weap ray_gun_zm"
T="$T;47:tp 572 -1300 96 180 -2;48:fire 120;48.05:shot;48.12:shot;48.25:shot;48.4:shot;50:fire 120;50.08:shot;50.2:shot;50.35:shot"
T="$T;53:tp 572 -1300 96 180 35;54:fire 120;54.1:shot;54.25:shot;54.4:shot;54.7:shot"
MAP=zombie_cod5_factory $M/run.sh "$1" ${SEG:-60} "$T" "${@:2}"
