#!/bin/bash
# Prueba segura en el Fold: memguard (RSS 1500 MB) + tope GL (GLMAX, 300 MB por defecto; 64 MB por recurso) + vigilante que mata p3 si Graphics>800 MB.
# Uso: [GLMAX=300] [H4ENV="H4_FRAMES=1"] gles/run_h4_safe.sh [--no-build]
cd "$(dirname "$0")"; ./mon_kill_fold.sh p3 ${SECS:-90} > out_fold/mon_safe_vk.log 2>&1 &
MP=$!; ./run_h4_vk_fold.sh "$@"; kill $MP 2>/dev/null; echo "--- monitor:"; tail -${MONTAIL:-12} out_fold/mon_safe_vk.log | cut -c1-200
grep -a "glbudget\|memguard" out_fold/h4_err.txt | cut -c1-260 | tail -25; echo "CSV: $PWD/out_fold/mem_series.csv"
