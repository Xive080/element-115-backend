#!/bin/bash
# cad.sh SALIDA [FIN] [VAR=val]: Call of the Dead, cadena de huevos en solo: corriente, timon/EOT, gargola, fusible (ffd), radio 4, granada santa
# (hgs -> hg0..3 -> hgd, con tpdmg + granada lanzada), golpe a la gargola (aca), submarino (shs/sr/bp/ss, exploders 750/755), y con FIN=1 leo
# (humangun + luz del faro + ray gun al humano que sube), recoger (trig_mine), entregar (trig_deliver, s_s/sdm) y capricorn (trig_fix_tv, dmf)
M=$(dirname "$0")
T="3:dvar zombie_devgui open_sesame;4:dvar zombie_devgui power_on;5:dvar zombie_cheat 1;6:usetn t_rotate_wheel_right;7:usetn t_rotate_wheel_right;8:usetn trig_eot_right_switch;9:usetn trig_eot_right_switch;10:usetn trig_eot_right_switch;11:usetn trig_eot_left_switch;12:usetn e_gargoyle;13:tpl -492 1079 308 -504 1199 308;14:tpsee pf37_auto1 64;24:usetn pf36_auto1;25:usetn pf37_auto1;26:usetn pf50_auto1;28:usetn trig_fuse_replace;33:tpl 2090.5 59.2 220 2090.5 59.2 20;33.2:use 1500;35:shot"
t=55
for a in "160 0" "160 0" "160 0" "160 0" "200 64" "160 0" "220 96" "160 0"; do T="$T;$((t-1)):municion frag_grenade_zm 2;${t}:tpdmg trig_holy_g_damage 0 $a;$((t+1)):shot;$((t+1)).5:frag 300"; t=$((t+8)); done
T="$T;${t}:tpsee e_gargoyle 40;$((t+1)):melee;$((t+4)):melee;$((t+6)):shot;$((t+8)):tpl -10 1360 264 -72 1360 500;$((t+18)):shot;$((t+28)):shot"; t=$((t+30))
if [ -n "$FIN" ]; then
  box() { T="$T;${t}:dvar scr_force_weapon $1;$((t+1)):tpsee 2222 -2718 348 64;$((t+1)).3:usetn treasure_chest_use;$((t+6)):usetn treasure_chest_use;$((t+6)).2:use 500"; t=$((t+9)); }
  T="$T;${t}:dvar zombie_devgui money;$((t+1)):dvar zombie_devgui chest_never_move;$((t+2)):dvar zombie_devgui specialty_additionalprimaryweapon"; t=$((t+4))
  box ray_gun_zm
  box humangun_zm
  T="$T;${t}:tpl -10 1290 264 8 1320 264;$((t+1)):weap humangun_zm;$((t+3)):dispara yo 900 2500;$((t+3)).5:shot"; t=$((t+12))
  T="$T;${t}:weap ray_gun_zm;$((t+2)):tpl 60 1360 264 -72 1360 700;$((t+3)):dispara -72 1360 0 50 40000;$((t+15)):shot;$((t+30)):shot"; t=$((t+45))
  for k in 0 4 8 12; do T="$T;$((t+k)):tpsee trig_mine 64;$((t+k)).3:usetn trig_mine;$((t+k)).4:use 800"; done; t=$((t+16))
  T="$T;${t}:shot"
  for k in 0 4 8; do T="$T;$((t+k)):tpsee trig_deliver 64;$((t+k)).3:usetn trig_deliver"; done; t=$((t+14))
  for k in 0 3 6 9; do T="$T;$((t+k)):tpsee trig_fix_tv 40;$((t+k)).5:melee"; done; T="$T;$((t+11)):shot;$((t+16)):shot"; t=$((t+20))
fi
$M/guion_run.sh "$1" $t "$T" "${@:2}"
