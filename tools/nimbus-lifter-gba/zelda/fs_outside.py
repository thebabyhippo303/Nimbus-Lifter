#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""AZLE01 Four Swords: list the inventory tiles no set keys, with the reason each stays unreplaced (Marrow/OPUSB).

  fs_outside.py ROM INV_DIR OUTDIR SET_DIR...

A tile is missing when its bytes (non-uniform) are in INV_DIR/tiles.tsv and in no SET_DIR/laid_tiles.txt. Reasons, in order:
  outside-class   every class of the tile is gfx-lz-tiles-unreferenced (Vellum #1120): no gGfxGroups (084297F8) record, palette-group entry, fixed-type record (0842AA54),
                  dynamic sheet (080034E8) or BG animation record (08138BB4) names it, and no aligned pointer or 24-bit gGfx offset to
                  it is in the cart outside data; never loaded by the retail USA game, left unreplaced (gba #1079)
  map-data        an object the inventory counts as tiles that is a BG map: 0844DD74 + 0x09EF24 (gfx group 5 -> 0202D910, 256 bytes of
                  u16 screen entries, palettes 4/5 naming tiles 0x20.. in runs; the same buffer gets gfx group 9's 0F41F4, the logo
                  screen that gfx group 4 loads to 0600E000; game_select.s:5136-5146 block-copies it); not graphics
  alt-lang        a tile only gfx group records of another language carry (ctrl & 0xF not 7, 15 or 1: e.g. ctrl 0xE = language > 1,
                  src/rom2.c:108-110, at 0852DF78); never loaded with gGameLanguage = 1 (gba #1079, Vellum #1120)
  overwritten     a tile of a gfx group record (gGfxGroups 084297F8, src/rom2.c:97-139) that, with gGameLanguage = 1 (src/main.c:57),
                  later records of the same group overwrite wherever it lands (e.g. gfx 28's 0998B4 under its ctrl-0xF records), in
                  every group: VRAM never holds it in the USA game (it survives only with language 0); left unreplaced (gba #1079)
  owned           anything else: a USA loader exists, not keyed yet (work list)
Output: OUTDIR/outside_tiles.tsv (tile, classes, reason), OUTDIR/outside.tsv (inventory object, class, missing tiles, reason counts).
"""
import collections, os, struct, sys

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); INV, OUT = sys.argv[2], sys.argv[3]
u8 = lambda a: rom[a - B]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
isrom = lambda v: B <= v < B + len(rom)
OUTSIDE = {'gfx-lz-tiles-unreferenced'}
MAPDATA = {0x084ECC98}


def nonuniform(t):
    """the coverage rule (tools/agb/kirby/coverage_a7k.py:21): an 8bpp tile is uniform when all its bytes are equal, a 4bpp tile when
    all its pixels (nibbles) are"""
    return len(set(t)) > 1 if len(t) == 64 else len({b & 15 for b in t} | {b >> 4 for b in t}) > 1


def lz77(at):
    if not isrom(at) or rom[at - B] != 0x10:
        return None
    at -= B; n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16; o = bytearray(); ip = at + 4
    while len(o) < n:
        fl = rom[ip]; ip += 1
        for b in range(8):
            if len(o) >= n:
                break
            if fl & (0x80 >> b):
                b0, b1 = rom[ip], rom[ip + 1]; ip += 2; d = (((b0 & 15) << 8) | b1) + 1
                for _ in range((b0 >> 4) + 3):
                    o.append(o[-d])
            else:
                o.append(rom[ip]); ip += 1
    return bytes(o[:n])


cls = collections.defaultdict(set)
for line in open(os.path.join(INV, 'tiles.tsv')):
    if not line.startswith('#'):
        c, t = line.rstrip('\n').split('\t'); cls[t].add(c)
laid = set()
for d in sys.argv[4:]:
    laid |= {l.strip() for l in open(os.path.join(d, 'laid_tiles.txt'))}
missing = {t for t in cls if t not in laid and nonuniform(bytes.fromhex(t))}

mapdata = set()
for line in open(os.path.join(INV, 'objects.tsv')):
    r = line.rstrip('\n').split('\t')
    if not line.startswith('#') and len(r) > 2 and int(r[1], 16) in MAPDATA:
        data = lz77(int(r[1], 16))
        mapdata |= {data[k:k + 32].hex() for k in range(0, len(data) - 31, 32)}


GFX, GFXGROUPS = 0x0844DD74, 0x084297F8
loaded_g, survived_g, otherlang_g = set(), set(), set()
for g in range(39):
    p = u32(GFXGROUPS + 4 * g); vram = bytearray(0x18000); has = bytearray(0x18000)
    for _ in range(64 if isrom(p) else 0):
        w0, dest, size = u32(p), u32(p + 4), struct.unpack_from('<i', rom, p + 8 - B)[0]; ctrl = (w0 >> 24) & 0xF
        if ctrl not in (7, 15, 1) and 0x06000000 <= dest < 0x06018000:
            src = GFX + (w0 & 0xFFFFFF); data = lz77(src) if size < 0 else bytes(rom[src - B:src - B + size])
            otherlang_g |= {data[k:k + 32].hex() for k in range(0, len(data) - 31, 32)} if data else set()
        if ctrl in (7, 15, 1) and 0x06000000 <= dest < 0x06018000:
            src = GFX + (w0 & 0xFFFFFF); data = lz77(src) if size < 0 else bytes(rom[src - B:src - B + size])
            if data:
                o = dest - 0x06000000; n = min(len(data), 0x18000 - o); vram[o:o + n] = data[:n]; has[o:o + n] = b'\1' * n
                loaded_g |= {data[k:k + 32].hex() for k in range(0, n - 31, 32)}
        if not (w0 >> 24) & 0x80:
            break
        p += 12
    survived_g |= {bytes(vram[k:k + 32]).hex() for k in range(0, 0x18000, 32) if has[k]}
overwritten = loaded_g - survived_g
altlang = otherlang_g - loaded_g


def reason(t):
    if cls[t] <= OUTSIDE:
        return 'outside-class'
    if t in mapdata and cls[t] <= {'gfx-ewram-data'}:
        return 'map-data'
    if t in altlang:
        return 'alt-lang'
    if t in overwritten:
        return 'overwritten'
    return 'owned'
why = {t: reason(t) for t in missing}
os.makedirs(OUT, exist_ok=True)
with open(os.path.join(OUT, 'outside_tiles.tsv'), 'w') as f:
    f.write('# tile\tclasses\treason\n')
    for t in sorted(missing):
        f.write('%s\t%s\t%s\n' % (t, ','.join(sorted(cls[t])), why[t]))
rows = []
for line in open(os.path.join(INV, 'objects.tsv')):
    r = line.rstrip('\n').split('\t')
    if line.startswith('#') or len(r) < 8 or not r[0].endswith('-tiles'):
        continue
    a = int(r[1], 16); data = lz77(a) if 'lz' in r[3].lower() else rom[a - B:a - B + int(r[2])]
    if not data:
        continue
    sz = 64 if '8bpp' in r[3] + r[7] else 32
    ts = {data[k:k + sz].hex() for k in range(0, len(data) - sz + 1, sz)} & missing
    if ts:
        c = collections.Counter(why[t] for t in ts)
        rows.append((r[0], r[1], len(ts), ' '.join('%s=%d' % kv for kv in sorted(c.items())), r[7][:120]))
with open(os.path.join(OUT, 'outside.tsv'), 'w') as f:
    f.write('# class\trom\tmissing tiles\treasons\tobject\n')
    for row in sorted(rows, key=lambda x: (-x[2], x[1])):
        f.write('%s\t%s\t%d\t%s\t%s\n' % row)
print('missing', len(missing), dict(collections.Counter(why.values())), 'objects', len(rows))
