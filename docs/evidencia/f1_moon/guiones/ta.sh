#!/bin/bash
# ta.sh SALIDA: excavadoras de punta a punta. Corriente, hacker y casco del devgui; a la luna por la plataforma de NML; se arrancan las
# excavadoras del biodomo y del teletransporte (devgui de Moon, como el digger_activate del GSC). Se hackea la del teletransporte en su
# consola (hacker en la mano; el hacker se da DESPUES del casco porque el equipo ocupa una sola ranura, USAR 7 s: script_float 5 del struct) y la del biodomo llega al final (~240 s) y rompe la cupula (BIO,
# exploder 200, forest_zone a baja gravedad y sin aire).
# Las ordenes del devgui posteriores a open_sesame esperan a que acabe (borra el dvar al terminar su vuelta).
M=$(dirname "$0")
T="2:dvar zombie_cheat 1;3:dvar zombie_devgui money;4:dvar zombie_devgui power_on;5:dvar zombie_devgui open_sesame;12:dvar zombie_devgui give_gasmask;16:dvar zombie_devgui give_hacker"
T="$T;8:tp 14057 -15356 -590 90 0;30:shot"
T="$T;32:dvar zombie_devgui digger_biodome;34:dvar zombie_devgui digger_teleporter"
T="$T;40:tpsee teleporter_digger_switch 40;41:shot;42:weap equip_hacker_zm;45:use 7000;46:shot;50:shot;53:shot"
T="$T;58:tpl -1200 7600 400 -3600 7919 300;60:shot;120:shot;200:shot"
for s in 250 258 262 266 270 274 278 284 290; do T="$T;$s:tpl -1200 7600 400 -3600 7919 300;$s.5:shot"; done
T="$T;296:tpl -900 7000 400 -3600 7919 600;297:jump 300;297.4:shot;300:shot;310:shot"
$M/run.sh "$1" ${SEG:-320} "$T" "${@:2}"
