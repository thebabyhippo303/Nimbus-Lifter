#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Static graphics inventory of a Sonic Advance engine ROM (Sonic Advance 1, 2, 3: ASOE78, A2NE78, B3SE78). Reads the ROM only.

  agb_sat_inventory.py ROM OUTDIR --engine 1|2|3 [--sprite-tables ADDR] [--tilemaps ADDR]

Formats are the SAT-R decompilations' (github.com/SAT-R/sa2 @2dd3f17: include/core.h SpriteTables/ACmd_*, include/tilemap.h
Tilemap/MapHeader, src/sprite.c UpdateSpriteAnimation and animCmd_*, src/background.c UpdateBgAnimationTiles; SA3 @88e8e9c:
include/sprite.h SpriteOffset2, src/sprite.c frameNum>>28 == 1 tile lists through SpriteTables.unk18). The method is Taiketsu's
(static-decode/FORMAT.md): find the table the loader reads, walk every entry, count what it names, list what it does not.

  sprites   gSpriteTables {animations, dimensions, oamData, palettes, tiles_4bpp, tiles_8bpp[, unk18 (SA3)]}: every animation id,
            every variant script walked command by command (GetTiles -1, GetPalette -2, JumpBack -3, End -4, Sfx -5, Hitbox -6,
            Translate -7, -8, SetIdAndVariant -9, -10, Priority -11, OamOrder -12; ShowFrame = delay >= 0, frame index); a script ends
            at -3, -4 or -9. Every frame record (SpriteOffset 12 B; SA3 also SpriteOffset2 16 B), its OAM pieces (6 B each), the tile
            ranges and palette colours the scripts load.
  tilemaps  gTilemaps (array of Tilemap*): every record, its tileset (tilesSize, plus (animFrameCount-1) * animTileSize of animated
            frames after it), palette (palLength colours), map (xTiles*yTiles u16, or the 12x12 metatile array of a stage layer whose
            record is the head of a MapHeader: metatileMap mapWidth*mapHeight u16).
Outputs in OUTDIR: summary.json, anims.tsv, frames.tsv, tileloads.tsv, palettes.tsv, tilemaps.tsv, tilesets.tsv, regions.tsv
(rom offset, bytes, class, owner: every ROM range this walk explains, for agb_rom_inventory.py's byte accounting).
Taught by SABA (Quill/OPUSC, GBA sweep 2026-12-01).
"""
import argparse, bisect, collections, hashlib, json, os, struct, sys

B = 0x08000000
CMD_WORDS = {-1: 3, -2: 3, -3: 2, -4: 1, -5: 2, -6: 3, -7: 2, -8: 3, -9: 2, -10: 4, -11: 2, -12: 2}
END_CMDS = (-3, -4, -9)


def lz77_decode(b, at):
    """BIOS LZ77 (type 0x10) stream at file offset 'at': returns (decoded bytes, stream length in bytes)."""
    if b[at] != 0x10:
        raise ValueError('no LZ77 header at %x' % at)
    n = b[at + 1] | b[at + 2] << 8 | b[at + 3] << 16
    out = bytearray(); ip = at + 4
    while len(out) < n:
        fl = b[ip]; ip += 1
        for k in range(8):
            if len(out) >= n:
                break
            if fl & (0x80 >> k):
                b0, b1 = b[ip], b[ip + 1]; ip += 2
                ln = (b0 >> 4) + 3; d = (((b0 & 15) << 8) | b1) + 1
                for _ in range(ln):
                    out.append(out[-d])
            else:
                out.append(b[ip]); ip += 1
    return bytes(out[:n]), ip - at


class Rom:
    """An image (the cartridge, or a program/payload decompressed from it) at its load address 'base'."""
    def __init__(self, path=None, data=None, base=B):
        self.b = data if data is not None else open(path, 'rb').read(); self.n = len(self.b); self.base = base

    def ok(self, a, size=4):
        return self.base <= a and a - self.base + size <= self.n

    def ptr(self, v):
        return v is not None and self.base <= v < self.base + self.n

    def u32(self, a):
        return struct.unpack_from('<I', self.b, a - self.base)[0] if self.ok(a) else None

    def s32(self, a):
        v = self.u32(a)
        return v - (1 << 32) if v is not None and v >= 1 << 31 else v

    def u16(self, a):
        return struct.unpack_from('<H', self.b, a - self.base)[0] if self.ok(a, 2) else None

    def s16(self, a):
        v = self.u16(a)
        return v - (1 << 16) if v is not None and v >= 1 << 15 else v

    def u8(self, a):
        return self.b[a - self.base] if self.ok(a, 1) else None

    def raw(self, a, n):
        return self.b[a - self.base:a - self.base + n]


class Regions:
    """Every ROM range the walk explains, with a class; overlaps between different classes are reported, never silently merged."""
    def __init__(self):
        self.rows = []

    def add(self, a, n, cls, owner=''):
        if n > 0:
            self.rows.append((a, n, cls, owner))

    def write(self, path):
        with open(path, 'w') as f:
            f.write('# rom_address\tbytes\tclass\towner\n')
            for a, n, c, o in sorted(self.rows):
                f.write('%08x\t%d\t%s\t%s\n' % (a, n, c, o))

    def merged(self):
        """bytes per class with overlaps of the same class counted once; cross-class overlaps returned separately."""
        lab = {}
        per = collections.Counter(); clash = collections.Counter()
        ev = sorted(self.rows)
        by = collections.defaultdict(list)
        for a, n, c, o in ev:
            by[c].append((a, a + n))
        spans = {}
        for c, iv in by.items():
            iv.sort(); out = []
            for s, e in iv:
                if out and s <= out[-1][1]:
                    out[-1][1] = max(out[-1][1], e)
                else:
                    out.append([s, e])
            spans[c] = out; per[c] = sum(e - s for s, e in out)
        allv = sorted((s, e, c) for c, iv in spans.items() for s, e in iv)
        end = 0; endc = None
        for s, e, c in allv:
            if s < end and c != endc:
                clash[(endc, c)] += min(e, end) - s
            if e > end:
                end, endc = e, c
        return per, clash, spans


def find_sprite_tables(rom, engine):
    """Candidates: ROM words (literals) that point at a struct of 6 (7 for SA3) ROM pointers whose first three are arrays of the same
    number N >= 100 of ROM-or-NULL pointers (dimensions = oamData = N, animations >= N). Returns [(address, N, [literal sites])]."""
    lit = collections.defaultdict(list)
    for o in range(0, rom.n - 3, 4):
        v = struct.unpack_from('<I', rom.b, o)[0]
        if rom.ptr(v) and v % 4 == 0:
            lit[v].append(rom.base + o)
    nf = 7 if engine == 3 else 6
    out = []
    for a, sites in lit.items():
        f = [rom.u32(a + 4 * k) for k in range(nf)]
        if not all(rom.ptr(x) and x % 4 == 0 for x in f):
            continue
        runs = []
        for k in range(3):
            n = 0
            while n < 5000 and (rom.ptr(rom.u32(f[k] + 4 * n)) or rom.u32(f[k] + 4 * n) == 0):
                n += 1
            runs.append(n)
        # dimensions and oamData have one entry per animation id; the animations array may be followed by more pointers (SA3: 1531 vs 1524)
        if runs[1] >= 100 and runs[1] == runs[2] and runs[0] >= runs[1]:
            out.append((a, runs[1], sites))
    return out


def walk_script(rom, sc, engine):
    """One variant script: returns (commands [(addr, op, args)], length in bytes, error or None)."""
    cmds = []; c = sc
    for _ in range(20000):
        op = rom.s32(c)
        if op is None:
            return cmds, c - sc, 'runs off the ROM'
        if op >= 0:
            idx = rom.s32(c + 4)
            cmds.append((c, 'frame', (op, idx))); c += 8
            continue
        if op not in CMD_WORDS:
            return cmds, c - sc, 'unknown command %d at %08x' % (op, c)
        args = tuple(rom.s32(c + 4 * k) for k in range(1, CMD_WORDS[op]))
        cmds.append((c, op, args)); c += 4 * CMD_WORDS[op]
        if op in END_CMDS:
            return cmds, c - sc, None
    return cmds, c - sc, 'no end in 20000 commands'


def sprites(rom, ST, engine, regs, out):
    nf = 7 if engine == 3 else 6
    f = [rom.u32(ST + 4 * k) for k in range(nf)]
    anim_t, dim_t, oam_t, pal_b, t4, t8 = f[:6]
    unk18 = f[6] if engine == 3 else None
    N = 0
    while all(rom.ptr(rom.u32(t + 4 * N)) or rom.u32(t + 4 * N) == 0 for t in (anim_t, dim_t, oam_t)):
        N += 1
    regs.add(ST, 4 * nf, 'sprite-tables', 'SpriteTables')
    for t, nm in ((anim_t, 'animations'), (dim_t, 'dimensions'), (oam_t, 'oamData')):
        regs.add(t, 4 * N, 'sprite-pointer-arrays', nm)
    anims = [rom.u32(anim_t + 4 * a) for a in range(N)]
    dims = [rom.u32(dim_t + 4 * a) for a in range(N)]
    oams = [rom.u32(oam_t + 4 * a) for a in range(N)]
    # stops for the variant arrays: every variant array start and every table start (Tern's error #618: the last array ran on into the next table)
    stops = set(x for x in anims if x) | {anim_t, dim_t, oam_t, pal_b, t4, t8, ST} | set(x for x in dims if x) | set(x for x in oams if x)
    if unk18:
        stops.add(unk18)
    stops_sorted = sorted(stops)
    var_arrays = {}
    for a, va in enumerate(anims):
        if not va or va in var_arrays:
            continue
        v = []
        i = bisect.bisect_right(stops_sorted, va); lim = stops_sorted[i] if i < len(stops_sorted) else rom.base + rom.n
        while va + 4 * len(v) < lim and rom.ptr(rom.u32(va + 4 * len(v))):
            v.append(rom.u32(va + 4 * len(v)))
        var_arrays[va] = v
    # walk scripts
    # a variant whose script pointer is the start of a variant array is an empty script (SA1 decomp anim_0031__v0_l1[] = {}, placed at
    # anim_0031 itself): the engine would read the array as commands; it is never walked as a script
    scripts = {}; empty_scripts = set()
    for va, v in var_arrays.items():
        for sc in v:
            if sc in var_arrays:
                empty_scripts.add(sc); scripts[sc] = ([], 0, None)
            elif sc not in scripts:
                scripts[sc] = walk_script(rom, sc, engine)
    script_starts = set(scripts)
    # a variant array entry that is not a script start of a well-formed script would show as an error below
    tiles4 = collections.Counter(); tiles8 = collections.Counter(); colours = collections.Counter()
    loads = collections.Counter()      # (depth, first tile, count) -> uses
    palloads = collections.Counter()   # (palId, numColors, insertOffset) -> uses
    frames = {}                        # (anim, frame index) -> first (variant, script)
    setid = collections.Counter(); errors = []
    anim_rows = []
    nvar_total = 0; ncmd = collections.Counter()
    owners = collections.defaultdict(set)   # script -> anim ids that own it
    for a, va in enumerate(anims):
        if not va:
            anim_rows.append((a, 0, 0, 0, 0, 0)); continue
        v = var_arrays[va]; nvar_total += len(v)
        nfr = set()
        for vi, sc in enumerate(v):
            owners[sc].add(a)
            cmds, ln, err = scripts[sc]
            if err:
                errors.append('anim %d variant %d script %08x: %s' % (a, vi, sc, err))
            cur_t = None; cur_p = None
            for addr, op, args in cmds:
                ncmd[op] += 1
                if op == 'frame':
                    d, idx = args
                    if idx != -1:
                        frames.setdefault((a, idx), (vi, sc, cur_t, cur_p)); nfr.add(idx)
                elif op == -1:
                    ti, nt = args
                    if ti >= 0:
                        tiles4.update(range(ti, ti + nt)); loads[(4, ti, nt)] += 1
                    else:
                        tj = ti & 0x7fffffff; tiles8.update(range(tj, tj + nt)); loads[(8, tj, nt)] += 1
                    cur_t = (4 if ti >= 0 else 8, ti & 0x7fffffff, nt)
                elif op == -2:
                    pid = args[0] & 0xffffffff; nc = args[1] & 0xffff; ins = (args[1] >> 16) & 0xffff
                    colours.update(range(pid * 16, pid * 16 + nc)); palloads[(pid, nc, ins)] += 1; cur_p = (pid, nc, ins)
                elif op == -9:
                    setid[(args[0] & 0xffff, (args[0] >> 16) & 0xffff)] += 1
        anim_rows.append((a, va, len(v), len(nfr), dims[a] or 0, oams[a] or 0))
    for va, v in var_arrays.items():
        regs.add(va, 4 * len(v), 'sprite-variant-arrays', '')
    for sc, (cmds, ln, err) in scripts.items():
        regs.add(sc, ln, 'sprite-scripts', ','.join(str(x) for x in sorted(owners[sc])[:4]))
    # frames: SA1/SA2 dims[a][idx] 12 B; SA3 idx>>28 == 0: 12 B records, == 1: 16 B records (SpriteOffset2, tile list in unk18)
    frame_rows = []; bad = []; oam_pieces = 0; oam_set = set(); list_tiles4 = collections.Counter(); list_tiles8 = collections.Counter(); list_entries = 0
    dim_used = collections.defaultdict(list); oam_used = collections.defaultdict(list)
    for (a, idx), (vi, sc, ct, cp) in sorted(frames.items()):
        base = dims[a]
        if not base:
            bad.append((a, idx, 'NULL dimensions')); continue
        form = (idx >> 28) & 0xf if idx >= 0 else 0
        k = idx & 0x0fffffff
        if engine == 3 and form == 1:
            d = base + 16 * k; size = 16
        elif form == 0:
            d = base + 12 * k; size = 12
        else:
            bad.append((a, idx, 'frame form %d' % form)); continue
        if not rom.ok(d, size):
            bad.append((a, idx, 'record %08x outside the ROM' % d)); continue
        dim_used[base].append((d, size))
        oi = (rom.u16(d) & 0x3fff) if engine == 3 else rom.u8(d + 1)
        ns, w, h = rom.u16(d + 2), rom.u16(d + 4), rom.u16(d + 6)
        oa = oams[a]
        if oa and ns:
            oam_used[oa].append((oa + 6 * oi, 6 * ns)); oam_pieces += ns
            oam_set.update(range(oa + 6 * oi, oa + 6 * (oi + ns), 6))
        tl = ''
        if size == 16:
            uc = rom.u32(d + 12); li = uc & 0xffffff; cnt = uc >> 24; list_entries += cnt
            ents = [rom.s32(unk18 + 4 * (li + j)) for j in range(cnt)]
            for e in ents:
                if e >= 0:
                    list_tiles4[e] += 1
                else:
                    list_tiles8[e & 0x7fffffff] += 1
            regs.add(unk18 + 4 * li, 4 * cnt, 'sprite-tile-lists', 'anim %d' % a)
            tl = '%d@%d' % (cnt, li)
        frame_rows.append((a, idx, d, size, oi, ns, w, h, rom.s16(d + 8), rom.s16(d + 10), ct, cp, tl))
    for base, recs in dim_used.items():
        for d, size in recs:
            regs.add(d, size, 'sprite-frames', '')
    for oa, recs in oam_used.items():
        for s, n in recs:
            regs.add(s, n, 'sprite-oam', '')
    tiles4.update(list_tiles4); tiles8.update(list_tiles8)
    n4 = max(tiles4) + 1 if tiles4 else 0
    n8 = max(tiles8) + 1 if tiles8 else 0
    ncol = max(colours) + 1 if colours else 0
    regs.add(t4, 32 * n4, 'sprite-tiles-4bpp', 'gObjTiles_4bpp')
    if n8:
        regs.add(t8, 64 * n8, 'sprite-tiles-8bpp', 'gObjTiles_8bpp')
    regs.add(pal_b, 2 * ncol, 'sprite-palettes', 'gSpritePalettes')
    def gaps(used, total):
        g = []; a = 0
        while a < total:
            if a in used:
                a += 1; continue
            b = a
            while b < total and b not in used:
                b += 1
            g.append((a, b)); a = b
        return g
    g4 = gaps(tiles4, n4); g8 = gaps(tiles8, n8); gc = gaps(colours, ncol)
    d4 = len(set(rom.raw(t4 + 32 * i, 32) for i in range(n4)))
    d4u = len(set(rom.raw(t4 + 32 * i, 32) for i in tiles4))
    d8 = len(set(rom.raw(t8 + 64 * i, 64) for i in range(n8)))
    npal = (ncol + 15) // 16
    dpal = len(set(rom.raw(pal_b + 32 * p, 32) for p in range(npal)))
    # outputs
    with open(os.path.join(out, 'anims.tsv'), 'w') as fo:
        fo.write('# anim\tvariant_array\tvariants\tframes\tdimensions\toamData\n')
        for a, va, nv, nfr, da, oa in anim_rows:
            fo.write('%d\t%08x\t%d\t%d\t%08x\t%08x\n' % (a, va, nv, nfr, da, oa))
    with open(os.path.join(out, 'frames.tsv'), 'w') as fo:
        fo.write('# anim\tframe\trecord\tbytes\toamIndex\tpieces\twidth\theight\toffsetX\toffsetY\ttiles(depth,first,count)\tpalette(id,colours,insert)\ttile_list\n')
        for row in frame_rows:
            fo.write('%d\t%d\t%08x\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%s\t%s\t%s\n' % row)
    with open(os.path.join(out, 'tileloads.tsv'), 'w') as fo:
        fo.write('# depth\tfirst_tile\tcount\trom_address\tuses\n')
        for (dp, ti, nt), u in sorted(loads.items()):
            fo.write('%d\t%d\t%d\t%08x\t%d\n' % (dp, ti, nt, (t4 + 32 * ti) if dp == 4 else (t8 + 64 * ti), u))
    with open(os.path.join(out, 'palettes.tsv'), 'w') as fo:
        fo.write('# palId\tcolours\tinsert\trom_address\tuses\n')
        for (pid, nc, ins), u in sorted(palloads.items()):
            fo.write('%d\t%d\t%d\t%08x\t%d\n' % (pid, nc, ins, pal_b + 32 * pid, u))
    s = {'sprite_tables': '%08x' % ST, 'animations': '%08x' % anim_t, 'dimensions': '%08x' % dim_t, 'oamData': '%08x' % oam_t,
         'palettes': '%08x' % pal_b, 'tiles_4bpp': '%08x' % t4, 'tiles_8bpp': '%08x' % t8, 'unk18': ('%08x' % unk18) if unk18 else None,
         'animation_ids': N, 'animation_ids_null': sum(1 for x in anims if not x), 'variant_arrays': len(var_arrays),
         'variants': nvar_total, 'scripts_distinct': len(scripts) - len(empty_scripts), 'empty_scripts_aliasing_a_variant_array': len(empty_scripts), 'script_errors': errors[:50], 'script_error_count': len(errors),
         'commands': {str(k): v for k, v in ncmd.items()}, 'frames_referenced': len(frames), 'frames_bad': [list(x) for x in bad[:50]],
         'frames_bad_count': len(bad), 'frames_16B_tile_list_form': sum(1 for r in frame_rows if r[3] == 16), 'tile_list_entries': list_entries,
         'oam_pieces_per_frame_sum': oam_pieces, 'oam_pieces_distinct': len(oam_set),
         'frame_records_distinct': len(set(r[2] for r in frame_rows)),
         'tiles4_bank_by_references': n4, 'tiles4_referenced': len([t for t in tiles4 if t < n4]), 'tiles4_unreferenced': sum(b - a for a, b in g4),
         'tiles4_unreferenced_runs': ['%d-%d' % (a, b - 1) for a, b in g4[:40]], 'tiles4_distinct_bytes': d4, 'tiles4_distinct_bytes_referenced': d4u,
         'tiles8_bank_by_references': n8, 'tiles8_referenced': len(tiles8), 'tiles8_unreferenced': sum(b - a for a, b in g8),
         'tiles8_unreferenced_runs': ['%d-%d' % (a, b - 1) for a, b in g8[:40]], 'tiles8_distinct_bytes': d8,
         'tile_loads_distinct': len(loads), 'palette_colours_by_references': ncol, 'palettes_16': npal, 'palettes_distinct_bytes': dpal,
         'palette_colours_unreferenced': sum(b - a for a, b in gc), 'palette_loads_distinct': len(palloads),
         'setid_targets': len(setid), 'tiles4_end': '%08x' % (t4 + 32 * n4), 'tiles8_end': '%08x' % (t8 + 64 * n8)}
    return s


def is_tilemap(rom, a):
    if not rom.ptr(a) or a % 4 or not rom.ok(a, 0x1c):
        return False
    x, y = rom.u16(a), rom.u16(a + 2)
    t, ts, p, m = rom.u32(a + 8), rom.u32(a + 12), rom.u32(a + 16), rom.u32(a + 24)
    # tiles may be NULL: the SA1 Collect the Rings stage records take their tiles from a VRAM block sent separately
    return 0 < x <= 1024 and 0 < y <= 1024 and (rom.ptr(t) or t == 0) and 0 < ts < 0x200000 and (p == 0 or rom.ptr(p)) and (m == 0 or rom.ptr(m))


def orphan_tilemaps(rom, data_start, known):
    """Tilemap records no gTilemaps entry names (SA3: the Game Boy Player / title screens set up by code): every 4-aligned record after
    the code whose tiles, palette and map lie after the code too, with a 16..256-colour palette, whole tiles, <= 16 animation frames."""
    out = []
    for o in range(data_start - rom.base, rom.n - 0x1c + 1, 4):   # a record may end exactly at the image end (single-pak loaders)
        a = rom.base + o
        if a in known or not is_tilemap(rom, a):
            continue
        t, ts, p, pl, m = rom.u32(a + 8), rom.u32(a + 12), rom.u32(a + 16), rom.u16(a + 22), rom.u32(a + 24)
        if t % 4 or (p and p % 2) or (m and m % 2) or pl not in range(16, 257, 16) or ts % 32 or rom.u8(a + 6) > 16:
            continue
        if t < data_start or (p and p < data_start) or (m and m < data_start):   # also rejects NULL tiles
            continue
        out.append(a)
    return out


def tilemaps(rom, TM, regs, out, count=None, engine=2, extra=()):
    mi = 1 if engine == 1 else 2   # MetatileIndexType: u8 in SA1, u16 in SA2/SA3 (decomp include/gba/types.h)
    # entries are Tilemap* or NULL (SA2 decomp TM_EMPTY_93 = NULL); the table ends at the first other word, trailing NULLs dropped
    n = 0
    while (count is None or n < count):
        v = rom.u32(TM + 4 * n)
        if v != 0 and not is_tilemap(rom, v):
            break
        n += 1
    if count is None:
        while n and rom.u32(TM + 4 * (n - 1)) == 0:
            n -= 1
    ents = [rom.u32(TM + 4 * k) for k in range(n)]
    regs.add(TM, 4 * n, 'tilemap-table', 'gTilemaps')
    recs = sorted(set(e for e in ents if e) | set(extra))
    rows = []; tilesets = collections.defaultdict(list); pals = set(); maps = []; stage = 0; anim = 0
    info = []
    for a in recs:
        x, y, ats, afc, adl = rom.u16(a), rom.u16(a + 2), rom.u16(a + 4), rom.u8(a + 6), rom.u8(a + 7)
        t, ts, p, po, pl, m = rom.u32(a + 8), rom.u32(a + 12), rom.u32(a + 16), rom.u16(a + 20), rom.u16(a + 22), rom.u32(a + 24)
        is_stage = x == 12 and y == 12 and rom.ptr(rom.u32(a + 0x1c)) and 0 < (rom.u16(a + 0x20) or 0) <= 4096 and 0 < (rom.u16(a + 0x22) or 0) <= 4096
        info.append((a, x, y, ats, afc, adl, t, ts, p, po, pl, m, is_stage))
    # every structure start a record names: sizes taken from a record (tilesSize, 2*x*y map) are clipped at the next one, because a few
    # records over-state them (SA2 decomp: unused zone tileset symbol of 4 B with tilesSize 0x2200; affine BG maps of x*y u8 entries)
    starts = {TM} | set(recs)
    for a, x, y, ats, afc, adl, t, ts, p, po, pl, m, st in info:
        starts |= {t, p, m} | ({rom.u32(a + 0x1c)} if st else set())
    starts.discard(0)
    starts.discard(0); starts = sorted(starts)
    def clip(addr, size):
        k = bisect.bisect_right(starts, addr)
        nxt = starts[k] if k < len(starts) else rom.base + rom.n
        return min(size, nxt - addr)
    clipped = collections.Counter()
    for a, x, y, ats, afc, adl, t, ts, p, po, pl, m, is_stage in info:
        span = ts + afc * ats   # animated frames follow tilesSize: frame k at tiles + tilesSize + k*animTileSize (background.c, stage path); decomp arrays hold all afc frames
        cs = clip(t, span)
        if cs != span:
            clipped['tileset'] += 1
        regs.add(a, 0x24 if is_stage else 0x1c, 'tilemap-records', '')
        if t:
            tilesets[(t, cs)].append(a)
        else:
            clipped['tiles-null'] += 1
        if p:
            pals.add((p, pl)); regs.add(p, clip(p, 2 * pl), 'bg-palettes', '')
            if clip(p, 2 * pl) != 2 * pl:
                clipped['palette'] += 1
        mm = None; mbytes = 0
        if is_stage:
            stage += 1
            mm = rom.u32(a + 0x1c); mw, mh = rom.u16(a + 0x20), rom.u16(a + 0x22)
            maps.append(('metatile-map', mm, mi * mw * mh, a)); regs.add(mm, mi * mw * mh, 'stage-metatile-maps', '%08x' % a)
            if m:
                maps.append(('metatiles', m, None, a))
        elif m:
            full = 2 * x * y; cm = clip(m, full)
            if cm < full:
                clipped['map'] += 1
                if cm >= x * y:
                    clipped['map-u8'] += 1; cm = x * y   # one byte an entry (affine BG map)
            maps.append(('tile-map', m, cm, a)); regs.add(m, cm, 'bg-maps', '%08x' % a); mbytes = cm
        if afc:
            anim += 1
        rows.append((a, x, y, ats, afc, adl, t, ts, cs, p, po, pl, m, mm or 0, 1 if is_stage else 0, ents.index(a) if a in ents else -1))
    # metatile arrays: count = 1 + the largest metatile index any of the stage's metatile maps uses (each metatile 12x12 u16)
    meta = collections.defaultdict(int)
    for kind, mm, ln, a in maps:
        if kind == 'metatile-map':
            m = rom.u32(a + 24)
            vals = struct.unpack_from('<%d%s' % (ln // mi, 'B' if mi == 1 else 'H'), rom.b, mm - rom.base)
            meta[m] = max(meta[m], max(vals) + 1 if vals else 0)
    for m, cnt in meta.items():
        regs.add(m, clip(m, 288 * cnt), 'stage-metatiles', '')
        if clip(m, 288 * cnt) != 288 * cnt:
            clipped['metatiles'] += 1
    for (t, span), users in tilesets.items():
        regs.add(t, span, 'bg-tilesets', ','.join('%08x' % u for u in users[:3]))
    with open(os.path.join(out, 'tilemaps.tsv'), 'w') as fo:
        fo.write('# record\txTiles\tyTiles\tanimTileSize\tanimFrameCount\tanimDelay\ttiles\ttilesSize\ttileset_span\tpalette\tpalOffset\tpalLength\tmap\tmetatileMap\tstage_layer\tfirst_table_index\n')
        for r in rows:
            fo.write('%08x\t%d\t%d\t%d\t%d\t%d\t%08x\t%d\t%d\t%08x\t%d\t%d\t%08x\t%08x\t%d\t%d\n' % r)
    with open(os.path.join(out, 'tilesets.tsv'), 'w') as fo:
        fo.write('# tiles\tspan_bytes\trecords\n')
        for (t, span), users in sorted(tilesets.items()):
            fo.write('%08x\t%d\t%s\n' % (t, span, ','.join('%08x' % u for u in users)))
    return {'records_outside_the_table': len(set(extra) - set(ents)), 'tilemaps_table': '%08x' % TM, 'entries': n, 'entries_null': sum(1 for e in ents if not e), 'records_distinct': len(recs),
            'stage_layers': stage, 'animated_tile_records': anim, 'tilesets_distinct': len(tilesets),
            'tileset_bytes': sum(s for (t, s) in tilesets), 'palettes_distinct': len(pals), 'maps': len([m for m in maps if m[0] != 'metatiles']),
            'metatile_arrays': len(meta), 'metatiles': sum(meta.values()), 'clipped_at_next_structure': dict(clipped)}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('rom'); ap.add_argument('outdir')
    ap.add_argument('--engine', type=int, choices=(1, 2, 3), required=True)
    ap.add_argument('--sprite-tables', type=lambda v: int(v, 16))
    ap.add_argument('--tilemaps', type=lambda v: int(v, 16))
    ap.add_argument('--tilemap-count', type=int)
    ap.add_argument('--orphan-scan', type=lambda v: int(v, 16), help='DATA_START: also walk every Tilemap record after this address that gTilemaps does not name')
    ap.add_argument('--lz77', type=lambda v: int(v, 16), help='walk the image decompressed from the BIOS LZ77 stream at this ROM address instead of the ROM')
    ap.add_argument('--offset', type=lambda v: int(v, 16), default=0, help='with --lz77/--image: the payload starts this many bytes into the image')
    ap.add_argument('--raw', help='ADDR:LEN (hex): walk this uncompressed ROM slice as an image at --base')
    ap.add_argument('--image', help='walk this file (a payload already taken out of the ROM) instead of the ROM')
    ap.add_argument('--base', type=lambda v: int(v, 16), default=B, help='load address of the image (default 08000000)')
    a = ap.parse_args()
    os.makedirs(a.outdir, exist_ok=True)
    cart = Rom(a.rom)
    summary = {'rom': a.rom, 'rom_bytes': cart.n, 'sha1': hashlib.sha1(cart.b).hexdigest(), 'engine': a.engine}
    if a.lz77 is not None:
        data, ln = lz77_decode(cart.b, a.lz77 - B)
        summary['image'] = {'lz77_stream': '%08x' % a.lz77, 'stream_bytes': ln, 'decoded_bytes': len(data), 'offset': a.offset, 'base': '%08x' % a.base,
                            'sha1': hashlib.sha1(data).hexdigest()}
        rom = Rom(data=data[a.offset:], base=a.base)
    elif a.raw:
        ra, rl = (int(x, 16) for x in a.raw.split(':'))
        data = cart.b[ra - B:ra - B + rl]
        summary['image'] = {'rom_slice': '%08x+%d' % (ra, rl), 'base': '%08x' % a.base, 'sha1': hashlib.sha1(data).hexdigest()}
        rom = Rom(data=data, base=a.base)
    elif a.image:
        data = open(a.image, 'rb').read()
        summary['image'] = {'file': a.image, 'bytes': len(data), 'offset': a.offset, 'base': '%08x' % a.base, 'sha1': hashlib.sha1(data).hexdigest()}
        rom = Rom(data=data[a.offset:], base=a.base)
    else:
        rom = cart
    regs = Regions()
    if a.sprite_tables != 0:   # --sprite-tables 0: no sprite tables in this image
        cands = find_sprite_tables(rom, a.engine)
        summary['sprite_tables_candidates'] = [['%08x' % c, n, ['%08x' % s for s in sites[:6]]] for c, n, sites in cands]
        ST = a.sprite_tables or (cands[0][0] if len(cands) == 1 else None)
        if ST is None:
            sys.exit('sprite tables: %d candidates %s; give --sprite-tables' % (len(cands), summary['sprite_tables_candidates']))
        summary['sprites'] = sprites(rom, ST, a.engine, regs, a.outdir)
    if a.tilemaps:
        extra = []
        if a.orphan_scan:
            n = 0; known = set()
            while True:
                v = rom.u32(a.tilemaps + 4 * n)
                if v != 0 and not is_tilemap(rom, v):
                    break
                known.add(v); n += 1
            extra = orphan_tilemaps(rom, a.orphan_scan, known)
            summary['orphan_tilemap_records'] = ['%08x' % x for x in extra]
        summary['tilemaps'] = tilemaps(rom, a.tilemaps, regs, a.outdir, a.tilemap_count, a.engine, extra)
    per, clash, spans = regs.merged()
    summary['explained_bytes_by_class'] = dict(sorted(per.items()))
    summary['explained_bytes'] = sum(per.values())
    summary['cross_class_overlaps'] = {'%s|%s' % k: v for k, v in clash.items()}
    regs.write(os.path.join(a.outdir, 'regions.tsv'))
    json.dump(summary, open(os.path.join(a.outdir, 'summary.json'), 'w'), indent=1)
    print(json.dumps(summary, indent=1))


if __name__ == '__main__':
    main()
