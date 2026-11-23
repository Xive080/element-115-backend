#!/bin/bash
# OLA 18: monitor externo (respaldo de memguard, que es la guarda de dentro de la app). Sigue al pid nuevo si la app se reinicia (F15/OLA 16).
# Metrica de MEMORIA REAL: VmRSS de /proc/<pid>/status (residente de verdad, con la memoria del driver Mali mapeada; NO la TOTAL RSS de dumpsys,
# que al cargar cuenta dos veces la memoria grafica: 1503-1833 MB con VmRSS 1040-1400 en la OLA 16 y mataba 7 de 16 arranques).
# Tambien se registran (sin matar por ellas) TOTAL PSS / TOTAL RSS / Graphics de dumpsys cada DUMPSYS_CADA muestras, para comparar.
# Mata (kill -9 y am force-stop) si:
#   - VmRSS > RSS_MAX_MB (3072, el techo duro; memguard aborta a la vez por dentro);
#   - MemAvailable < AVAIL_KILL_MB (800) en AVAIL_TICKS (3) muestras seguidas, o < AVAIL_HARD_MB (500) en una sola
#     (la app empieza a recortar a 1500 y aborta sola < 1000 durante 2 s: el monitor solo actua si eso no basta);
#   - Gpu de /proc/meminfo (GPU de todo el sistema) sube mas de GPU_SOBRE_BASE_MB (1800) sobre la base, o Graphics de dumpsys > LIMITE_MB (1536).
# CSV: t_s,gpu_mb,total_gpu_mem_mb,memavail_mb,vmrss_mb,rss_anon_mb,rss_file_mb,rss_shmem_mb,pss_mb,dumpsys_rss_mb,graphics_mb  (${CSV:-out_fold/mem_series.csv})
# Si adb no responde, avisa y sale (codigo 2). Nunca reinicia adb ni fuerza la conexion.
# Uso: mon_kill_fold.sh [proceso] [segundos]   (FOLD = serie adb; si no responde se busca en `adb devices` la del Fold, <serie-adb>)
FOLD=${FOLD:-<serie-adb>}
if ! adb -s "$FOLD" get-state >/dev/null 2>&1; then f2=$(adb devices | awk '/<serie-adb>/ && $2=="device"{print $1; exit}'); [ -n "$f2" ] && FOLD=$f2; fi
A="adb -s $FOLD"; P=${1:-p3}; N=${2:-120}; LIM=${LIMITE_MB:-1536}; GLIM=${GPU_SOBRE_BASE_MB:-1800}; RMAX=${RSS_MAX_MB:-3072}
AK=${AVAIL_KILL_MB:-800}; AH=${AVAIL_HARD_MB:-500}; AT=${AVAIL_TICKS:-3}; DC=${DUMPSYS_CADA:-4}
[ "$RMAX" -gt 3072 ] && RMAX=3072; [ "$AK" -lt 800 ] && AK=800   # solo se puede apretar
CSV=${CSV:-out_fold/mem_series.csv}; end=$((SECONDS+N)); seen=0; t0=$SECONDS; low=0; k=0; pss=; drss=; g=0
base=$($A shell "grep -E '^Gpu:' /proc/meminfo" | tr -d '\r' | awk '{print int($2/1024)}'); base=${base:-0}; echo "base Gpu=${base}MB  techo VmRSS=${RMAX}MB  avail<${AK}MB x${AT} o <${AH}MB"
echo "t_s,gpu_mb,total_gpu_mem_mb,memavail_mb,vmrss_mb,rss_anon_mb,rss_file_mb,rss_shmem_mb,pss_mb,dumpsys_rss_mb,graphics_mb" > $CSV
while [ $SECONDS -lt $end ]; do
  pid=$($A shell pidof $P 2>/dev/null | tr -d '\r' | awk '{print $1}')
  if [ -z "$pid" ]; then if [ $seen = 1 ]; then gone=$((${gone:-0}+1)); [ $gone -gt 25 ] && { echo "$(date +%T) proceso terminado"; exit 0; }; fi; sleep 0.3; continue; fi; gone=0
  seen=1; k=$((k+1))
  DS=; [ $((k % DC)) = 1 ] || [ $DC = 1 ] && DS="dumpsys meminfo $pid | grep -E 'Graphics:|TOTAL PSS|TOTAL RSS';"
  out=$($A shell "grep -E '^(VmRSS|RssAnon|RssFile|RssShmem):' /proc/$pid/status; grep -E '^Gpu:|MemAvailable' /proc/meminfo; echo TG=\$(cat /sys/class/misc/mali0/device/total_gpu_mem 2>/dev/null); $DS" 2>&1 | tr '\t' ' ' | tr -s ' ' | tr '\n' ';')
  [ -z "$out" ] && { echo "ADB SIN RESPUESTA: paro todo"; exit 2; }
  kb() { echo "$out" | sed -n "s/.*$1: *\([0-9]*\).*/\1/p" | head -1; }
  vr=$(( $(kb VmRSS || true)0 / 10240 )); ra=$(( $(kb RssAnon)0 / 10240 )); rf=$(( $(kb RssFile)0 / 10240 )); rs=$(( $(kb RssShmem)0 / 10240 ))
  av=$(kb MemAvailable); av=$(( ${av:-99999999} / 1024 )); gpu=$(( $(kb Gpu)0 / 10240 ))
  tg=$(echo "$out" | sed -n 's/.*TG=\([0-9]*\).*/\1/p'); tg=$(( ${tg:-0} / 1048576 ))
  if [ -n "$DS" ]; then g=$(( $(kb Graphics)0 / 10240 )); pss=$(( $(kb 'TOTAL PSS')0 / 10240 )); drss=$(( $(kb 'TOTAL RSS')0 / 10240 )); fi
  echo "$((SECONDS-t0)),$gpu,$tg,$av,$vr,$ra,$rf,$rs,${pss},${drss},${g}" >> $CSV
  echo "$(date +%T) pid=$pid VmRSS=${vr}MB (anon $ra file $rf) availMB=$av GpuMB=$gpu(base $base) Graphics=${g} pss=${pss} dumpsysRSS=${drss}"
  [ $av -lt $AK ] && low=$((low+1)) || low=0
  why=; [ $vr -gt $RMAX ] && why="VmRSS ${vr}>${RMAX}"; [ $av -lt $AH ] && why="avail ${av}<${AH}"; [ $low -ge $AT ] && why="avail ${av}<${AK} ${low} muestras"
  [ $((gpu-base)) -gt $GLIM ] && why="Gpu +$((gpu-base))>${GLIM}"; [ "${g:-0}" -gt $LIM ] && why="Graphics ${g}>${LIM}"
  if [ -n "$why" ]; then $A shell "kill -9 $pid" 2>/dev/null; case "$P" in *.*) $A shell "am force-stop $P";; esac; echo "MATADO ($why): VmRSS=${vr}MB Graphics=${g}MB Gpu=${gpu}MB avail=${av}MB"; exit 1; fi
  sleep 0.5
done
