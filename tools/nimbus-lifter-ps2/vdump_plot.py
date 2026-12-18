#!/usr/bin/env python3
"""vdump_plot.py: read the [vd] lines that NIMBUS_PS2_VDUMP=<start>:<vblank> writes (ps2_vu1.c, dev builds) and rebuild the
primitives the GS would assemble from them, the same way ps2_gs.c add_vertex does (PRIM write resets the queue; list/sprite/
point fill and reset; strips shift; fans keep vertex 0; a vertex with ADC set completes nothing).

  python3 -I vdump_plot.py ERR_TXT OUT.png [--xyoff X Y] [--size W H] [--top N]

Prints per-PRIM counts, the RGBA alpha histogram, and the N longest/thinnest triangles (the ones that read as "rays"); draws
every assembled triangle outline into OUT.png (colour = vertex colour, the long thin ones in red). Coordinates are the raw GS
12.4 values in pixels before XYOFFSET; pass the game's XYOFFSET (pixels) with --xyoff (UN5 fight: 1728 1808 -> see [vd] a+d
reg 18 lines, or the pass list). Needs Pillow."""
import re, sys, math, argparse
from collections import Counter

ap = argparse.ArgumentParser()
ap.add_argument('err'); ap.add_argument('out')
ap.add_argument('--xyoff', nargs=2, type=float, default=None)
ap.add_argument('--size', nargs=2, type=int, default=[640, 448])
ap.add_argument('--top', type=int, default=15)
a = ap.parse_args()

PRIMN = ['point', 'line', 'linestrip', 'tri', 'tristrip', 'trifan', 'sprite', '7']
tris, sprites, prims, alphas, adcs = [], [], Counter(), Counter(), Counter()
xyoff = a.xyoff
prim, q, rgba = 0, [], (128, 128, 128, 128)
kicks = 0
for line in open(a.err, errors='replace'):
    if not line.startswith('[vd]'): continue
    s = line[4:].strip()
    if s.startswith('kick'): kicks += 1; continue
    m = re.match(r'tag nloop (\d+) eop (\d+) pre (\d+) prim ([0-9a-f]+)', s)
    if m:
        if m.group(3) == '1': prim = int(m.group(4), 16) & 7; q = []
        continue
    m = re.match(r'prim ([0-9a-f]+)', s)
    if m: prim = int(m.group(1), 16) & 7; q = []; continue
    m = re.match(r'rgbaq (\w+) (\w+) (\w+) (\w+)', s)
    if m: rgba = tuple(int(x, 16) for x in m.groups()); continue
    m = re.match(r'a\+d reg (\w+) data (\w+)', s)
    if m:
        reg, d = int(m.group(1), 16), int(m.group(2), 16)
        if reg == 0x00: prim = d & 7; q = []
        elif reg in (0x18, 0x19) and xyoff is None: xyoff = [(d & 0xFFFF) / 16.0, ((d >> 32) & 0xFFFF) / 16.0]
        continue
    m = re.match(r'xyz.\s+([-\d.]+)\s+([-\d.]+) z (\w+) adc (\d)', s)
    if not m: continue
    v = (float(m.group(1)), float(m.group(2)), rgba); adc = m.group(4) == '1'
    prims[PRIMN[prim]] += 1; alphas[rgba[3] >> 4 << 4] += 1; adcs[adc] += 1
    if prim in (3, 6, 0, 1):
        q.append(v); need = {3: 3, 6: 2, 0: 1, 1: 2}[prim]
        if len(q) == need:
            if not adc and prim == 3: tris.append((q[0], q[1], q[2]))
            if not adc and prim == 6: sprites.append((q[0], q[1]))
            q = []
    elif prim in (4, 5):
        if len(q) < 3: q.append(v)
        elif prim == 5: q = [q[0], q[2], v]
        else: q = [q[1], q[2], v]
        if len(q) == 3 and not adc: tris.append(tuple(q))
    else:
        q = (q + [v])[-2:]

ox, oy = xyoff if xyoff else (0.0, 0.0)
def shape(t):
    p = [(v[0] - ox, v[1] - oy) for v in t]
    e = [math.dist(p[i], p[(i + 1) % 3]) for i in range(3)]
    area = abs((p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * (p[1][1] - p[0][1])) / 2
    longest = max(e); thin = longest * longest / (area + 1e-6)
    return longest, thin, p
print(f'kicks {kicks}  xyoffset {xyoff}  vertices by prim {dict(prims)}  ADC {dict(adcs)}')
print(f'alpha (high nibble) histogram {dict(sorted(alphas.items()))}')
print(f'assembled: {len(tris)} triangles, {len(sprites)} sprites')
ranked = sorted(((shape(t), t) for t in tris), key=lambda x: -x[0][0])
for (longest, thin, p), t in ranked[:a.top]:
    print(f'  long {longest:8.1f}px thin {thin:9.1f}  ' + '  '.join(f'({x:7.1f},{y:7.1f})' for x, y in p) + f'  rgba {t[0][2]}')
try:
    from PIL import Image, ImageDraw
except ImportError:
    sys.exit('Pillow missing: no picture')
W, H = a.size; im = Image.new('RGB', (W, H), (255, 255, 255)); d = ImageDraw.Draw(im)
cut = ranked[min(len(ranked) - 1, a.top - 1)][0][0] if ranked else 1e9
for (longest, thin, p), t in ranked[::-1]:
    c = (220, 0, 0) if longest >= cut else tuple(int(x) for x in t[0][2][:3])
    d.polygon(p, outline=c)
for s0, s1 in sprites:
    d.rectangle([min(s0[0], s1[0]) - ox, min(s0[1], s1[1]) - oy, max(s0[0], s1[0]) - ox, max(s0[1], s1[1]) - oy], outline=(0, 0, 220))
im.save(a.out); print('wrote', a.out)
