#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01 level data: everything the room-indexed tables reach (Marrow/OPUSB, count audit Vellum #556).

  kirby_level.py ROM LABELS.tsv OUT_RANGES.tsv

Roots are the tables the katam source indexes by room (grep of src for [gRoomProps[..].field], [roomId], [currentRoom]):
gRoomProps (983 x 0x28, include/data.h:430-453), gSolidityMaps, gLevelObjLists, gUnk_08D63C28 (LevelInfo_1E8), gUnk_08D640A4,
gUnk_08D6CD0C. From each root, ROM words inside an object that equal a decomp label exactly (an object start; a word that only
looks like an address into the middle of something is not followed) lead to further objects (depth <= 4); an object
spans from its label to the next label (the decomp's object boundaries). Graphics and streams are claimed before this pass in the
ledger, so a byte only falls here if nothing else explained it. Class: level-data.
"""
import bisect, struct, sys

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); n = len(rom)
labels = {}
for line in open(sys.argv[2]):
    a, nm = line.split(); labels[int(a, 16)] = nm
la = sorted(labels); byname = {v: k for k, v in labels.items()}
def obj(a):
    i = bisect.bisect_right(la, a) - 1
    if i < 0:
        return None
    end = la[i + 1] if i + 1 < len(la) else B + n
    return la[i], end
ROOTS = ['gRoomProps', 'gSolidityMaps', 'gLevelObjLists', 'gUnk_08D63C28', 'gUnk_08D640A4', 'gUnk_08D6CD0C']
seen = {}; todo = [(byname[r], 0, r) for r in ROOTS]
while todo:
    a, d, why = todo.pop()
    o = obj(a)
    if not o or o[0] in seen or o[0] < 0x0815BDD8:
        continue
    lo, hi = o
    if hi - lo > 0x40000:          # a label followed by a huge gap is not one object: stop at the next stream/label we can prove
        hi = lo + 0x40000
    seen[lo] = (hi - lo, why)
    if d >= 4:
        continue
    for p in range(lo - lo % 4, min(hi, B + n - 3), 4):
        v = struct.unpack_from('<I', rom, p - B)[0]
        if v >= 0x0815BDD8 and v in labels:
            todo.append((v, d + 1, why))
with open(sys.argv[3], 'w') as f:
    f.write('# rom\tbytes\tclass\troot\n')
    for lo in sorted(seen):
        f.write('%08x\t%d\tlevel-data\t%s\n' % (lo, seen[lo][0], seen[lo][1]))
print('objects', len(seen), 'bytes', sum(v[0] for v in seen.values()))
