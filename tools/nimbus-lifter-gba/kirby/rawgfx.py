#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01 raw (uncompressed) graphics: every copy call in the katam source whose source is a ROM symbol and whose destination is VRAM or
palette RAM (Marrow/OPUSB, count audit Vellum #556). Static pointer tables (static const u8 *sX[N] = { gA, gB, ... }) are expanded from
their initialisers. A symbol's address comes from the label map or from its name (gUnk_XXXXXXXX). Size: the call's size expression when it
evaluates; when the source adds a variable offset (sX[lang] + type * 0x100) the whole object up to the next symbol is the graphic.

  rawgfx.py KATAM_ROOT copycalls.tsv LABELS.tsv STREAM_STARTS.txt OUT_RANGES.tsv

Extents stop at the next label or the next BIOS stream start (INCBIN objects in C files have no label). Symbols inside index brackets
are indices, not sources. A palette load whose size does not evaluate takes the extent capped at 512 bytes (one full palette RAM bank).
Objects reached through a variable offset in a per-language table span to the next entry of that table (the table's own spacing).

Run on the source text only (no ROM): prints each object and writes ROM ranges in --regions form (class gfx-raw-<dest>).
"""
import bisect, collections, os, re, sys

root, calls, labels_path, starts_path, out = sys.argv[1:6]
labels = {}
for line in open(labels_path):
    a, n = line.split(); labels[n] = int(a, 16)
addrs = sorted(set(labels.values()) | {int(l, 16) for l in open(starts_path) if l.strip()})
def addr_of(sym):
    if sym in labels:
        return labels[sym]
    m = re.fullmatch(r'gUnk_(08[0-9A-F]{6})', sym)
    return int(m.group(1), 16) if m else None
def extent(a):
    i = bisect.bisect_right(addrs, a); return addrs[i] - a if i < len(addrs) else None
tables = {}
import glob
for path in glob.glob(os.path.join(root, 'src', '**', '*.[ch]'), recursive=True):
    text = open(path, errors='replace').read()
    for m in re.finditer(r'static const [^;=]*?\b(s[A-Z][A-Za-z0-9_]*)\s*(?:\[[^\]]*\]\s*)+=\s*\{([^;]*?)\};', text, re.S):
        tables[m.group(1)] = re.findall(r'\b(g[A-Z][A-Za-z0-9_]*)\b', m.group(2))
# declared sizes: extern/const T name[A][B]... with numeric dimensions
declared = {}
ELEM = {'u8': 1, 's8': 1, 'u16': 2, 's16': 2, 'u32': 4, 's32': 4}
for path in glob.glob(os.path.join(root, 'src', '**', '*.[ch]'), recursive=True) + glob.glob(os.path.join(root, 'include', '**', '*.h'), recursive=True):
    for m in re.finditer(r'\bconst\s+(u8|s8|u16|s16|u32|s32)\s+(g[A-Za-z0-9_]+)((?:\s*\[\s*(?:0x[0-9A-Fa-f]+|[0-9]+)\s*\])+)', open(path, errors='replace').read()):
        size = ELEM[m.group(1)]
        for d in re.findall(r'\[\s*(0x[0-9A-Fa-f]+|[0-9]+)\s*\]', m.group(3)):
            size *= int(d, 0)
        declared[m.group(2)] = max(size, declared.get(m.group(2), 0))
CONST = {'TILE_SIZE_4BPP': '32', 'TILE_SIZE_8BPP': '64', 'sizeof(u16)': '2', 'sizeof(u32)': '4', 'sizeof(u8)': '1'}
def evaluate(e):
    for k, v in CONST.items():
        e = e.replace(k, v)
    if not re.fullmatch(r'[0-9xXa-fA-F\s\*\+\-\(\)]+', e):
        return None
    try:
        return int(eval(e, {'__builtins__': {}}))
    except Exception:
        return None
objs = {}   # addr -> (size, class, evidence, symbol)
for line in open(calls):
    loc, fn, cls, syms, src, size = (line.rstrip('\n').split('\t') + [''] * 6)[:6]
    if cls in ('ram', 'oam'):
        continue
    if re.search(r'gUnk_082D7850|gRoomTiledBGs|gForeground|gSourcePalettes', src):
        continue        # tables walked by kirby_bgs.py / RAM
    n = evaluate(size)
    variable = bool(re.search(r'\+\s*[^0-9\s]', src.split(']')[-1])) if ']' in src else bool(re.search(r'\+\s*[a-z]', src))
    outer = re.sub(r'\[[^\[\]]*\]', '[]', re.sub(r'\[[^\[\]]*\]', '[]', src))   # drop index contents (two levels)
    for s in re.findall(r'\b([gs][A-Z][A-Za-z0-9_]*)\b', outer):
        if s not in syms.split():
            continue
        targets = tables.get(s, [s])
        tad = sorted({addr_of(t) for t in targets if addr_of(t)})
        spacing = collections.Counter(b - a for a, b in zip(tad, tad[1:])).most_common(1)
        for t in targets:
            a = addr_of(t)
            if a is None or a < 0x0815BDD8:
                continue
            if variable and len(tad) > 1:
                nxt = [x for x in tad if x > a]
                sz = (nxt[0] - a) if nxt else spacing[0][0]
            elif n is not None and not variable:
                sz = 2 * n if fn.startswith('Load') else n
                nxt = [x for x in tad if x > a]
                if len(tad) > 1 and nxt:
                    sz = min(sz, nxt[0] - a)      # a table entry never runs into the next entry of the same table
            else:
                sz = extent(a)
                if sz is not None and cls == 'palette':
                    sz = min(sz, 512)
            if sz is None:
                continue
            sz = max(sz, declared.get(t, 0))
            old = objs.get(a)
            if not old or sz > old[0]:
                objs[a] = (sz, 'gfx-raw-' + ('palette' if cls == 'palette' else 'map' if cls == 'bg-map' else 'tiles'), loc, t)
# gHelpMenuButtonTileAddresses (pause_help.c:26-29,145): 4 x {const u32 *tiles; u32 *tilesVram}, 0x400 bytes each; resolved on the ROM
objs.pop(addr_of('gHelpMenuButtonTileAddresses'), None)
with open(out, 'w') as f:
    f.write('# rom\tbytes\tclass\tsymbol\tevidence\n')
    for a in sorted(objs):
        sz, cls, loc, t = objs[a]
        f.write('%08x\t%d\t%s\t%s\t%s\n' % (a, sz, cls, t, loc))
c = collections.Counter(); b = collections.Counter()
for sz, cls, loc, t in objs.values():
    c[cls] += 1; b[cls] += sz
for k in sorted(c):
    print(k, c[k], 'objects', b[k], 'bytes')
