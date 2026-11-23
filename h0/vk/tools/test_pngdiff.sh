#!/bin/bash
# test_pngdiff.sh [T01] -- prueba de aceptacion de pngdiff.py y csvsum.py (sin dependencias; solo python3). Uso: tools/test_pngdiff.sh [frame.png]
set -e
export PYTHONDONTWRITEBYTECODE=1
V=$(cd "$(dirname "$0")" && pwd); H=$V/../..; P=${1:-$H/gles/out_fold/frame.png}
W=$(mktemp -d "${TMPDIR:-/tmp}/pngdiff_test.XXXXXX"); trap 'rm -rf "$W"' EXIT; fail=0
ok() { echo "OK    $1"; }; ko() { echo "FALLA $1"; fail=1; }
echo "== 1. identica: PSNR=inf y 0 %"
out=$(python3 "$V/pngdiff.py" "$P" "$P" --exact); echo "$out"
echo "$out" | grep -q '^psnr=inf$' && echo "$out" | grep -q '^n_diff=0$' && echo "$out" | grep -q '^pct_over=0.0000$' && ok "psnr=inf, 0 %" || ko "identica"
echo "== 2. rectangulo alterado: caja exacta"
python3 - "$V" "$P" "$W/mod.png" <<'PY'
import sys; sys.dont_write_bytecode = True; sys.path.insert(0, sys.argv[1]); import pngdiff
w, h, rows = pngdiff.load(sys.argv[2]); rows = [bytearray(r) for r in rows]
X0, Y0, X1, Y1 = 640, 400, 719, 459          # rectangulo alterado, inclusive: 80x60
for y in range(Y0, Y1 + 1):
    for x in range(X0, X1 + 1): rows[y][x*4:x*4+3] = bytes((c + 100) & 255 for c in rows[y][x*4:x*4+3])
pngdiff.write_png(sys.argv[3], w, h, rows); print('alterado x=%d..%d y=%d..%d' % (X0, X1, Y0, Y1))
PY
out=$(python3 "$V/pngdiff.py" "$P" "$W/mod.png" --diff "$W/map.png" --thresh 24 || true); echo "$out"
echo "$out" | grep -q '^bbox=x=640..719 y=400..459 (w=80 h=60)$' && ok "bbox exacta" || ko "bbox"
[ -s "$W/map.png" ] && ok "mapa de diferencias escrito" || ko "mapa"
python3 "$V/pngdiff.py" "$P" "$W/mod.png" --exact >/dev/null && ko "--exact debia fallar (codigo 1)" || ok "--exact devuelve codigo != 0 con diferencias"
echo "== 3. un solo pixel distinto con --exact"
python3 - "$V" "$P" "$W/one.png" <<'PY'
import sys; sys.dont_write_bytecode = True; sys.path.insert(0, sys.argv[1]); import pngdiff
w, h, rows = pngdiff.load(sys.argv[2]); rows = [bytearray(r) for r in rows]; rows[10][5*4+1] ^= 1; pngdiff.write_png(sys.argv[3], w, h, rows)
PY
out=$(python3 "$V/pngdiff.py" "$P" "$W/one.png" --exact || true); echo "$out" | grep -E '^(n_diff|bbox|RESULTADO)'
echo "$out" | grep -q '^bbox=x=5..5 y=10..10' && ok "1 px detectado en (5,10)" || ko "1 px"
echo "== 4. tamanos distintos => codigo 2"
python3 - "$V" "$W/small.png" <<'PY'
import sys; sys.dont_write_bytecode = True; sys.path.insert(0, sys.argv[1]); import pngdiff
pngdiff.write_png(sys.argv[2], 4, 4, [bytes(16) for _ in range(4)])
PY
python3 "$V/pngdiff.py" "$P" "$W/small.png" >/dev/null && rc=0 || rc=$?; [ $rc -eq 2 ] && ok "codigo 2" || ko "codigo $rc"
echo "== 5. csvsum sobre lineas [v9] sinteticas (pendiente conocida)"
python3 - > "$W/log.txt" <<'PY'
print("[v9] === Informe del perfil comun ===")
print("[v9][validation warn] ruido")
for f in range(0, 301): print(f"[v9] f={f} up={1000+f*2}KB dyn=5 tot={100+0.5*f}MB stalls=0 passes=7 ms=16.7")
PY
out=$(python3 "$V/csvsum.py" "$W/log.txt"); echo "$out"
echo "$out" | grep -E '^tot ' | grep -q ' 0.5$' && ok "pendiente de tot = 0.5/frame" || ko "pendiente"
for k in up dyn tot stalls passes ms; do echo "$out" | grep -qE "^$k " && ok "clave $k presente" || ko "falta clave $k"; done
echo "$out" | grep -E '^ms ' | grep -q ' 16.7 ' && ok "ms=16.7 leido, no confundido con unidad de passes" || ko "valor de ms"
echo "$out" | grep -qE '^x ' && ko "clave espuria x (Bx=2)" || ok "sin claves espurias"
printf 'Cargando mapa X, modo 1\n\n[v9] f=1 up=1KB ms=2\n[v9] f=2 up=2KB ms=3 Bx=2\n' > "$W/pre.txt"
python3 "$V/csvsum.py" "$W/pre.txt" | grep -q '^lineas=2 ' && ok "primera linea con coma no se toma por CSV" || ko "falso CSV"
printf 'a,f,b\n1,0,5\n2,10,7\n' > "$W/c.csv"; python3 "$V/csvsum.py" "$W/c.csv" | grep -q '^lineas=2 ' && ok "CSV real sigue funcionando" || ko "CSV real"
echo "$out" | grep -E '^lineas=301 frames=0..300$' >/dev/null && ok "301 lineas de frame, ignora informe/avisos" || ko "filtro de lineas"
[ $fail -eq 0 ] && echo "TEST_PNGDIFF: TODO OK" || { echo "TEST_PNGDIFF: FALLA"; exit 1; }
