#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A Link to the Past (AZLE01 USA): list the inventory tiles no set keys, with the reason each stays unreplaced (Marrow/OPUSB).

  alttp_outside.py ROM INV_DIR OUTDIR SET_DIR...

A tile is missing when its bytes (non-uniform) are in INV_DIR/tiles.tsv and in no SET_DIR/laid_tiles.txt. A reason applies to a tile only
when no inventory object (INV_DIR/objects.tsv) holding it is owned (alt-lang wins over no-pointer when both hold it) (a tile any live object also holds stays 'owned'; Vellum
gba #1120):
  no-pointer   the object's address is in no aligned u32 anywhere in the cart (the unnamed aux sheets 0823482C..0828A7E0)
  alt-lang     the object is reached only by language-indexed tables at slots other than language 1 (0822B9E4 x3, 0822B9C8, 0822B4E0,
               0816BE94; not in the BG / OBJ sheet tables 0822B150 / 0822B324), or is a stream the code loads for another language only:
               save-error tiles 083B0F1C (language 0; sub_080697D8 rom3.s:22790), fonts 083B6358 / 083BBF58 / 083BC758 / 083BCF58
               (languages 0 / 3-6; src/interface.c:72-88)
  owned        anything else: a USA loader exists, not keyed yet (work list)
Output: OUTDIR/outside_tiles.tsv (tile, classes, reason), OUTDIR/outside.tsv (object, class, missing tiles, reason counts).
"""
import collections, os, struct, sys

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); INV, OUT = sys.argv[2], sys.argv[3]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]


def lz77(at):
    at -= B
    if rom[at] != 0x10:
        return None
    n = int.from_bytes(rom[at + 1:at + 4], 'little'); o = bytearray(); ip = at + 4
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
nonuni = lambda t: len(set(t)) > 1 if len(t) == 64 else len({b & 15 for b in t} | {b >> 4 for b in t}) > 1
missing = {t for t in cls if t not in laid and nonuni(bytes.fromhex(t))}

LANG_TABLES = ((0x0822B9E4, 21, 3), (0x0822B9C8, 7, 1), (0x0822B4E0, 7, 1), (0x0816BE94, 7, 1))
slots = collections.defaultdict(set)
for t, n, per in LANG_TABLES:
    for k in range(n):
        slots[u32(t + 4 * k)].add(k // per)
live = {u32(0x0822B150 + 4 * k) for k in range(117)} | {u32(0x0822B324 + 4 * k) for k in range(118)}
OTHER_LANG = {0x083B0F1C, 0x083B6358, 0x083BBF58, 0x083BC758, 0x083BCF58}


def obj_reason(a):
    p = struct.pack('<I', a); i = rom.find(p); ptr = False
    while i >= 0 and not ptr:
        ptr = i % 4 == 0; i = rom.find(p, i + 1)
    if not ptr:
        return 'no-pointer'
    if a in OTHER_LANG or (a in slots and a not in live and 1 not in slots[a]):
        return 'alt-lang'
    return 'owned'


holders = collections.defaultdict(set); objrows = []
for line in open(os.path.join(INV, 'objects.tsv')):
    f = line.rstrip('\n').split('\t')
    if line.startswith('#') or len(f) < 4 or not f[0].endswith('tiles'):
        continue
    a = int(f[1], 16); data = lz77(a) if 'LZ' in f[3].upper() else rom[a - B:a - B + int(f[2])]
    if not data:
        continue
    sz = 64 if '8bpp' in line else 32; r = obj_reason(a)
    ts = {data[k:k + sz].hex() for k in range(0, len(data) - sz + 1, sz)}
    for t in ts & missing:
        holders[t].add(r)
    objrows.append((f[0], f[1], r, ts & missing, f[-1][:100]))
def tile_reason(rs):
    if not rs or 'owned' in rs:
        return 'owned'
    return 'alt-lang' if 'alt-lang' in rs else 'no-pointer'
why = {t: tile_reason(holders[t]) for t in missing}
os.makedirs(OUT, exist_ok=True)
with open(os.path.join(OUT, 'outside_tiles.tsv'), 'w') as f:
    f.write('# tile\tclasses\treason\n')
    for t in sorted(missing):
        f.write('%s\t%s\t%s\n' % (t, ','.join(sorted(cls[t])), why[t]))
with open(os.path.join(OUT, 'outside.tsv'), 'w') as f:
    f.write('# class\trom\tobject reason\tmissing tiles\treasons\tobject\n')
    for c, a, r, ts, lab in sorted(objrows, key=lambda x: -len(x[3])):
        if ts:
            cc = collections.Counter(why[t] for t in ts)
            f.write('%s\t%s\t%s\t%d\t%s\t%s\n' % (c, a, r, len(ts), ' '.join('%s=%d' % kv for kv in sorted(cc.items())), lab))
print('missing', len(missing), dict(collections.Counter(why.values())))
