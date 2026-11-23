#!/bin/bash
# itera: ejecuta run.sh; si aborta en un stub, lo anade a safe0.txt y reconstruye (max 60)
cd "$(dirname "$0")"
for i in $(seq 1 60); do out=$(./run.sh 2>&1); s=$(echo "$out" | grep -m1 '^\[STUB\]' | sed 's/^\[STUB\] //; s/ llamado -> abort//'); [ -z "$s" ] && break; echo "+ $s"; echo "$s" >> safe0.txt; ./build.sh >/dev/null 2>&1; done; echo "$out" | tail -${1:-40}
