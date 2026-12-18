#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01: classify every BIOS-compressed stream that no table decoder claimed (Marrow/OPUSB, count audit Vellum #556).

  kirby_streams.py ROM stream_classes.tsv OUTDIR

Rules, each with its source (katam decomp 8d621a1e; the lift r7 accepted records):
  not-a-stream  starts inside .text (below 0815BDD8, linker.ld); Huffman or diff header (the code has no SWI 0x13/0x16/0x17/0x18,
                the lift's accepted records hold only SWI 0x11/0x12/0x14/0x15 among the decompressors, and the decomp no such call);
                decodes to 3 bytes or less; 082de90c = gUnk_082DE90C, an index table (subgame_menu.c:397), not data to decompress.
  gfx / level   a decompress call reaches it (stream_classes.tsv from resolve.py: obj-tiles, bg-tiles, bg-map, wram-data = level data).
  named         INCBIN statics in declaration order: pause_area_map.c:2171-2173, pause_world_map.c:795, subgames.c:2091-2098.
  area maps     gAreaMapRoomsTilemaps (data/pause_menu/areamap_rooms.s): 11 RL tilemaps at base + gAreaMapRoomsTilemapOffsets[i].
  unreached     anything left: a valid header that no decompress call reaches (listed, not counted as graphics).
"""
import collections, json, os, struct, sys

B = 0x08000000
NAMED = {0x08361e14: ('bg-map', 'pause_area_map.c:2171 sAreaMapUITilemap'), 0x08361fa8: ('bg-map', 'pause_area_map.c:2172 sWorldMapUITilemap'),
         0x08362104: ('bg-tiles', 'pause_area_map.c:2173 sMapUITileset'), 0x08359ec4: ('bg-tiles', 'pause_world_map.c:795 sWorldMapDotsTileset'),
         0x08365380: ('bg-tiles', 'subgames.c:2091 gCrackityHackBgMainTileset')}
for i, a in enumerate((0x0836c654, 0x0836ccdc, 0x0836d33c, 0x0836d9f0, 0x0836e034, 0x0836e66c)):
    NAMED[a] = ('bg-tiles', 'subgames.c:%d gCrackityHackGameEndedTileset_%s' % (2093 + i, ('Japanese', 'Italian', 'French', 'Spanish', 'English', 'German')[i]))


def rl_len(rom, at):
    n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16; out = 0; ip = at + 4
    while out < n:
        f = rom[ip]; ip += 1
        if f & 0x80:
            out += (f & 0x7f) + 3; ip += 1
        else:
            out += (f & 0x7f) + 1; ip += (f & 0x7f) + 1
    return n, ip - at


def main():
    rom = open(sys.argv[1], 'rb').read(); outdir = sys.argv[3]
    w = lambda a: struct.unpack_from('<I', rom, a - B)[0]
    rows = {}; result = {}
    for line in open(sys.argv[2]):
        a, kind, dec, rb, cls, ev = (line.rstrip('\n').split('\t') + [''])[:6]
        rows[int(a, 16)] = (kind, int(dec), int(rb), cls, ev)
    for a, (kind, dec, rb, cls, ev) in rows.items():
        if a < 0x0815BDD8:
            result[a] = ('not-a-stream', 'inside .text')
        elif kind in ('huffman', 'diff'):
            result[a] = ('not-a-stream', 'no SWI 0x13/0x16-0x18 in the code')
        elif dec <= 3:
            result[a] = ('not-a-stream', 'decodes to %d bytes' % dec)
        elif a == 0x082de90c:
            result[a] = ('not-a-stream', 'gUnk_082DE90C index table (subgame_menu.c:397)')
        elif a in NAMED:
            result[a] = NAMED[a]
        elif cls not in ('-', ''):
            result[a] = (cls if '+' not in cls else cls.split('+')[0], ev)
        else:
            result[a] = ('unreached', 'valid header, no decompress call reaches it')
    # area map room tilemaps: the 11 offsets precede the base (areamap_rooms.s)
    base = 0x0835eef8; offs = [w(base - 44 + 4 * i) for i in range(11)]
    assert offs[0] == 0, offs
    names = ('Tutorial', 'RainbowRoute', 'MoonlightMansion', 'CabbageCavern', 'MustardMountain', 'CarrotCastle', 'OliveOcean',
             'PeppermintPalace', 'RadishRuins', 'CandyConstellation', 'DimensionMirror')
    extra = {}
    for i, o in enumerate(offs):
        a = base + o; assert rom[a - B] == 0x30, hex(a)
        dec, ln = rl_len(rom, a - B)
        extra[a] = ('bg-map', 'areamap_rooms.s gAreaMapRoomsTilemap%s' % names[i], 'rl', dec, ln)
        result.pop(a, None)
    os.makedirs(outdir, exist_ok=True)
    c = collections.Counter(); cb = collections.Counter(); cd = collections.Counter()
    with open(os.path.join(outdir, 'ranges.tsv'), 'w') as fr, open(os.path.join(outdir, 'streams_classified.tsv'), 'w') as fs:
        fs.write('# rom\tkind\tdecoded\trom_bytes\tclass\tevidence\n')
        for a in sorted(set(result) | set(extra)):
            if a in extra:
                cls, ev, kind, dec, rb = extra[a]
            else:
                cls, ev = result[a]; kind, dec, rb = rows[a][0], rows[a][1], rows[a][2]
            key = 'gfx-' + cls if cls in ('obj-tiles', 'bg-tiles', 'bg-map') else ('level-data' if cls == 'wram-data' else cls)
            c[key] += 1; cb[key] += rb; cd[key] += dec
            fs.write('%08x\t%s\t%d\t%d\t%s\t%s\n' % (a, kind, dec, rb, key, ev))
            if key.startswith(('gfx-', 'level-data')):
                fr.write('%08x\t%d\tstream-%s\n' % (a, rb, key))
    out = {k: {'streams': c[k], 'rom_bytes': cb[k], 'decoded_bytes': cd[k]} for k in sorted(c)}
    json.dump(out, open(os.path.join(outdir, 'summary.json'), 'w'), indent=1)
    print(json.dumps(out, indent=1))


if __name__ == '__main__':
    main()
