#!/usr/bin/env python3
"""Comprobacion de pixeles del marco P4 (PNG RGBA 8 bit sin filtros, como lo escribe d3d9_gles.cpp; tambien admite filtros PNG).
Esperado: rectangulo rojo (255,0,0) en [100,400) x [100,300) de un backbuffer 1280x720 (R_AddCmdDrawStretchPic(100,100,300,200) en pixeles),
fondo negro; 'Hola' blanco en (121,372) (R_AddCmdDrawText(120,400): y0 de los glifos CON SIGNO, commit zdec cbc7a36): bloque de pixeles claros no vacio.
[T12] Antes se esperaba (121,628): era el y0 sin signo de `char` en Android arm64 (capturas del Fold anteriores al 2026-11-16 17:23, p.ej. out_fold/frame.png).
Para comprobar una captura antigua: check_png.py frame.png --text-top 628. Tolerancia de borde +-1 px. Uso: check_png.py frame.png [--text-top Y]"""
import sys, zlib, struct
def load(p):
    d = open(p, 'rb').read(); assert d[:8] == b'\x89PNG\r\n\x1a\n'; i = 8; idat = b''
    while i < len(d):
        n, t = struct.unpack('>I4s', d[i:i+8]); c = d[i+8:i+8+n]; i += 12 + n
        if t == b'IHDR': w, h, bd, ct = struct.unpack('>IIBB', c[:10]); assert bd == 8 and ct == 6
        elif t == b'IDAT': idat += c
    raw = zlib.decompress(idat); bpp = 4; st = w * bpp; rows = []; prev = bytearray(st); o = 0
    for y in range(h):
        f = raw[o]; row = bytearray(raw[o+1:o+1+st]); o += 1 + st
        for x in range(st):
            a = row[x-bpp] if x >= bpp else 0; b = prev[x]; c2 = prev[x-bpp] if x >= bpp else 0
            if f == 1: row[x] = (row[x] + a) & 255
            elif f == 2: row[x] = (row[x] + b) & 255
            elif f == 3: row[x] = (row[x] + ((a + b) >> 1)) & 255
            elif f == 4:
                pa, pb, pc = abs(b - c2), abs(a - c2), abs(a + b - 2 * c2); pr = a if pa <= pb and pa <= pc else (b if pb <= pc else c2); row[x] = (row[x] + pr) & 255
        rows.append(row); prev = row
    return w, h, rows
def px(rows, x, y): r = rows[y]; return tuple(r[x*4:x*4+4])
def main():
    w, h, rows = load(sys.argv[1]); fails = 0
    top = int(sys.argv[sys.argv.index('--text-top') + 1]) if '--text-top' in sys.argv else 372
    def chk(name, ok, extra=''):
        nonlocal fails; print(('OK   ' if ok else 'FALLA'), name, extra); fails += 0 if ok else 1
    chk('tamano 1280x720', (w, h) == (1280, 720), f'{w}x{h}')
    red = lambda p: p[0] > 250 and p[1] < 5 and p[2] < 5 and p[3] == 255
    bg = lambda p: p[0] < 5 and p[1] < 5 and p[2] < 5
    x0, y0, x1, y1 = 100, 100, 400, 300
    for nm, (x, y) in {'interior (101,101)': (x0+1, y0+1), 'interior (398,298)': (x1-2, y1-2), 'centro (250,200)': (250, 200), 'esquina sup-der (398,101)': (x1-2, y0+1), 'esquina inf-izq (101,298)': (x0+1, y1-2)}.items():
        chk(nm + ' rojo (R,G,B = 255,0,0: valida el orden BGRA)', red(px(rows, x, y)), str(px(rows, x, y)))
    for nm, (x, y) in {'fuera izq (98,200)': (x0-2, 200), 'fuera der (402,200)': (x1+2, 200), 'fuera arriba (250,98)': (250, y0-2), 'fuera abajo (250,302)': (250, y1+2)}.items():
        chk(nm + ' fondo', bg(px(rows, x, y)), str(px(rows, x, y)))
    # bordes +-1 px: la transicion debe estar a <=1 px de lo esperado
    def edge_x(y, xs, want, cond):
        for x in xs:
            if cond(px(rows, x, y)): return x
    first = edge_x(200, range(0, 400), x0, red); last = max(x for x in range(0, 700) if red(px(rows, x, 200)))
    chk('borde izquierdo en x=100 +-1', first is not None and abs(first - x0) <= 1, f'x={first}')
    chk('borde derecho en x=399 +-1', abs(last - (x1 - 1)) <= 1, f'x={last}')
    col = [y for y in range(0, 720) if red(px(rows, 250, y))]
    chk('borde superior en y=100 +-1', bool(col) and abs(col[0] - y0) <= 1, f'y={col[0] if col else None}')
    chk('borde inferior en y=299 +-1', bool(col) and abs(col[-1] - (y1 - 1)) <= 1, f'y={col[-1] if col else None}')
    # texto: caja alrededor de (121,628)
    bright = [(x, y) for y in range(top - 28, top + 52) for x in range(100, 300) if min(px(rows, x, y)[:3]) > 128]
    chk('glifos "Hola": pixeles claros en la zona de texto', len(bright) > 150, f'{len(bright)} px')
    if bright:
        xs = [p[0] for p in bright]; ys = [p[1] for p in bright]; print('     caja del texto: x', min(xs), max(xs), 'y', min(ys), max(ys))
        # 4 glifos: columnas con pixeles claros agrupadas
        cols = sorted(set(xs)); groups = 1 + sum(1 for a, b in zip(cols, cols[1:]) if b - a > 2); chk('4 grupos de columnas (H,o,l,a)', groups >= 4, f'{groups} grupos')
    # volcado ASCII del texto para inspeccion
    if bright:
        x_a, x_b, y_a, y_b = min(xs), max(xs), min(ys), max(ys); step = max(1, (x_b - x_a) // 100)
        for y in range(y_a, y_b + 1, max(1, step * 2)): print('     ' + ''.join('#' if min(px(rows, x, y)[:3]) > 128 else ('+' if min(px(rows, x, y)[:3]) > 40 else '.') for x in range(x_a, x_b + 1, step)))
    print('RESULTADO:', 'TODO OK' if not fails else f'{fails} comprobaciones fallan'); return 1 if fails else 0
sys.exit(main())
