#!/bin/bash
# run_mac.sh [T01] -- ejecuta p3 (harness2) en el Mac con BACKEND=vk, MoltenVK de Homebrew y validacion activada.
# Todo calculado en ejecucion (brew --prefix, ruta del script): sin rutas absolutas.
#   uso: run_mac.sh [-- args de p3]        variables: P3_BIN (defecto harness2/out/p3), P3_GAMEDATA (defecto native/gamedata),
#   V9_VALIDATE (defecto 1), P4_MAP (defecto zombie_pentagon), LOG (defecto fichero unico mktemp en $TMPDIR: copia de stdout+stderr),
#   DRY=1 => solo imprime el entorno y el comando.
#   Al final resume: errores de validacion ([v9][VALIDATION ERROR]) y lineas [v9] f=...; el codigo de salida es el de p3,
#   o 3 si hubo errores de validacion con p3 saliendo 0.
V=$(cd "$(dirname "$0")" && pwd); H=$V/../..; N=$H/..
BREW=$(brew --prefix 2>/dev/null) || { echo "falta Homebrew (brew --prefix)"; exit 2; }
export VK_ICD_FILENAMES=$BREW/etc/vulkan/icd.d/MoltenVK_icd.json
export VK_LAYER_PATH=$BREW/share/vulkan/explicit_layer.d
export DYLD_FALLBACK_LIBRARY_PATH=$BREW/lib${DYLD_FALLBACK_LIBRARY_PATH:+:$DYLD_FALLBACK_LIBRARY_PATH}
export V9_VALIDATE=${V9_VALIDATE:-1}
export BACKEND=vk P3_BACKEND=vk
[ -z "$P3_GAMEDATA" ] && GD=$(cd "$N/gamedata" 2>/dev/null && pwd) && [ -n "$GD" ] && export P3_GAMEDATA=$GD
export P4_MAP=${P4_MAP:-zombie_pentagon}
BIN=${P3_BIN:-$H/harness2/out/p3}; LOG=${LOG:-$(mktemp "${TMPDIR:-/tmp}/v9_run.XXXXXX")}
[ "$1" = "--" ] && shift
if [ -n "$DRY" ]; then
  echo "VK_ICD_FILENAMES=$VK_ICD_FILENAMES"; echo "VK_LAYER_PATH=$VK_LAYER_PATH"; echo "DYLD_FALLBACK_LIBRARY_PATH=$DYLD_FALLBACK_LIBRARY_PATH"
  echo "V9_VALIDATE=$V9_VALIDATE BACKEND=$BACKEND P3_BACKEND=$P3_BACKEND P3_GAMEDATA=${P3_GAMEDATA-<sin definir>} P4_MAP=$P4_MAP"; echo "cmd: $BIN $*"; exit 0
fi
[ -x "$BIN" ] || { echo "no existe/ejecutable: $BIN (compilalo con harness2/build.sh BACKEND=vk, tarea T12, o fija P3_BIN)"; exit 2; }
"$BIN" "$@" > "$LOG" 2>&1; rc=$?
nerr=$(grep -c '\[v9\]\[VALIDATION ERROR\]' "$LOG"); nf=$(grep -c '^\[v9\] f=' "$LOG")
echo "run_mac: exit=$rc validation_errors=$nerr lineas_v9_frame=$nf log=$LOG"
[ "$nerr" -gt 0 ] && grep -m5 '\[v9\]\[VALIDATION ERROR\]' "$LOG"
[ $rc -eq 0 ] && [ "$nerr" -gt 0 ] && rc=3
exit $rc
