#!/bin/bash
# run_emulator.sh [T08b] -- criterios 1 y 2: 300 frames + screencap + comparacion, y rotacion sin crash. SOLO EMULADOR.
# [S] Estado de ejecucion: ver el informe T08b-fix; este script SOLO vale como evidencia si se pega su salida real (no se asume ejecutado).
#   emulator -avd v9test -no-window -no-audio -no-snapshot -gpu swangle_indirect -port 5580      (Vulkan 1.3 por SwiftShader; ver informe)
# Todas las ordenes usan `-s emulator-5580` explicito: JAMAS toca otro dispositivo (el Fold es <serie-adb>).
# Uso: run_emulator.sh [carpeta_salida]   (requiere haber construido out_ndk/android_min/v9min.apk con build.sh)
set -eo pipefail   # pipefail: un fallo de verify_android.py/pngdiff.py aguas arriba de `tee` es un FALLO del script
FAIL=0; fail() { echo "FALLO: $*"; FAIL=1; }
D=$(cd "$(dirname "$0")" && pwd); V=$D/../..; OUT=${1:-$V/out_ndk/android_min/run}; mkdir -p $OUT
SER=${SER:-emulator-5580}; case $SER in emulator-*) ;; *) echo "SER debe ser un emulator-*"; exit 2;; esac
A="adb -s $SER"; APK=$V/out_ndk/android_min/v9min.apk; PKG=es.dreamsystem.v9min
$A wait-for-device; until [ "$($A shell getprop sys.boot_completed | tr -d '\r')" = 1 ]; do sleep 2; done
echo "vulkan guest: $($A shell getprop ro.hardware.vulkan | tr -d '\r') | features: $($A shell pm list features | grep -i vulkan | tr '\n' ' ')"
$A shell wm size; $A shell settings put system accelerometer_rotation 0; $A shell settings put system user_rotation 0
$A install -r $APK; $A logcat -c; $A shell am start -n $PKG/android.app.NativeActivity
for i in $(seq 1 60); do $A logcat -d -s v9min:I | grep FRAMES300 >/dev/null && break; sleep 1; done
$A logcat -d -s v9min:I | tee $OUT/log_300.txt
grep -q "FRAMES300" $OUT/log_300.txt || { echo "FALLO criterio 1: no se llego a 300 frames"; exit 1; }
$A exec-out screencap -p > $OUT/shot0.png
python3 -I $D/verify_android.py $OUT/shot0.png | tee $OUT/verify0.txt || fail "criterio 1: shot0 no coincide con el patron"
# criterio 2: rotar 90, 180, 270 y volver; capturar en cada una; el proceso debe seguir vivo y recrear la swapchain
for r in 1 2 3 0; do
  $A shell settings put system user_rotation $r; sleep 3
  $A exec-out screencap -p > $OUT/shot_rot$r.png
  python3 -I $D/verify_android.py $OUT/shot_rot$r.png | tee $OUT/verify_rot$r.txt || fail "criterio 2: captura en rotacion $r no coincide con el patron"
  $A shell pidof $PKG >/dev/null || { echo "FALLO criterio 2: el proceso murio tras user_rotation=$r"; $A logcat -d | tail -50; exit 1; }
done
$A logcat -d -s v9min:I v9:I | tee $OUT/log_rot.txt >/dev/null
# pngdiff contra la referencia que genera verify_android.py (<shot>.ref.png); rotacion: borde escalado => toleramos <=3% pixeles
for f in $OUT/shot0.png $OUT/shot_rot1.png $OUT/shot_rot2.png $OUT/shot_rot3.png; do
  python3 -I $V/tools/pngdiff.py $f $f.ref.png --thresh 24 --max-pct 3 --diff $f.diff.png | tee $OUT/pngdiff_$(basename $f .png).txt || fail "pngdiff fuera de umbral en $f"
done
# recreacion REAL: cada rotacion cambia currentTransform (0->90->180->270->0 = 4 cambios) => >= 1 + 4 swapchains y >= 4 transform distintos
$A logcat -d | grep 'wsi: swapchain' > $OUT/swapchains.txt || true
NSC=$(wc -l < $OUT/swapchains.txt | tr -d ' '); NXF=$(grep -o 'transform=0x[0-9a-f]*' $OUT/swapchains.txt | sort -u | wc -l | tr -d ' ')
echo "swapchains creadas: $NSC (esperado >= 5) | transforms distintos: $NXF (esperado >= 4)"; cat $OUT/swapchains.txt
[ "$NSC" -ge 5 ] || fail "criterio 2: no hubo recreacion de swapchain por rotacion ($NSC < 5)"
[ "$NXF" -ge 4 ] || fail "criterio 2: currentTransform no cambio entre rotaciones ($NXF < 4)"
if $A logcat -d | grep -E "FATAL|SIGSEGV|VK_ERROR|\[v9\] FATAL"; then fail "crash/errores en logcat"; else echo "sin FATAL/SIGSEGV en logcat"; fi
$A shell am force-stop $PKG
[ $FAIL = 0 ] && echo OK || { echo "RESULTADO: FALLO"; exit 1; }
