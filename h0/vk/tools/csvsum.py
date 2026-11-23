#!/usr/bin/env python3
"""csvsum.py [T01] -- resume las lineas "[v9] f=N up=... dyn=... tot=... stalls=... passes=... ms=..." (tokens clave=valor) de un log,
o un CSV de V9_CSV (cabecera con nombres de columna). Solo stdlib.
Por clave numerica: n, min, media, p50, p95, max, ultimo y pendiente (unidades/frame, minimos cuadrados contra f; mide si
una cifra crece: T14 exige pendiente ~0 entre los frames 100 y 300). Sufijos admitidos en los valores: KB/MB/GB/ms/us/B (se quita la unidad).
Uso: csvsum.py FICHERO [--from F] [--to F] [--keys a,b,c] [--tsv]   (FICHERO '-' = stdin)"""
import sys, re, argparse
TOK = re.compile(r'([A-Za-z_][A-Za-z0-9_.]*)=(-?\d+(?:\.\d+)?(?:[eE][-+]?\d+)?)(?:KB|MB|GB|ms|us|B|%)?')
def parse(lines):
    rows = []
    i0 = next((i for i, l in enumerate(lines) if l.strip()), None)
    first = lines[i0] if i0 is not None else ''
    hdr = [h.strip() for h in first.strip().split(',')]
    # CSV solo si TODA la cabecera son identificadores ('Cargando mapa X, modo 1' no lo es)
    if i0 is not None and len(hdr) > 1 and all(re.fullmatch(r'[A-Za-z_][A-Za-z0-9_.]*', h) for h in hdr):
        for l in lines[i0 + 1:]:
            p = l.strip().split(',')
            if len(p) != len(hdr): continue
            try: rows.append({h: float(v) for h, v in zip(hdr, p)})
            except ValueError: pass
        return rows
    for l in lines:
        if not l.startswith('[v9]') or ' f=' not in l: continue    # solo lineas de frame (no el informe del perfil ni los avisos)
        d = {k: float(v) for k, v in TOK.findall(l)}
        if 'f' in d: rows.append(d)
    return rows
def pct(v, q): s = sorted(v); return s[min(len(s) - 1, int(q * (len(s) - 1) + 0.5))]
def slope(xs, ys):
    n = len(xs); 
    if n < 2: return 0.0
    mx = sum(xs) / n; my = sum(ys) / n; den = sum((x - mx) ** 2 for x in xs)
    return 0.0 if den == 0 else sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / den
def main(argv=None):
    ap = argparse.ArgumentParser(); ap.add_argument('file'); ap.add_argument('--from', dest='f0', type=float); ap.add_argument('--to', dest='f1', type=float)
    ap.add_argument('--keys'); ap.add_argument('--tsv', action='store_true'); o = ap.parse_args(argv)
    lines = (sys.stdin if o.file == '-' else open(o.file, errors='replace')).read().splitlines()
    rows = parse(lines)
    if o.f0 is not None: rows = [r for r in rows if r.get('f', 0) >= o.f0]
    if o.f1 is not None: rows = [r for r in rows if r.get('f', 0) <= o.f1]
    if not rows: print('sin lineas [v9] con f= en el rango'); return 1
    keys = [k for k in (o.keys.split(',') if o.keys else sorted({k for r in rows for k in r})) if k != 'f']
    fr = [r.get('f', i) for i, r in enumerate(rows)]
    print(f"lineas={len(rows)} frames={int(min(fr))}..{int(max(fr))}")
    hdr = ['clave', 'n', 'min', 'media', 'p50', 'p95', 'max', 'ultimo', 'pendiente/frame']; sep = '\t' if o.tsv else ' '
    out = [hdr]
    for k in keys:
        pts = [(r.get('f', i), r[k]) for i, r in enumerate(rows) if k in r]
        if not pts: continue
        x = [p[0] for p in pts]; v = [p[1] for p in pts]
        out.append([k, str(len(v)), f'{min(v):g}', f'{sum(v)/len(v):.6g}', f'{pct(v,.5):g}', f'{pct(v,.95):g}', f'{max(v):g}', f'{v[-1]:g}', f'{slope(x, v):.6g}'])
    if o.tsv: [print('\t'.join(r)) for r in out]
    else:
        w = [max(len(r[i]) for r in out) for i in range(len(hdr))]
        for r in out: print('  '.join(c.ljust(w[i]) if i == 0 else c.rjust(w[i]) for i, c in enumerate(r)))
    return 0
if __name__ == '__main__': sys.exit(main())
