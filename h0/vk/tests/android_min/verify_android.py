#!/usr/bin/env python3 -I
"""verify_android.py [T08b] -- compara un screencap del emulador con el patron de android_min (solo stdlib).
Uso: verify_android.py shot.png [--rot 0|90|180|270]   (rot = rotacion de pantalla del emulador, solo para el mensaje; el calculo
usa el tamano del PNG: si ancho<alto el letterbox es vertical, si no horizontal, y con el patron asimetrico se detecta una
rotacion/espejo erroneo). Genera la imagen de REFERENCIA (mismo tamano, mismo letterbox) y compara con tolerancia:
  - zonas internas de cada rectangulo de color (muestreo en rejilla, margen del 6% de cada borde) deben ser el color exacto +-8;
  - las barras del letterbox deben ser NEGRAS (0,0,0) +-8 (PresentRecord limpia a negro);
  - el cuadro blanco central.
Salida: lineas clave=valor, y exit 0 solo si 0 muestras fuera de tolerancia. Escribe tambien <shot>.ref.png (referencia) para pngdiff:
  tools/pngdiff.py shot.png shot.ref.png --thresh 24 --max-pct 3   (los bordes escalados dan un pequeno % de pixeles distintos)."""
import sys, zlib, struct
def load(p):
    d = open(p, 'rb').read(); assert d[:8] == b'\x89PNG\r\n\x1a\n'; i = 8; idat = b''
    while i < len(d):
        n, t = struct.unpack('>I4s', d[i:i+8]); c = d[i+8:i+8+n]; i += 12 + n
        if t == b'IHDR': w, h, bd, ct = struct.unpack('>IIBB', c[:10]); assert bd == 8 and ct in (2, 6), 'solo RGB/RGBA 8 bit'
        elif t == b'IDAT': idat += c
    bpp = 3 if ct == 2 else 4; raw = zlib.decompress(idat); st = w * bpp; rows = []; prev = bytearray(st); o = 0
    for y in range(h):
        f = raw[o]; row = bytearray(raw[o+1:o+1+st]); o += 1 + st
        for x in range(st):
            a = row[x-bpp] if x >= bpp else 0; b = prev[x]; c2 = prev[x-bpp] if x >= bpp else 0
            if f == 1: row[x] = (row[x] + a) & 255
            elif f == 2: row[x] = (row[x] + b) & 255
            elif f == 3: row[x] = (row[x] + ((a + b) >> 1)) & 255
            elif f == 4:
                pa, pb, pc = abs(b - c2), abs(a - c2), abs(a + b - 2 * c2)
                row[x] = (row[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c2)) & 255
        rows.append(row); prev = row
    return w, h, bpp, rows
def save(p, w, h, px):   # px(x,y)->(r,g,b)
    raw = b''.join(b'\0' + b''.join(bytes(px(x, y)) + b'\xff' for x in range(w)) for y in range(h))
    ch = lambda t, c: struct.pack('>I', len(c)) + t + c + struct.pack('>I', zlib.crc32(t + c) & 0xffffffff)
    open(p, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw)) + ch(b'IEND', b''))
SW, SH = 1280, 720
RECTS = [((0, 0, 640, 360), (255, 0, 0)), ((640, 0, 1280, 360), (0, 255, 0)), ((0, 360, 640, 720), (0, 0, 255)), ((640, 360, 1280, 720), (255, 255, 0)), ((560, 300, 720, 420), (255, 255, 255))]
BG = (64, 64, 64)
def expected(w, h):
    s = min(w / SW, h / SH); dw, dh = int(SW * s + .5), int(SH * s + .5); dx, dy = (w - dw) // 2, (h - dh) // 2
    def px(x, y):
        if not (dx <= x < dx + dw and dy <= y < dy + dh): return (0, 0, 0)
        u, v = (x - dx) * SW / dw, (y - dy) * SH / dh; c = BG
        for (x1, y1, x2, y2), col in RECTS:
            if x1 <= u < x2 and y1 <= v < y2: c = col
        return c
    return px, (dx, dy, dw, dh)
if __name__ == '__main__':
    p = sys.argv[1]; w, h, bpp, rows = load(p); px, (dx, dy, dw, dh) = expected(w, h)
    print(f"shot={p} size={w}x{h} letterbox=({dx},{dy},{dw},{dh})")
    bad = total = 0; tol = 8; margin = 0.06
    def near(a, b): return max(abs(a[i] - b[i]) for i in range(3)) <= tol
    def get(x, y): r = rows[y]; return (r[x*bpp], r[x*bpp+1], r[x*bpp+2])
    for yy in range(0, h, max(1, h // 80)):
        for xx in range(0, w, max(1, w // 80)):
            e = px(xx, yy)
            # saltar muestras cercanas a un borde de rectangulo (el escalado difumina): comprobar que px() es constante en un entorno
            m = max(2, int(margin * min(dw, dh) / 6)); ok = all(px(min(w-1, max(0, xx+a)), min(h-1, max(0, yy+b))) == e for a in (-m, 0, m) for b in (-m, 0, m))
            if not ok: continue
            total += 1
            if not near(get(xx, yy), e): bad += 1
    print(f"muestras={total} fuera_de_tolerancia={bad}")
    save(p + '.ref.png', w, h, px); print(f"referencia={p}.ref.png")
    sys.exit(0 if total > 100 and bad == 0 else 1)
