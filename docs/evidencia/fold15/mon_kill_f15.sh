#!/bin/bash
# Vigila p3 cada ~1 s y lo MATA (kill -9) si Graphics>LIMITE_MB (800), si Gpu (/proc/meminfo) sube >GPU_SOBRE_BASE_MB (800) sobre la base, o MemAvailable<3000 MB.
# Escribe CSV: tiempo,gpu_mb,total_gpu_mem_mb,memavail_mb,rss_mb,pss_mb,graphics_mb  en ${CSV:-out_fold/mem_series.csv}. Si adb no responde, avisa y sale (codigo 2).
# Uso: mon_kill_fold.sh [proceso] [segundos]   (si el proceso es un paquete, p.ej. app.bo1native, ademas am force-stop: el shell no puede matar el uid de la app)
A="adb -s ${FOLD:-<serie-adb>}"; P=${1:-p3}; N=${2:-120}; LIM=${LIMITE_MB:-800}; GLIM=${GPU_SOBRE_BASE_MB:-800}; CSV=${CSV:-out_fold/mem_series.csv}; end=$((SECONDS+N)); seen=0; t0=$SECONDS
base=$($A shell "grep -E '^Gpu:' /proc/meminfo" | tr -d '\r' | awk '{print int($2/1024)}'); base=${base:-0}; echo "base Gpu=${base}MB"
echo "t_s,gpu_mb,total_gpu_mem_mb,memavail_mb,rss_mb,pss_mb,graphics_mb" > $CSV
while [ $SECONDS -lt $end ]; do
  pid=$($A shell pidof $P 2>/dev/null | tr -d '\r' | awk '{print $1}')
  if [ -z "$pid" ]; then if [ $seen = 1 ]; then gone=$((${gone:-0}+1)); [ $gone -gt 25 ] && { echo "$(date +%T) proceso terminado"; exit 0; }; fi; sleep 0.3; continue; fi; gone=0   # F15: la app se reinicia sola al cambiar el aspecto: seguir vigilando el pid nuevo
  seen=1
  out=$($A shell "dumpsys meminfo $pid | grep -E 'Graphics:|TOTAL PSS|TOTAL RSS'; grep -E '^Gpu:|MemAvailable' /proc/meminfo; cat /sys/class/misc/mali0/device/total_gpu_mem 2>/dev/null" 2>&1 | tr -s ' ' | tr '\n' ';')
  [ -z "$out" ] && { echo "ADB SIN RESPUESTA: paro todo"; exit 2; }
  g=$(echo "$out" | sed -n 's/.*Graphics: \([0-9]*\).*/\1/p' | head -1); g=$((${g:-0}/1024))
  av=$(echo "$out" | sed -n 's/.*MemAvailable: *\([0-9]*\).*/\1/p'); av=$((${av:-99999999}/1024))
  gpu=$(echo "$out" | sed -n 's/.*Gpu: *\([0-9]*\).*/\1/p'); gpu=$((${gpu:-0}/1024))
  tg=$(echo "$out" | sed -n 's/.*kB;\([0-9][0-9]*\);*$/\1/p'); tg=$((${tg:-0}/1048576))
  rss=$(echo "$out" | sed -n 's/.*TOTAL RSS: *\([0-9]*\).*/\1/p'); rss=$((${rss:-0}/1024)); pss=$(echo "$out" | sed -n 's/.*TOTAL PSS: *\([0-9]*\).*/\1/p'); pss=$((${pss:-0}/1024))
  echo "$((SECONDS-t0)),$gpu,$tg,$av,$rss,$pss,$g" >> $CSV
  echo "$(date +%T) pid=$pid GraphicsMB=$g GpuMB=$gpu(base $base) availMB=$av rssMB=$rss pssMB=$pss"
  if [ $rss -gt ${RSS_MAX_MB:-1500} ] || [ $g -gt $LIM ] || [ $((gpu-base)) -gt $GLIM ] || [ $av -lt 3000 ]; then $A shell "kill -9 $pid" 2>/dev/null; case "$P" in *.*) $A shell "am force-stop $P";; esac; echo "MATADO: RSS=${rss}MB Graphics=${g}MB Gpu=${gpu}MB avail=${av}MB"; exit 1; fi
  sleep 0.5
done
