#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""ref_render.py LOG FIRST LAST RAM OUT.png: an offline reference picture of the axis-aligned textured quads among plan-log
draws FIRST..LAST (SAGAS_PLAN_LOG + SAGAS_PLAN_LOG_DUMP=FIRST-LAST), from their dumped vertices (position, texcoord), konst
K0, blend factors and the textures decoded from a guest RAM snapshot (NIMBUS_RAM_SNAP): I4, C4, C8 (RGB5A3 / RGB565 / IA8
palettes), RGBA8, CMPR. One-stage konst x texture TEV only (other draws are skipped and listed). Pictures in the quads'
own 640x448 space, nearest sampling. For checking what a frame should show when the renderer shows something else."""
import re, struct, subprocess, sys
from PIL import Image
log, lo, hi, ramf, out = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4], sys.argv[5]
ram = open(ramf, 'rb').read()
DEC = __file__.rsplit('/', 1)[0] + '/plan_dump_decode.py'
def x3(v): return (v << 5) | (v << 2) | (v >> 1)
def tlut_color(fmt, v):
    if fmt == 0:   # IA8
        return (v & 255,) * 3 + (v >> 8,)
    if fmt == 1:   # RGB565
        r, g, b = (v >> 11) & 31, (v >> 5) & 63, v & 31; return ((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2), 255)
    if v & 0x8000:
        r, g, b = (v >> 10) & 31, (v >> 5) & 31, v & 31; return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 255)
    return (((v >> 8) & 15) * 17, ((v >> 4) & 15) * 17, (v & 15) * 17, x3((v >> 12) & 7))
def decode(addr, fmt, w, h, tl):
    px = {}
    if fmt == 14:
        def c565(c): r, g, b = (c >> 11) & 31, (c >> 5) & 63, c & 31; return ((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2))
        o = addr
        for ty in range(0, h, 8):
            for tx in range(0, w, 8):
                for sb in range(4):
                    a, b = struct.unpack_from('>HH', ram, o); t0, t1 = c565(a), c565(b)
                    pal = [t0 + (255,), t1 + (255,)]
                    pal += ([tuple((5 * p + 3 * q) // 8 for p, q in zip(t0, t1)) + (255,), tuple((3 * p + 5 * q) // 8 for p, q in zip(t0, t1)) + (255,)]
                            if a > b else [tuple((p + q) // 2 for p, q in zip(t0, t1)) + (255,), tuple((p + q) // 2 for p, q in zip(t0, t1)) + (0,)])
                    for y in range(4):
                        bits = ram[o + 4 + y]
                        for x in range(4): px[(tx + (sb & 1) * 4 + x, ty + (sb >> 1) * 4 + y)] = pal[(bits >> (6 - 2 * x)) & 3]
                    o += 8
        return px
    tw, th = {0: (8, 8), 8: (8, 8), 9: (8, 4), 6: (4, 4)}[fmt]
    o = addr
    for ty in range(0, h, th):
        for tx in range(0, w, tw):
            if fmt == 6:
                for i in range(16):
                    a_, r = ram[o + 2 * i], ram[o + 2 * i + 1]; g, b = ram[o + 32 + 2 * i], ram[o + 33 + 2 * i]
                    px[(tx + i % 4, ty + i // 4)] = (r, g, b, a_)
                o += 64; continue
            for i in range(tw * th):
                x, y = tx + i % tw, ty + i // tw
                if fmt in (0, 8): n = (ram[o + i // 2] >> (4 if i % 2 == 0 else 0)) & 15
                else: n = ram[o + i]
                if fmt == 0: px[(x, y)] = (n * 17,) * 4
                else:
                    ta, tf = tl
                    px[(x, y)] = tlut_color(tf, struct.unpack_from('>H', ram, ta + 2 * n)[0])
            o += 32
    return px
raw = {}
cur = None
for line in open(log):
    if line.startswith('D '): cur = int(line.split()[1]); raw[cur] = ''
    elif line.startswith('C '): cur = None
    elif cur is not None: raw[cur] += line
img = Image.new('RGBA', (640, 448), (0, 0, 0, 255)); P = img.load()
for n in range(lo, hi + 1):
    o = subprocess.run([sys.executable, DEC, log, str(n)], capture_output=True, text=True).stdout
    m = re.search(r'fixed: cull=\d+ ztest=\d+ zfunc=\d+ zupd=\d+ blend=(\d) sub=\d src=(\d) dst=(\d)', o)
    if not m: continue
    blend, src, dst = map(int, m.groups())
    tev = re.search(r'tev\[0\] C: a=(\w+) b=(\w+) c=(\w+) d=(\w+)', o)
    t = re.search(r'tex has=1 addr=(\w+) size=\d+ fmt=(\d+) (\d+)x(\d+)', o)
    tl = re.search(r'primary data=\d available=\d+ content=\w+ tlut has=1 addr=(\w+) fmt=(\d+)', raw.get(n, ''))
    stride = int(re.search(r' s=(\d+)', o).group(1)); nv = int(re.search(r' n=(\d+)', o).group(1))
    if not (tev and tev.groups() == ('zero', 'konst', 'texc', 'zero') and t and stride == 24 and nv == 4):
        print(n, 'skipped (not a one-stage konst x texture quad)'); continue
    k = tuple(map(int, re.search(r'kcolors\s+\[\((\d+), (\d+), (\d+), (\d+)\)', o).groups()))
    vs = [tuple(map(float, re.findall(r'-?[\d.]+(?:e-?\d+)?', l.split(' ', 2)[2])[:6])) for l in o.splitlines() if re.match(r'^ v\d', l)]
    addr, fmt, w, h = int(t.group(1), 16), int(t.group(2)), int(t.group(3)), int(t.group(4))
    tex = decode(addr, fmt, w, h, (int(tl.group(1), 16), int(tl.group(2))) if tl else None)
    xs = [v[0] for v in vs]; ys = [v[1] for v in vs]
    x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
    s_at = {round(v[0], 1): v[4] for v in vs}; t_at = {round(v[1], 1): v[5] for v in vs}
    sx0, sx1 = s_at[round(x0, 1)], s_at[round(x1, 1)]; ty0, ty1 = t_at[round(y0, 1)], t_at[round(y1, 1)]
    drawn = 0
    for py in range(max(0, int(y0 + 0.5)), min(448, int(y1 + 0.5))):
        tt = ty0 + (py + 0.5 - y0) / (y1 - y0) * (ty1 - ty0)
        for pxx in range(max(0, int(x0 + 0.5)), min(640, int(x1 + 0.5))):
            ss = sx0 + (pxx + 0.5 - x0) / (x1 - x0) * (sx1 - sx0)
            c = tex.get((min(w - 1, max(0, int(ss * w))), min(h - 1, max(0, int(tt * h)))), (0, 0, 0, 0))
            r, g, b, a = (k[0] * c[0] // 255, k[1] * c[1] // 255, k[2] * c[2] // 255, k[3] * c[3] // 255)
            d = P[pxx, py]
            if blend and src == 4 and dst == 5: f = a / 255; P[pxx, py] = tuple(int(f * s + (1 - f) * q) for s, q in zip((r, g, b), d[:3])) + (255,)
            elif blend and src == 4 and dst == 1: f = a / 255; P[pxx, py] = tuple(min(255, int(f * s + q)) for s, q in zip((r, g, b), d[:3])) + (255,)
            else: P[pxx, py] = (r, g, b, 255)
            drawn += a > 0
    print(n, f'tex {fmt} {w}x{h} @{addr:08x} k={k} blend {src}/{dst} box x {x0:.0f}..{x1:.0f} y {y0:.0f}..{y1:.0f}: {drawn} px with alpha > 0')
img.save(out)
