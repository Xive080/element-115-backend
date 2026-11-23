#!/bin/bash
# t2c.sh SALIDA: los tres landers, lanzamiento visto desde la pasarela y cohete derribado con la pistola de rayos (RX)
M=$(dirname "$0")
T="3:dvar zombie_devgui money;4:dvar zombie_devgui power_on;5:dvar zombie_devgui open_sesame;6:dvar player_sustainAmmo 1"
T="$T;69:dvar scr_force_weapon ray_gun_zm;70:tpl -468 1420 290 -468 1477 253;71:usetn treasure_chest_use;77:usetn treasure_chest_use;78:shot"
T="$T;16:tpl -2150 1690 40 -2108 1693 -18;17:usetn zip_call_box"
T="$T;40:tpl -2267 1766 40 -2108 1693 0;41:usetn pf21_auto265;42:shot;45:shot;50:shot;56:shot;62:shot"
T="$T;96:tpl 1620 1420 440 1585 1421 386;97:usetn zip_call_box"
T="$T;122:tpl 1765 1254 420 1585 1421 386;123:usetn pf21_auto265;125:shot;132:shot"
T="$T;176:tpl 260 -2190 30 237 -2156 -24;177:usetn zip_call_box"
T="$T;201:tpl 160 -2315 0 237 -2156 -24;202:usetn pf21_auto265;205:shot;215:shot;224:shot"
T="$T;228:tpsee trig_launch_rocket 80;229:shot;230:use 1500;232:weap ray_gun_zm;234:tpsee 1378 384 1300 900;236:shot;240.5:shot;243:shot;246:tpsee 1378 384 2025 900;246.5:fire 300;247.2:shot;248:tpsee 1378 384 2651 900;248.5:fire 300;250:tpsee 1378 384 3439 900;250.5:fire 300;251.2:shot;252:tpsee 1378 384 4389 900;252.5:fire 300;254:shot;257:shot;260:shot"

$M/run.sh "$1" ${SEG:-262} "$T" "${@:2}"
