#!/usr/bin/env python3
"""Estadistica de un PNG de captura (colores dominantes y media): png_stats.py a.png"""
import sys, collections
sys.path.insert(0, __import__('os').path.dirname(__file__))
import importlib.util
spec = importlib.util.spec_from_file_location('cp', __import__('os').path.join(__import__('os').path.dirname(__file__), 'check_png.py')); cp = importlib.util.module_from_spec(spec); src = open(spec.origin).read().split('def main')[0]; exec(src, cp.__dict__); load = cp.load
w, h, rows = load(sys.argv[1]); c = collections.Counter(); s = [0, 0, 0]
for y in range(0, h, 4):
    r = rows[y]
    for x in range(0, w, 4):
        p = tuple(r[x*4:x*4+3]); c[(p[0] >> 4, p[1] >> 4, p[2] >> 4)] += 1
        for i in range(3): s[i] += p[i]
n = sum(c.values()); print(f'{w}x{h} media RGB=({s[0]//n},{s[1]//n},{s[2]//n}) colores(16 niveles)={len(c)}'); print(c.most_common(4))
