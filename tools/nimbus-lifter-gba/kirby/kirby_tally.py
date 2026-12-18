#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01 graphics tally from the decoders' outputs (Marrow/OPUSB, count audit Vellum #556).

  kirby_tally.py ROM WORKDIR TOOLDIR

Counts per class: objects, 8x8 tiles (4bpp = 32 bytes, 8bpp = 64), distinct tiles (by bytes, within the class and over all classes),
palettes (16-colour banks), tilemaps. Sources: sprites/ranges.tsv + summary.json, bgs/bg_assets.tsv, streams/streams_classified.tsv,
TOOLDIR/rawgfx_ranges.tsv, helpbtn_ranges.tsv, TOOLDIR/mb_gfx.tsv. Decoding is the BIOS LZ77/RL rule; nothing is written but JSON.
"""
import json, os, struct, sys

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); W = sys.argv[2]; T = sys.argv[3]


def lz77(at):
    n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16; out = bytearray(); ip = at + 4
    while len(out) < n:
        fl = rom[ip]; ip += 1
        for b in range(8):
            if len(out) >= n:
                break
            if fl & (0x80 >> b):
                b0, b1 = rom[ip], rom[ip + 1]; ip += 2
                ln = (b0 >> 4) + 3; d = (((b0 & 15) << 8) | b1) + 1
                for _ in range(ln):
                    out.append(out[-d])
            else:
                out.append(rom[ip]); ip += 1
    return bytes(out[:n])


def rl(at):
    n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16; out = bytearray(); ip = at + 4
    while len(out) < n:
        f = rom[ip]; ip += 1
        if f & 0x80:
            out += bytes([rom[ip]]) * ((f & 0x7f) + 3); ip += 1
        else:
            k = (f & 0x7f) + 1; out += rom[ip:ip + k]; ip += k
    return bytes(out[:n])


def tiles(data, unit=32):
    return [data[i:i + unit] for i in range(0, len(data) - unit + 1, unit)]


allt = set(); res = {}
def add(cls, objs=0, tl=None, palettes=0, maps=0, extra=None):
    r = res.setdefault(cls, {'objects': 0, 'tiles': 0, 'distinct_tiles': set(), 'palettes': 0, 'tilemaps': 0})
    r['objects'] += objs; r['palettes'] += palettes; r['tilemaps'] += maps
    for t in tl or ():
        r['tiles'] += 1; r['distinct_tiles'].add(t); allt.add(t)
    if extra:
        r.update(extra)
# sprites: referenced 4bpp units; 8bpp past the pool end
sp = json.load(open(os.path.join(W, 'sprites', 'summary.json')))
for line in open(os.path.join(W, 'sprites', 'ranges.tsv')):
    s, l, k = line.split()[:3]
    if k == 'sprite-tiles':
        a = int(s, 16) - B
        add('sprites', 0, tiles(rom[a:a + int(l)]))
add('sprites', sp['animations'], None, sp['palettes'], 0, {'frames': sp['frame_records'], 'oam_pieces': sp['oam_pieces'],
    'scripts': sp['scripts'], 'tiles8_referenced': sp['tiles8_referenced'], 'tiles8_distinct': sp['tiles8_distinct'],
    'pool_unreferenced_tiles': sp['tile_pool_bytes_unreferenced'] // 32})
# backgrounds from the table walk
for line in open(os.path.join(W, 'bgs', 'bg_assets.tsv')):
    if line.startswith('#'):
        continue
    k, tb, i, p, rb, db, *_ = line.rstrip('\n').split('\t'); p = int(p, 16)
    if k == 'tileset':
        add('bg-tables', 1, tiles(lz77(p - B)))
    elif k.startswith('palette') and not k.endswith('shared'):
        add('bg-tables', 0, None, max(1, int(rb) // 32))
    elif k.startswith('tilemap') and not k.endswith('shared'):
        add('bg-tables', 0, None, 0, 1)
bgs = json.load(open(os.path.join(W, 'bgs', 'summary.json')))
add('bg-animated-tiles', bgs['fg_animations'], None, 0, 0, {'frames': bgs['fg_animation_frames']})
for line in open(os.path.join(W, 'bgs', 'ranges.tsv')):
    s, l, k = line.split()[:3]
    if k == 'bg-anim-tiles':
        a = int(s, 16) - B; add('bg-animated-tiles', 0, tiles(rom[a:a + 32]))
# compressed graphics outside the tables
for line in open(os.path.join(W, 'streams', 'streams_classified.tsv')):
    if line.startswith('#'):
        continue
    a, kind, dec, rb, cls, ev = line.rstrip('\n').split('\t')[:6]; a = int(a, 16)
    if not cls.startswith('gfx-'):
        continue
    data = lz77(a - B) if kind == 'lz77' else rl(a - B)
    if cls == 'gfx-bg-map':
        add('streams-' + cls[4:], 1, None, 0, 1)
    else:
        add('streams-' + cls[4:], 1, tiles(data))
# raw graphics (copy calls, DMA queue), help buttons, multiboot clients
for path, prefix in ((os.path.join(T, 'rawgfx_ranges.tsv'), 'raw'), (os.path.join(W, 'helpbtn_ranges.tsv'), 'raw'), (os.path.join(T, 'incbin_raw.tsv'), 'raw'), (os.path.join(T, 'mb_gfx.tsv'), 'multiboot')):
    seen = set()
    for line in open(path):
        if line.startswith('#'):
            continue
        f = line.rstrip('\n').split('\t'); a, l, k = int(f[0], 16), int(f[1]), f[2]
        if a in seen or k == 'gfx-table':
            continue
        seen.add(a)
        if 'palette' in k:
            add(prefix + '-palettes', 1, None, max(1, l // 32))
        elif 'map' in k:
            add(prefix + '-tilemaps', 1, None, 0, 1)
        elif prefix == 'multiboot' and len(f) > 5 and f[5] == 'rlun':
            add(prefix + '-rl-maps', 1, None, 0, 1)
        elif prefix == 'multiboot' and len(f) > 5 and f[5] == 'lz77':
            add(prefix + "-tiles", 1, tiles(lz77(a - B)))
        else:
            add(prefix + '-tiles', 1, tiles(rom[a - B:a - B + l]))
with open(os.path.join(W, 'tiles.tsv'), 'w') as f:      # every distinct 32-byte tile unit by class: the strict-coverage denominator (gba #832)
    f.write('# class\ttile (hex)\n')
    for k in sorted(res):
        for t in sorted(res[k]['distinct_tiles']):
            f.write('%s\t%s\n' % (k, t.hex()))
out = {}
for k, r in res.items():
    r = dict(r); r['distinct_tiles'] = len(r['distinct_tiles']); out[k] = r
tot = {'objects': sum(r['objects'] for r in out.values()), 'tiles': sum(r['tiles'] for r in out.values()),
       'distinct_tiles_all_classes': len(allt), 'palettes': sum(r['palettes'] for r in out.values()),
       'tilemaps': sum(r['tilemaps'] for r in out.values())}
out['TOTAL'] = tot
json.dump(out, open(os.path.join(W, 'tally.json'), 'w'), indent=1)
print(json.dumps(out, indent=1))
