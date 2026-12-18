#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01 background graphics, static walk of the game's own tables (Marrow/OPUSB, count audit Vellum #556).

  kirby_bgs.py ROM LABELS.tsv OUTDIR

Struct layouts and table addresses from the katam decomp (jiangzhengwenjz/katam 8d621a1e, include/data.h; same ROM, sha1 274b102b):
  gUnk_082D7850[]       screens/UI: TiledBg {u16 w, h, unk4; u8 unk6, unk7; u32 *tileset (LZ77); u32 csize; u16 *pal; u16 palOff, palSize; u16 *map} 0x1C
  gRoomTiledBGs[]       room backgrounds: RoomTiledBG, the same + u32 unk1C (0x20)
  gForegroundTilemaps[] room foreground maps: RoomTiledBG (tileset mostly 0; the tiles come from gForegroundInfo)
  gForegroundInfo[]     area foreground tilesets: {u32 *tileset (LZ77); void *unk4; ForegroundInfo_8p *unk8; u16 unkC, roomId} 0x10
  gForegroundPalettes[] {u16 *palette; void **unk4; u16 unk8, roomId} 0xC
Every tileset is loaded with LZ77UnCompVram (src/level.c:108,117; src/code_0802B4A8.c). A table's entry count is its label extent / 4.
Sizes of raw objects (maps, palettes) are taken from the struct fields, and their ROM extent from the decomp label at that address.
"""
import collections, json, os, struct, sys

BASE = 0x08000000


def lz77(rom, at, any_type=False):
    if rom[at] != 0x10 and not any_type:
        return None
    n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16
    out = bytearray(); ip = at + 4
    while len(out) < n:
        fl = rom[ip]; ip += 1
        for b in range(8):
            if len(out) >= n:
                break
            if fl & (0x80 >> b):
                b0, b1 = rom[ip], rom[ip + 1]; ip += 2
                ln = (b0 >> 4) + 3; d = (((b0 & 15) << 8) | b1) + 1
                if d > len(out):
                    return None          # a back-reference before the start: not an LZ77 stream
                for _ in range(ln):
                    out.append(out[-d])
            else:
                out.append(rom[ip]); ip += 1
    return bytes(out[:n]), ip - at


def rl(rom, at):
    if rom[at] != 0x30:
        return None
    n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16
    out = 0; ip = at + 4
    while out < n:
        f = rom[ip]; ip += 1
        if f & 0x80:
            out += (f & 0x7f) + 3; ip += 1
        else:
            out += (f & 0x7f) + 1; ip += (f & 0x7f) + 1
    return n, ip - at


def main():
    rom = open(sys.argv[1], 'rb').read(); outdir = sys.argv[3]
    labels = {}
    for line in open(sys.argv[2]):
        a, name = line.split()
        labels[int(a, 16)] = name
    la = sorted(labels)
    import bisect
    def extent(addr):
        i = bisect.bisect_right(la, addr)
        return (la[i] if i < len(la) else BASE + len(rom)) - addr
    w = lambda x: struct.unpack_from('<I', rom, x - BASE)[0]
    h = lambda x: struct.unpack_from('<H', rom, x - BASE)[0]
    byname = {v: k for k, v in labels.items()}
    assets = []   # (kind, table, index, addr, rom_bytes, decoded_bytes)
    tiles = collections.defaultdict(set)   # table -> distinct 32-byte tile units
    alltiles = set(); tileunits = 0
    seen = {}
    def tileset(table, i, p, bpp_hint):
        nonlocal tileunits
        if not p:
            return
        if p in seen:
            assets.append(('tileset-shared', table, i, p, 0, 0)); return
        d = lz77(rom, p - BASE)
        if not d:   # the BIOS LZ77UnComp ignores the type byte: size 0 is an empty load, else it decodes as LZ77
            n0 = rom[p - BASE + 1] | rom[p - BASE + 2] << 8 | rom[p - BASE + 3] << 16
            if n0 == 0:
                assets.append(('tileset-empty (size 0)', table, i, p, 4, 0)); return
            try:
                d = lz77(rom, p - BASE, True)
            except IndexError:
                d = None
            if not d:
                assets.append(('tileset-type-%02x-NOT-DECODABLE' % rom[p - BASE], table, i, p, 0, 0)); return
            assets.append(('tileset-type-%02x' % rom[p - BASE], table, i, p, 0, 0))
        data, ln = d; seen[p] = ln
        unit = 64 if bpp_hint == 8 else 32
        for k in range(0, len(data) - unit + 1, unit):
            t = data[k:k + unit]; tiles[table].add(t); alltiles.add(t); tileunits += 1
        assets.append(('tileset', table, i, p, ln, len(data)))
    def raw(kind, table, i, p, nbytes):
        if not p:
            return
        if (kind, p) in seen:
            assets.append((kind + '-shared', table, i, p, 0, 0)); return
        seen[(kind, p)] = nbytes
        at = p - BASE
        if kind == 'tilemap' and table == 'gForegroundTilemaps':     # LZ77UnCompWram (level.c:354); every other map/palette is raw
            d = lz77(rom, at)
            if d:
                assets.append((kind + '-lz77', table, i, p, d[1], len(d[0]))); return
            assets.append((kind + '-NOT-LZ77', table, i, p, 0, 0)); return
        assets.append((kind, table, i, p, nbytes, nbytes))
    anim_records = set(); anim_frames = set(); anim_units = set(); n_anim = [0, 0]
    def valid_count(t, size, check):
        # entries run while each word is a ROM pointer to a well-formed struct; a decomp label may split a table at a computed
        # address (gUnk_082D83FC = &gUnk_082D7850[0x2EB], code_08026044.c:494), so the label extent is only reported, not used
        k = 0
        while True:
            e = w(t + 4 * k)
            if not (BASE <= e < BASE + len(rom) - size) or not check(e):
                return k
            k += 1
    def tiledbg_ok(e):
        width, height, ts, pal, mp = h(e), h(e + 2), w(e + 8), w(e + 0x10), w(e + 0x18)
        okp = lambda p: p == 0 or BASE <= p < BASE + len(rom)
        return width <= 1024 and height <= 1024 and okp(ts) and okp(pal) and okp(mp) and (ts or pal or mp)
    label_counts = {}
    def tiledbg(table, size):
        t = byname[table]; label_counts[table] = extent(t) // 4; n = valid_count(t, size, tiledbg_ok)
        for i in range(n):
            e = w(t + 4 * i)
            if not (BASE <= e < BASE + len(rom)):
                assets.append(('null-entry', table, i, e, 0, 0)); continue
            width, height = h(e), h(e + 2)
            ts, pal, poff, psz, mp = w(e + 8), w(e + 0x10), h(e + 0x14), h(e + 0x16), w(e + 0x18)
            # depth from the loaders, not from the palette size: every text BG is set BGCNT_16COLOR (46 sites in src); the one affine
            # (hence 8bpp, one-byte map entries, bg.c:74-79) layer is room 918's background, gRoomTiledBGs[32] (code_080023A4.c:1757-1765)
            affine = (table == 'gRoomTiledBGs' and i == 32)
            tileset(table, i, ts, 8 if affine else 4)
            raw('palette', table, i, pal, 2 * psz)
            raw('tilemap', table, i, mp, (1 if affine else 2) * width * height)
        return n
    counts = {}
    counts['gUnk_082D7850'] = tiledbg('gUnk_082D7850', 0x1c)
    counts['gRoomTiledBGs'] = tiledbg('gRoomTiledBGs', 0x20)
    counts['gForegroundTilemaps'] = tiledbg('gForegroundTilemaps', 0x20)
    t = byname['gForegroundInfo']; n = extent(t) // 4; counts['gForegroundInfo'] = n
    for i in range(n):
        e = w(t + 4 * i)
        tileset('gForegroundInfo', i, w(e), 4)
        # animated tiles (src/code_080023A4.c:1203-1236): pool unk4 (raw 4bpp), unkC animations of ForegroundInfo_8p (0x14):
        # {u32 vramOff, u32 bytes, u32 stride, Cp *frames, u16 nframes, u16 ncopies}; Cp (8): {u32 poolOff, u16 duration}
        pool, anims, nanim = w(e + 4), w(e + 8), h(e + 0xc)
        for k in range(nanim):
            a = anims + 0x14 * k
            nbytes, stride, frames, nfr, ncp = w(a + 4), w(a + 8), w(a + 0xc), h(a + 0x10), h(a + 0x12)
            anim_records.add((a, 0x14)); anim_frames.add((frames, 8 * nfr)); n_anim[0] += 1; n_anim[1] += nfr
            for f in range(nfr):
                off = w(frames + 8 * f)
                for j in range(ncp):
                    lo = pool + off + j * stride
                    for u in range(lo, lo + nbytes, 32):
                        anim_units.add(u)
    t = byname['gForegroundPalettes']; n = extent(t) // 4; counts['gForegroundPalettes'] = n
    pal_anims = [0, 0]   # palette animations (code_080023A4.c:1851-1900): fgPal->unk4[unk8] -> {u32 frames; u16 nframes, palOffset, ncolors};
                         # frame (8 bytes) {u32 palette; u16 duration; u16}; each frame loads ncolors colours
    for i in range(n):
        e = w(t + 4 * i); p = w(e)
        raw('palette', 'gForegroundPalettes', i, p, min(512, extent(p)) if p in labels else 0)   # at most one BG palette bank
        arr, cnt = w(e + 4), h(e + 8)
        if cnt and BASE <= arr < BASE + len(rom):
            anim_records.add((arr, 4 * cnt))
            for k in range(cnt):
                q = w(arr + 4 * k)
                if not (BASE <= q < BASE + len(rom)):
                    continue
                frames, nfr, ncol = w(q), h(q + 4), h(q + 8)
                anim_records.add((q, 12)); pal_anims[0] += 1
                if BASE <= frames < BASE + len(rom):
                    anim_frames.add((frames, 8 * nfr))
                    for f in range(nfr):
                        pp = w(frames + 8 * f)
                        if BASE <= pp < BASE + len(rom):
                            pal_anims[1] += 1; raw('palette-anim', 'gForegroundPalettes', i, pp, 2 * ncol)
    kinds = collections.Counter(); kbytes = collections.Counter(); kdec = collections.Counter()
    for k, tb, i, p, rb, db in assets:
        kinds[(tb, k)] += 1; kbytes[(tb, k)] += rb; kdec[(tb, k)] += db
    os.makedirs(outdir, exist_ok=True)
    rg = []
    for k, tb, i, p, rb, db in assets:
        if rb:
            rg.append((p, rb, 'bg-' + k.split(' ')[0].split('-')[0]))
    for name, sz in (('gUnk_082D7850', 0x1c), ('gRoomTiledBGs', 0x20), ('gForegroundTilemaps', 0x20), ('gForegroundInfo', 0x10), ('gForegroundPalettes', 0xc)):
        t = byname[name]; rg.append((t, 4 * counts[name], 'bg-table'))
        for i in range(counts[name]):
            e = w(t + 4 * i)
            if BASE <= e < BASE + len(rom):
                rg.append((e, sz, 'bg-struct'))
    for a0, l in anim_records | anim_frames:
        rg.append((a0, l, 'bg-anim-records'))
    for u in anim_units:
        rg.append((u, 32, 'bg-anim-tiles'))
    with open(os.path.join(outdir, 'ranges.tsv'), 'w') as f:
        for r in rg:
            f.write('%08x\t%d\t%s\n' % r)
    with open(os.path.join(outdir, 'bg_assets.tsv'), 'w') as f:
        f.write('# kind\ttable\tindex\trom\trom_bytes\tdecoded_bytes\tlabel\n')
        for k, tb, i, p, rb, db in assets:
            f.write('%s\t%s\t%d\t%08x\t%d\t%d\t%s\n' % (k, tb, i, p, rb, db, labels.get(p, '')))
    out = {'tables': counts, 'label_extent_counts': label_counts,
           'by_table_kind': {'%s %s' % k: {'n': kinds[k], 'rom_bytes': kbytes[k], 'decoded_bytes': kdec[k]} for k in sorted(kinds)},
           'fg_palette_animations': pal_anims[0], 'fg_palette_animation_frames': pal_anims[1],
           'fg_animations': n_anim[0], 'fg_animation_frames': n_anim[1], 'fg_anim_tile_units': len(anim_units),
           'fg_anim_tiles_distinct': len({rom[u - BASE:u - BASE + 32] for u in anim_units}),
           'fg_anim_record_bytes': sum(l for _, l in anim_records) + sum(l for _, l in anim_frames),
           'bg_tile_units': tileunits, 'bg_tile_unit_note': '4bpp tiles of 32 bytes; the one 8bpp set (gRoomTiledBGs[32], affine) in 64-byte tiles', 'bg_tiles_distinct_all_tables': len(alltiles),
           'bg_tiles_distinct_by_table': {k: len(v) for k, v in tiles.items()}}
    json.dump(out, open(os.path.join(outdir, 'summary.json'), 'w'), indent=1)
    print(json.dumps(out, indent=1))


if __name__ == '__main__':
    main()
