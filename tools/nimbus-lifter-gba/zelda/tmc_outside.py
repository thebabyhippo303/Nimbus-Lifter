#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""BZME01: list the inventory tiles no set keys, with the reason each stays unreplaced (Marrow/OPUSB).

  tmc_outside.py ROM INV_DIR OUTDIR SET_DIR...

A tile is missing when its bytes (non-uniform) are in INV_DIR/tiles.tsv and in no SET_DIR/laid_tiles.txt. Reasons, in order:
  outside-class   classes gfx-unreferenced / alt-lang / demo: never loaded by the retail USA game, left unreplaced (gba #1079)
  foreign-text    sprite 322 button-text frames of the other languages: 131-146, 163-241 (English = gUnk_080C9044[1] = 146 + 1..16,
                  src/ui.c:783-787; gba #1085)
  no-frame        a sprite-sheet tile no frame uploads: not in any frame of sprites 0-328 (gSpritePtrs + gMoreSpritePtrs); a sprite's
                  frames run to the next sprite's frames table (gba #1102) or are named by its animations (0xFF = none)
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
OUTSIDE = {'gfx-unreferenced-tiles', 'alt-lang-tiles', 'demo-tiles'}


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

SP, FOL = 0x080029B4, 0x082F3D74
NS = (0x08003E44 - SP) // 16                                  # gSpritePtrs + gMoreSpritePtrs (sprite_ptrs.s:1620-1656)
L1 = [u32(FOL + 4 * k) for k in range(512)]; ST = sorted({x for x in L1 if x})
def nframes(s):
    if not L1[s]:
        return 0
    nx = [x for x in ST if x > L1[s]]; lim = nx[0] if nx else 1 << 32; k = 0
    while L1[s] + 4 * k < lim:
        v = u32(FOL + L1[s] + 4 * k)
        if v > L1[s]:
            lim = min(lim, v)
        k += 1
    return k
FRAMEPTRS = sorted({u32(SP + 16 * k + 4) for k in range(NS) if isrom(u32(SP + 16 * k + 4))})
inframe, foreign = set(), set()
for s in range(NS):
    a = SP + 16 * s; anims, frames, tiles = u32(a), u32(a + 4), u32(a + 8)
    if not (isrom(frames) and isrom(tiles)):
        continue
    nxt = min([x for x in FRAMEPTRS if x > frames] + [0x08132B30])
    frs = set(range(max(nframes(s), min((nxt - frames) // 4, (0xBC08 - L1[s]) // 4) if L1[s] else 0)))   # gba #1102
    for i in range(256 if isrom(anims) else 0):
        p = u32(anims + 4 * i)
        if not isrom(p):
            break
        for k in range(64):
            if u8(p + 4 * k) != 0xFF:
                frs.add(u8(p + 4 * k))
            if u8(p + 4 * k + 3) & 0x80:
                break
    for f in frs:
        nt, first = u8(frames + 4 * f), u16(frames + 4 * f + 2)
        ts = {rom[tiles + 32 * (first + k) - B:tiles + 32 * (first + k + 1) - B].hex() for k in range(nt)}
        (foreign if s == 322 and (131 <= f <= 146 or f >= 163) else inframe).update(ts)
foreign -= inframe

def reason(t):
    if cls[t] & OUTSIDE:
        return 'outside-class'
    if t in foreign:
        return 'foreign-text'
    if 'assets-obj-tiles' in cls[t] and t not in inframe:
        return 'no-frame'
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
