#!/usr/bin/env python3
"""verify_letterbox.py [T08a] -- comprueba el letterbox de una captura de swapchain de t_window (--shot) con un calculo INDEPENDIENTE
(Python, no el de PresentLayout de C++). Genera el PNG esperado (barras negras exactas; interior copiado de la captura) y llama a
tools/pngdiff.py --exact: 0 pixeles distintos => las barras son exactamente (0,0,0,255). Ademas comprueba que justo fuera del
rectangulo es negro y justo dentro NO lo es, y los colores de los 4 marcadores de esquina del patron (rojo, verde, azul, blanco).
Uso: verify_letterbox.py captura.png [srcW=1280 srcH=720]   (codigo de salida 0 = todo exacto)"""
import sys, os, subprocess, struct, zlib
here = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'); sys.path.insert(0, here)
import pngdiff
r = pngdiff.load(sys.argv[1]); 
# load() devuelve (w, h, filas RGBA) segun check_png.py; se adapta a ambas formas
w, h, rows = r[0], r[1], r[2]
sw = int(sys.argv[2]) if len(sys.argv) > 2 else 1280; sh = int(sys.argv[3]) if len(sys.argv) > 3 else 720
s = min(w / sw, h / sh); dw = int(sw * s + 0.5); dh = int(sh * s + 0.5); dw = min(dw, w); dh = min(dh, h); dx = (w - dw) // 2; dy = (h - dh) // 2
print('captura %dx%d  origen %dx%d  -> rect esperado x=%d y=%d w=%d h=%d  (barras: izq/der %d px, arriba/abajo %d px)' % (w, h, sw, sh, dx, dy, dw, dh, dx, dy))
def px(x, y): row = rows[y]; return tuple(row[x*4:x*4+4])
exp = []
for y in range(h):
    row = bytearray(rows[y])
    for x in range(w):
        if not (dx <= x < dx + dw and dy <= y < dy + dh): row[x*4:x*4+4] = bytes((0, 0, 0, 255))
    exp.append(bytes(row))
out = os.path.splitext(sys.argv[1])[0] + '_expected.png'; pngdiff.write_png(out, w, h, exp)
rc = subprocess.call([sys.executable, os.path.join(here, 'pngdiff.py'), sys.argv[1], out, '--exact'])
bad = 0
def chk(c, m):
    global bad
    if not c: print('FALLO:', m); bad += 1
if dx > 0: chk(px(dx - 1, h // 2)[:3] == (0, 0, 0), 'pixel justo a la izquierda del rect no es negro'); chk(px(dx, h // 2)[:3] != (0, 0, 0), 'primer pixel del rect es negro')
if dy > 0: chk(px(w // 2, dy - 1)[:3] == (0, 0, 0), 'pixel justo encima del rect no es negro')
m = 8; cs = {'TL rojo': (dx + m, dy + m, (255, 0, 0)), 'TR verde': (dx + dw - 1 - m, dy + m, (0, 255, 0)), 'BL azul': (dx + m, dy + dh - 1 - m, (0, 0, 255)), 'BR blanco': (dx + dw - 1 - m, dy + dh - 1 - m, (255, 255, 255))}
for k, (x, y, want) in cs.items():
    got = px(x, y)[:3]; ok = all(abs(a - b) <= 2 for a, b in zip(got, want)); print('marcador %-9s en (%d,%d): %s %s' % (k, x, y, got, 'ok' if ok else 'MAL')); chk(ok, 'marcador ' + k)
print('VERIFICACION LETTERBOX:', 'OK' if rc == 0 and not bad else 'FALLO'); sys.exit(0 if rc == 0 and not bad else 1)
