#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A7KE01: classify the graphics-zone objects a7k_gfx.py could not explain, by their referrer in the knidl reference (Marrow/OPUSB).

  a7k_refclass.py KNIDL_DIR gfx/unfit.tsv OUT_open_ranges.tsv OUT_open_left.tsv

A source line that names the object decides: RequestCopy(2, X, ..) or BlendColors / ActorFlash*Palette / BossStartHitStun -> palette;
RequestCopy(1|3|4, X, VRAM ..) -> raw tiles (mode 3/4 into a screen block at BG+0xE000 or above -> map). A data record that points at it
decides by the field: TaskGfx {oam, palette, tiles} / tagged {oam|1, palette, tiles, palette2, tiles2}: field 0 -> OAM stream,
1/3 -> palette, 2 -> tiles (a 32-byte target or a gEnemyPaletteVariant record -> palette). Everything else is written to the left-over
list with the first referrer found, and stays unaccounted in the byte map.
"""
import collections, glob, os, re, sys

root, unfit, out_ranges, out_left = sys.argv[1:5]
rows = [l.rstrip('\n').split('\t')[:3] for l in open(unfit) if not l.startswith('#')]
names = {r[2] for r in rows}
uses = collections.defaultdict(list)
for p in glob.glob(os.path.join(root, 'src', '**', '*.c'), recursive=True):
    for i, l in enumerate(open(p, errors='replace').read().split('\n')):
        for n in set(re.findall(r'\b(g\w+)\b', l)) & names:
            uses[n].append((os.path.relpath(p, root), i + 1, l.strip()))
owners = collections.defaultdict(list)
for p in glob.glob(os.path.join(root, 'data', '*.s')):
    owner = None; idx = 0
    for l in open(p):
        m = re.match(r'^(\w+):\s*$', l)
        if m:
            owner = m.group(1); idx = 0; continue
        m2 = re.match(r'\s*\.incbin\s+"baserom.gba",\s*0x[0-9A-Fa-f]+,\s*0x([0-9A-Fa-f]+)', l)
        if m2:
            idx += int(m2.group(1), 16) // 4; continue
        m = re.match(r'\s*\.word\s+(\w+)', l)
        if m:
            if m.group(1) in names:
                owners[m.group(1)].append((owner, idx))
            idx += 1
out = []; left = []
for a, s, n in rows:
    s = int(s); k = None; why = ''
    for p, ln, l in uses[n]:
        m = re.search(r'RequestCopy\(\s*(\d+)\s*,\s*[^,]*\b' + n + r'\b[^,]*,\s*([^,]+),', l)
        if m:
            mode, dst = int(m.group(1)), m.group(2); hexes = re.findall(r'0x([0-9A-Fa-f]+)', dst)
            if mode == 2 or 'Palette' in dst:
                k = 'palette'
            elif mode in (3, 4) and 'BG' in dst and hexes and int(hexes[-1], 16) >= 0xE000:
                k = 'map'
            else:
                k = 'raw-tiles'
            why = '%s:%d %s' % (p, ln, l[:100]); break
        if re.search(r'(BlendColors|ActorFlash\w*Palette|BossStartHitStun)\([^;]*\b' + n + r'\b', l):
            k = 'palette'; why = '%s:%d %s' % (p, ln, l[:100]); break
    if k is None:
        for owner, idx in owners[n]:
            if idx in (1, 3):
                k = 'palette'; why = 'field %d of record %s (palette)' % (idx, owner); break
            if idx == 2:
                k = 'palette' if (s <= 32 or 'PaletteVariant' in (owner or '')) else 'raw-tiles'
                why = 'field 2 of record %s' % owner; break
            if idx == 0:
                k = 'oam'; why = 'field 0 of record %s (oamTemplate)' % owner; break
    if k is None:
        why = ('%s:%d %s' % uses[n][0]) if uses[n] else ('word %d of %s' % (owners[n][0][1], owners[n][0][0]) if owners[n] else 'no referrer')
        left.append((a, s, n, why[:160])); continue
    cls = {'palette': 'gfx-palette-ref', 'raw-tiles': 'gfx-raw-tiles-ref', 'oam': 'gfx-oam-ref', 'map': 'gfx-map-ref'}[k]
    out.append((a, s, cls, why, s // 32 if k == 'raw-tiles' else 0, max(1, s // 32) if k == 'palette' else 0))
with open(out_ranges, 'w') as f:
    f.write('# rom\tbytes\tclass\tevidence\ttiles\tpalettes\n')
    for r in out:
        f.write('%s\t%d\t%s\t%s\t%d\t%d\n' % r)
with open(out_left, 'w') as f:
    f.write('# rom\tbytes\tlabel\tchecked: no format, consumer table or referrer explains it\n')
    for r in left:
        f.write('%s\t%d\t%s\t%s\n' % r)
print(collections.Counter(r[2] for r in out), 'left', len(left), sum(r[1] for r in left))
