#!/usr/bin/env python3 -I
"""Verificador independiente (solo stdlib): decodifica un PNG RGBA8 y cuenta pixeles distintos de un color. Uso: verify_png.py f.png W H R G B A
(El criterio formal usa tools/pngdiff.py --exact de T01; esto es el equivalente minimo para T00.)"""
import sys, zlib, struct
p, W, H = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); want = bytes(int(x) for x in sys.argv[4:8])
d = open(p, 'rb').read(); assert d[:8] == b'\x89PNG\r\n\x1a\n'
pos, idat, hdr = 8, b'', None
while pos < len(d):
    n, t = struct.unpack('>I4s', d[pos:pos+8]); body = d[pos+8:pos+8+n]; pos += 12 + n
    if t == b'IHDR': hdr = struct.unpack('>IIBBBBB', body)
    if t == b'IDAT': idat += body
assert hdr[:2] == (W, H) and hdr[2] == 8 and hdr[3] == 6, hdr
raw = zlib.decompress(idat); stride = W * 4 + 1; bad = 0
for y in range(H):
    row = raw[y*stride:(y+1)*stride]; assert row[0] == 0; px = row[1:]
    bad += sum(1 for x in range(W) if px[x*4:x*4+4] != want) if px != want * W else 0
print(f"{p}: {W}x{H}, pixeles distintos de {tuple(want)}: {bad}"); sys.exit(1 if bad else 0)
