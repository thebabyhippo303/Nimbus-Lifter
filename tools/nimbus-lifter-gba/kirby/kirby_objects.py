#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01: one row per graphics object of the inventory, for the pack builder and the audit (Marrow/OPUSB). ROM offsets only, no bytes.

  kirby_objects.py ROM WORKDIR TOOLDIR OUT.tsv

Columns: class, rom, rom_bytes, format (lz77/rl/raw/sprite-pool), decoded_bytes, tiles (32-byte units), palette, owner/evidence.
Sprite rows: palette = every palette the same animation script loads, as ROM:colours@offset (offset into the object's 16-colour slot);
the evidence carries the layout (the frame ids the script shows, the anim's frame records and OAM pieces). BG rows: the palette of the
same table entry. Sources: sprites/ranges.tsv + the animation scripts (each -1 tile load with
the -2 palette loads of the same script), bgs/bg_assets.tsv (tileset, palette and map of the same table entry), streams_classified.tsv,
rawgfx_ranges.tsv, helpbtn_ranges.tsv, incbin_raw.tsv, mb_gfx.tsv.
"""
import collections, os, struct, sys

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); W, T, OUT = sys.argv[2], sys.argv[3], sys.argv[4]
w = lambda a: struct.unpack_from('<I', rom, a - B)[0]
s32 = lambda a: struct.unpack_from('<i', rom, a - B)[0]
rows = []
# sprites: walk the scripts again for (tile load, palettes of the same script)
HDR = 0x083b909c; A, Bt, C, P, Tp, S = (w(HDR + 4 * i) for i in range(6)); N = (w(Bt) - A) // 4
LEN = {-1: 3, -2: 3, -5: 2, -6: 3, -7: 2, -8: 3, -10: 4, -11: 2, -12: 2}
seen = set()
vstarts = sorted({w(A + 4 * k) for k in range(N)})
for i in range(N):
    va = w(A + 4 * i); x = va; scripts = []
    vend = next((q for q in vstarts if q > va), A)   # the array ends at the next animation's array (or the A table)
    while x < vend:
        v = w(x)
        if not (0x083b90b4 <= v < A and v % 4 == 0):
            break
        x += 4
        c = v; loads = []; pals = set(); frames = []
        for _ in range(4096):
            op = s32(c)
            if op >= 0:
                frames.append(w(c + 4)); c += 8; continue
            if op in (-3, -4, -9) or op not in LEN:
                break
            if op == -1:
                loads.append((s32(c + 4), w(c + 8) & (0x7ff if s32(c + 4) >= 0 else 0x3ff)))   # 11-bit count for 4bpp (handler 0x08155370)
            elif op == -2:
                # handler 0x08155400: source P + 32*[+4], u16 [+8] colours, u8 [+0xa] insert offset (+ the object's palette slot * 16)
                pals.add((w(c + 4), struct.unpack_from('<H', rom, c + 8 - B)[0], rom[c + 10 - B]))
            c += 4 * LEN[op]
        scripts.append((v, loads, pals, frames))
    sibling = set().union(*(sc[2] for sc in scripts)) if scripts else set()   # palettes any variant of this animation loads
    for v, loads, pals, frames in scripts:
        for idx, cnt in loads:
            key = (idx, cnt)
            if key in seen:
                continue
            seen.add(key)
            lo = Tp + 32 * idx if idx >= 0 else (S + ((idx << 6) & 0xffffffff)) & 0xffffffff
            nb = cnt * (32 if idx >= 0 else 64)
            fmt = lambda ps: ';'.join('%08x:%d@%d' % (P + 32 * pi, n, off) for pi, n, off in sorted(ps))
            palstr = fmt(pals) or (fmt(sibling) + ' (CANDIDATES from sibling variants of the same animation; which one is active is unproven: treat as unbound)' if sibling else 'none in this animation')
            fr = sorted({f for f in frames if f != 0xffffffff})
            layout = 'frames %s of anim %d (12-byte records at %08x, OAM pieces at %08x)' % (','.join(map(str, fr[:24])) + ('...' if len(fr) > 24 else ''),
                                                                                         i, w(Bt + 4 * i), w(C + 4 * i))
            rows.append(('sprite-tiles' + ('' if idx >= 0 else '-8bpp'), lo, nb, 'sprite-pool', nb, nb // 32,
                         palstr, 'animation %d script %08x; layout: %s' % (i, v, layout)))
rows.append(('sprite-palettes', P, Tp - P, 'raw', Tp - P, 0, '483 palettes of 32 bytes', 'sprite header 083b909c +0x0c'))
# backgrounds: entries of the tables, tileset + palette + map of the same entry
ent = collections.defaultdict(dict)
for line in open(os.path.join(W, 'bgs', 'bg_assets.tsv')):
    if line.startswith('#'):
        continue
    k, tb, i, p, rb, db, lab = (line.rstrip('\n').split('\t') + [''])[:7]
    ent[(tb, int(i))][k.split(' ')[0]] = (int(p, 16), int(rb), int(db))
for (tb, i), d in sorted(ent.items()):
    pal = d.get('palette') or d.get('palette-shared')
    palstr = '%08x' % pal[0] if pal else ''
    for k, (p, rb, db) in d.items():
        if k.endswith('shared') or not rb:
            continue
        cls = {'tileset': 'bg-tiles', 'palette': 'bg-palette', 'palette-anim': 'bg-palette-anim', 'tilemap': 'bg-map', 'tilemap-lz77': 'bg-map'}.get(k, 'bg-' + k)
        fmt = 'lz77' if k in ('tileset', 'tilemap-lz77') else 'raw'
        rows.append((cls, p, rb, fmt, db, db // 32 if cls == 'bg-tiles' else 0, palstr, '%s[%d]' % (tb, i)))
for line in open(os.path.join(W, 'bgs', 'ranges.tsv')):
    s0, l, k = line.split()[:3]
    if k == 'bg-anim-tiles':
        rows.append(('bg-anim-tiles', int(s0, 16), 32, 'raw', 32, 1, 'the area palette (gForegroundPalettes)', 'gForegroundInfo animated tiles'))
for line in open(os.path.join(W, 'streams', 'streams_classified.tsv')):
    if line.startswith('#'):
        continue
    a, kind, dec, rb, cls, ev = line.rstrip('\n').split('\t')[:6]
    if cls.startswith('gfx-'):
        rows.append((cls[4:], int(a, 16), int(rb), kind, int(dec), int(dec) // 32 if 'tiles' in cls else 0, '', ev))
for path in (os.path.join(T, 'rawgfx_ranges.tsv'), os.path.join(W, 'helpbtn_ranges.tsv'), os.path.join(T, 'incbin_raw.tsv'), os.path.join(T, 'mb_gfx.tsv')):
    for line in open(path):
        if line.startswith('#'):
            continue
        f = line.rstrip('\n').split('\t'); a, l, k = int(f[0], 16), int(f[1]), f[2]
        if k == 'gfx-table' or not l:
            continue
        comp = f[5] if len(f) > 5 and f[5] in ('rlun', 'lz77') else ''    # multiboot client streams: RLUnCompVram maps, LZ77 tilesets
        dec = (rom[a - B + 1] | rom[a - B + 2] << 8 | rom[a - B + 3] << 16) if comp else l
        rows.append((k.replace('gfx-', ''), a, l, {'rlun': 'rl', 'lz77': 'lz77'}.get(comp, 'raw'), dec,
                     dec // 32 if 'tiles' in k else 0, '', ' '.join(f[3:])[:160]))
with open(OUT, 'w') as f:
    f.write('# rows can overlap (several sprite tile loads share pool ranges; two help buttons share one tile block): tally.json counts each tile once\n')
    f.write('# B8KE01 graphics objects (ROM offsets only). class\trom\trom_bytes\tformat\tdecoded_bytes\ttiles\tpalette\towner_evidence\n')
    for r in sorted(rows, key=lambda r: (r[0], r[1])):
        f.write('%s\t%08x\t%d\t%s\t%d\t%d\t%s\t%s\n' % r)
c = collections.Counter(r[0] for r in rows); t = collections.Counter()
for r in rows:
    t[r[0]] += r[5]
for k in sorted(c):
    print('%-22s %6d objects %7d tiles' % (k, c[k], t[k]))
print('rows', len(rows))
