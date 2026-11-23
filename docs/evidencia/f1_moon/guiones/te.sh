#!/bin/bash
# te.sh SALIDA: Wave Gun, modo microondas. Caja forzada a microwavegundw_zm; "weap microwavegun_zm" pide su arma alternativa
# (altWeaponIndex, la tecla de modo); el log dice si la alternativa esta en heldWeapons y el estado del arma. Disparo y capturas.
# Al principio, el hacker del devgui y "weap equip_hacker_zm" (comprobacion de que el equipo entra en la mano). El devgui se pide a 15 s:
# open_sesame tarda (0,05 s por puerta + 1 s) y al acabar su vuelta de zombie_devgui_think borra el dvar, asi que una orden puesta
# mientras tanto se pierde.
M=$(dirname "$0")
T="2:dvar zombie_cheat 1;3:dvar zombie_devgui money;4:dvar zombie_devgui power_on;5:dvar zombie_devgui open_sesame;8:dvar player_sustainAmmo 1;15:dvar zombie_devgui give_hacker;18:weap equip_hacker_zm;20:weap equip_hacker_zm;20.5:shot;23:weap m1911_zm"
T="$T;9:tp 14057 -15356 -590 90 0"
T="$T;30:dvar zombie_devgui money;31:dvar scr_force_weapon microwavegundw_zm;32:usetn treasure_chest_use;38:usetn treasure_chest_use;40:shot"
T="$T;42:weap microwavegun_zm;43:weap microwavegun_zm;45:weap microwavegun_zm;45.5:shot;46:fire 400;46.3:shot;48:weap microwavegundw_zm;50:shot;52:weap microwavegun_zm;55:shot"
$M/run.sh "$1" ${SEG:-58} "$T" H19_MOON_DIAG=1000 "${@:2}"
