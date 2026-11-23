#!/bin/bash
# P5: dibuja un MENU real del juego (zona) con la UI del motor (Menu_PaintAll) sobre el backend GLES del Fold y recoge el PNG.
# Uso: gles/run_menu_fold.sh [menu] [--no-build]     (menu por defecto: popup_restart_warning; P5_LIST=1 lista los 225 menus)
cd "$(dirname "$0")"; G=$PWD; H=$G/..; ADB="adb -s ${FOLD:-<serie-adb>}"; D=/data/local/tmp/p4; OUT=$G/out_fold; mkdir -p $OUT
MENU=${1:-popup_restart_warning}; [ "$2" = --no-build ] || [ "$1" = --no-build ] || (cd $H && TARGET=ndk ./harness2/build.sh) || exit 1
[ "$1" = --no-build ] && MENU=popup_restart_warning
$ADB shell mkdir -p $D/gamedata
if [ "$($ADB shell "ls $D/gamedata/zone/Common 2>/dev/null | wc -l" | tr -d '\r')" -lt 4 ]; then $ADB push $H/../gamedata/zone $H/../gamedata/main $D/gamedata/ >/dev/null || exit 1; fi
$ADB push $H/harness2/out_ndk/p3 $D/p3 >/dev/null
ENVS="P3_GAMEDATA=$D/gamedata P3_TRACE=$D/trace.log P4_OUT=$D/menu_$MENU.png P5_MENU=$MENU"
$ADB shell "cd $D && rm -f menu_$MENU.png && chmod +x p3 && $ENVS timeout 300 ./p3 > out.txt 2> err.txt; echo exit=\$?"
$ADB pull $D/out.txt $OUT/menu_out.txt >/dev/null; $ADB pull $D/err.txt $OUT/menu_err.txt >/dev/null
grep -E "^\[gles\]|^\[P4\]|^\[P5\] (lista|abierto)|STUB|ASSERT|SIGNAL" $OUT/menu_err.txt $OUT/menu_out.txt | tail -12
$ADB pull $D/menu_$MENU.png $OUT/menu_$MENU.png >/dev/null 2>&1 || { echo "NO hay PNG (ver $OUT/menu_err.txt)"; exit 2; }
echo "PNG: $OUT/menu_$MENU.png"
