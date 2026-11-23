#!/usr/bin/env python3
"""pngdiff.py [T01] -- compara dos PNG RGBA de 8 bit (solo stdlib, sin numpy).
Reutiliza el load() de ../../gles/check_png.py (se extrae por AST porque ese fichero ejecuta main() al importarse).
Metricas (sobre los canales R,G,B; alfa se informa aparte): PSNR, error medio absoluto (MAE), % de pixeles con |d|>N
(|d| = maximo de |dR|,|dG|,|dB|), caja del mayor error (caja que encierra los pixeles con |d|>N) y mapa de diferencias en PNG.
Uso: pngdiff.py A.png B.png [--exact] [--thresh N=24] [--diff mapa.png] [--min-psnr X] [--max-pct P]
Salida: lineas "clave=valor" (facil de parsear) + resumen. Codigo de salida: 0 ok, 1 no cumple (--exact: algun pixel distinto;
o PSNR<min-psnr / pct>max-pct), 2 error (tamanos distintos, fichero ilegible)."""
import sys, os, ast, zlib, struct, math, argparse

def _load_ref():
    here = os.path.dirname(os.path.abspath(__file__))
    p = os.path.join(here, '..', '..', 'gles', 'check_png.py')
    src = open(p).read(); tree = ast.parse(src)
    mod = ast.Module(body=[n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == 'load']
                     + [n for n in tree.body if isinstance(n, ast.Import)], type_ignores=[])
    ns = {}; exec(compile(ast.fix_missing_locations(mod), p, 'exec'), ns); return ns['load']

def _load_generic(p):
    """Respaldo: RGB (ct2) o RGBA (ct6) de 8 bit, todos los filtros PNG. Devuelve filas RGBA."""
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
                pa, pb, pc = abs(b - c2), abs(a - c2), abs(a + b - 2 * c2); pr = a if pa <= pb and pa <= pc else (b if pb <= pc else c2); row[x] = (row[x] + pr) & 255
        prev = row
        if bpp == 3:
            r4 = bytearray(w * 4); r4[0::4] = row[0::3]; r4[1::4] = row[1::3]; r4[2::4] = row[2::3]; r4[3::4] = b'\xff' * w; row = r4
        rows.append(row)
    return w, h, rows

def load(p):
    try: return _load_ref()(p)
    except AssertionError: return _load_generic(p)

def write_png(p, w, h, rows):
    def ch(t, c): return struct.pack('>I', len(c)) + t + c + struct.pack('>I', zlib.crc32(t + c) & 0xffffffff)
    raw = b''.join(b'\x00' + bytes(r) for r in rows)
    open(p, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw, 6)) + ch(b'IEND', b''))

def compare(wa, ha, ra, rb, thresh, want_map):
    """Devuelve dict de metricas y (si want_map) las filas del mapa de diferencias."""
    n = wa * ha; sq = 0; sabs = 0; sa_alpha = 0; cnt_over = 0; cnt_diff = 0; maxd = 0
    x0, y0, x1, y1 = wa, ha, -1, -1; amap = []
    for y in range(ha):
        a = ra[y]; b = rb[y]
        if a == b and not want_map: continue
        orow = bytearray(wa * 4) if want_map else None
        if a == b:
            for x in range(wa): orow[x*4:x*4+4] = bytes((a[x*4]>>2, a[x*4+1]>>2, a[x*4+2]>>2, 255))
            amap.append(orow); continue
        for x in range(wa):
            i = x * 4
            dr = abs(a[i] - b[i]); dg = abs(a[i+1] - b[i+1]); db = abs(a[i+2] - b[i+2]); da = abs(a[i+3] - b[i+3])
            m = dr if dr > dg else dg
            if db > m: m = db
            if m or da:
                sq += dr*dr + dg*dg + db*db; sabs += dr + dg + db; sa_alpha += da
                if m: cnt_diff += 1
                if m > maxd: maxd = m
                if m > thresh:
                    cnt_over += 1
                    if x < x0: x0 = x
                    if x > x1: x1 = x
                    if y < y0: y0 = y
                    if y > y1: y1 = y
            if want_map:
                if m or da: orow[i:i+4] = bytes((min(255, max(m, da) * 4 + 40), 0, 0, 255))
                else: orow[i:i+4] = bytes((a[i]>>2, a[i+1]>>2, a[i+2]>>2, 255))
        if want_map: amap.append(orow)
    mse = sq / (3 * n); psnr = math.inf if mse == 0 else 10 * math.log10(255.0 * 255.0 / mse)
    return dict(psnr=psnr, mae=sabs / (3 * n), alpha_mae=sa_alpha / n, pct_over=100.0 * cnt_over / n, n_over=cnt_over,
                n_diff=cnt_diff, pct_diff=100.0 * cnt_diff / n, maxdiff=maxd, bbox=(x0, y0, x1, y1) if cnt_over else None), amap

def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('a'); ap.add_argument('b'); ap.add_argument('--exact', action='store_true', help='umbral 0: cualquier pixel distinto (RGB o alfa) falla')
    ap.add_argument('--thresh', type=int, default=24, help='N de "%% de pixeles con |d|>N" (defecto 24)')
    ap.add_argument('--diff', metavar='PNG', help='escribe el mapa de diferencias')
    ap.add_argument('--min-psnr', type=float); ap.add_argument('--max-pct', type=float, help='maximo %% permitido de pixeles con |d|>N')
    o = ap.parse_args(argv)
    try:
        wa, ha, ra = load(o.a); wb, hb, rb = load(o.b)
    except Exception as e:
        print('error=lectura', e); return 2
    if (wa, ha) != (wb, hb):
        print(f'error=tamanos_distintos a={wa}x{ha} b={wb}x{hb}'); return 2
    thresh = 0 if o.exact else o.thresh
    m, amap = compare(wa, ha, ra, rb, thresh, bool(o.diff))
    if o.diff: write_png(o.diff, wa, ha, amap)
    ps = 'inf' if m['psnr'] == math.inf else f"{m['psnr']:.3f}"
    print(f'size={wa}x{ha}'); print(f'psnr={ps}'); print(f"mae={m['mae']:.4f}"); print(f"alpha_mae={m['alpha_mae']:.4f}")
    print(f'thresh={thresh}'); print(f"pct_over={m['pct_over']:.4f}"); print(f"n_over={m['n_over']}"); print(f"n_diff={m['n_diff']}"); print(f"maxdiff={m['maxdiff']}")
    bb = m['bbox']; print('bbox=' + (f'x={bb[0]}..{bb[2]} y={bb[1]}..{bb[3]} (w={bb[2]-bb[0]+1} h={bb[3]-bb[1]+1})' if bb else 'none'))
    if o.diff: print(f'diff_png={o.diff}')
    ok = True
    if o.exact: ok = (m['n_diff'] == 0 and m['alpha_mae'] == 0)
    if o.min_psnr is not None and m['psnr'] < o.min_psnr: ok = False
    if o.max_pct is not None and m['pct_over'] > o.max_pct: ok = False
    print('RESULTADO=' + ('OK' if ok else 'FALLA')); return 0 if ok else 1

if __name__ == '__main__': sys.exit(main())
