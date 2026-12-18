#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""AZLE01 ALttP: the pinned (LUT1) originals as the game shows them under brightness tables 0 and 2, for the pack builder's
--alias-root (Marrow/OPUSB, Vellum gba #1350, Texel #1351/#1355).

  alttp_lut_alias.py ROM OUT PINNED_ROOT LUT0_RUN...

The game converts every BGR555 colour through one of three per-channel tables, 0822BE66 + 64 n (alttp_engine_map.md; the brightness byte
03000007 picks n; 1 = normal). The pinned renders used table 1, which sends 26-31 to 31, so a pinned picture cannot be turned into
another table's. Table 0 is the identity: alttp_render_bg.py / alttp_render_obj.py run with ALTTP_LUT=0 draw the source colours, and
from those both table 1 and table 2 follow exactly, per channel (c5 = v >> 3, back as (c << 3) | (c >> 2)).

For every PNG of the LUT0 runs: its table-1 picture is named as the renderers name files (sha1 of the RGBA bytes, 16 hex); when that
name is a pinned file (PINNED_ROOT/<set>/<dir>/<name>), the LUT0 picture is written to OUT/lut0/<set>/<dir>/<name> and its table-2
picture to OUT/lut2/<set>/<dir>/<name>, with LAYOUT rows at the pinned file's cells and keys recomputed (FNV-1a 64, transparent zeroed,
blocks of fewer than two colours skipped). The pinned name ties each alias to its master; the LUT0 runs may draw more than the pins
(their extra pictures are not used). OUT/report.tsv lists per pinned set the files matched and the ones no run produced.
"""
import hashlib, os, struct, sys
import numpy as np
from PIL import Image

rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[2]; PIN = sys.argv[3]; RUNS = sys.argv[4:]
lut = [[struct.unpack_from('<H', rom, 0x0822BE66 - 0x08000000 + 64 * n + 2 * k)[0] for k in range(32)] for n in range(3)]
assert lut[0] == list(range(32)), 'table 0 is not the identity'
expand = lambda c: (c << 3) | (c >> 2)
MAP = {n: np.array([expand(lut[n][v >> 3]) for v in range(256)], np.uint8) for n in (1, 2)}
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1


def fnv(b):
    h = OFF
    for x in b:
        h = ((h ^ x) * PR) & MASK
    return h or 1


def table(img, n):
    out = img.copy(); out[..., :3] = MAP[n][img[..., :3]]; out[img[..., 3] == 0] = 0
    return out


# pinned files: name -> [(set, dir)], and their LAYOUT cells
pinned, cells = {}, {}
for s in sorted(os.listdir(PIN)):
    sd = os.path.join(PIN, s)
    if not os.path.isdir(sd):
        continue
    for dp, _, fs in os.walk(sd):
        rel = os.path.relpath(dp, sd)
        for f in fs:
            if f.endswith('.png'):
                pinned.setdefault(f, []).append((s, rel))
        if 'LAYOUT.tsv' in fs:
            for l in open(os.path.join(dp, 'LAYOUT.tsv')):
                if l[0] != '#' and l.strip():
                    n, x, y, _ = l.split('\t')
                    cells.setdefault((s, rel, n), []).append((int(x), int(y)))
done = set(); extra = 0
for run in RUNS:
    for dp, _, fs in os.walk(run):
        for f in fs:
            if not f.endswith('.png'):
                continue
            img0 = np.array(Image.open(os.path.join(dp, f)).convert('RGBA'))
            assert all(((v >> 3) << 3 | (v >> 5)) == v for v in np.unique(img0[..., :3]).tolist()), 'not a 5-bit render: ' + f
            name = hashlib.sha1(table(img0, 1).tobytes()).hexdigest()[:16] + '.png'
            if name not in pinned:
                extra += 1
                continue
            for s, rel in pinned[name]:
                if (s, rel, name) in done:
                    continue
                done.add((s, rel, name))
                for n, im in ((0, img0), (2, table(img0, 2))):
                    d = os.path.join(OUT, 'lut%d' % n, s, rel); os.makedirs(d, exist_ok=True)
                    Image.fromarray(im, 'RGBA').save(os.path.join(d, name))
                    with open(os.path.join(d, 'LAYOUT.tsv'), 'a') as lay:
                        if lay.tell() == 0:
                            lay.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
                        for x, y in cells.get((s, rel, name), []):
                            blk = im[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
                            if blk.shape[:2] == (8, 8) and len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                                lay.write('%s\t%d\t%d\t%016x\n' % (name, x, y, fnv(blk.tobytes())))
with open(os.path.join(OUT, 'report.tsv'), 'w') as fo:
    fo.write('# set\tpinned_pngs\tmatched\tmissing (first 5)\n')
    for s in sorted({s for v in pinned.values() for s, _ in v}):
        allf = {(s, r, n) for n, v in pinned.items() for s2, r in v if s2 == s}
        got = allf & done
        miss = sorted(allf - done)
        fo.write('%s\t%d\t%d\t%s\n' % (s, len(allf), len(got), ' '.join('%s/%s' % (r, n) for _, r, n in miss[:5])))
print('matched %d pinned files, %d run pictures not pinned' % (len(done), extra), file=sys.stderr)
