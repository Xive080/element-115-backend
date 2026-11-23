#!/bin/bash
# Vigila p3/bo1native en el Fold: cada 3 s PSS total/Graphics/GL de dumpsys meminfo + MemAvailable. Uso: mon_fold.sh <proceso> [segundos]
A="adb -s ${FOLD:-<serie-adb>}"; N=${2:-300}; end=$((SECONDS+N))
while [ $SECONDS -lt $end ]; do
  pid=$($A shell pidof $1 2>/dev/null | tr -d '\r' | awk '{print $1}')
  av=$($A shell "grep MemAvailable /proc/meminfo" | tr -d '\r' | awk '{print int($2/1024)}')
  if [ -n "$pid" ]; then $A shell dumpsys meminfo $pid 2>/dev/null | grep -E "TOTAL PSS|Graphics|GL mtrack|Native Heap:|TOTAL:" | tr -s ' ' | tr '\n' ';' | sed "s/^/$(date +%T) pid=$pid avail=${av}MB /"; echo; else echo "$(date +%T) sin proceso avail=${av}MB"; fi
  sleep 3
done
