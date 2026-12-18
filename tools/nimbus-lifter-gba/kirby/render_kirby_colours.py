#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01: the player Kirbys in their own colours, from the bound pink renders (Marrow/OPUSB, gba #1292 (b), #1330).

  render_kirby_colours.py ROM OUT SET_DIR... [--colours 1,2,3]

The loader (katam src/kirby.c:5937-5993, sub_0803E558): Kirby r8 draws with OBJ bank palId = r8. Its colours come from animation 0x15,
variant gKirbys[r8].color (16 scripts, each one -2 load of a 16-colour palette: P + 32 * k, 084bb12c pink ... 084bb36c); with an ability
the ability's palette is loaded first and its entries 12-15 are put back over the colour's (kirby.c:5984-5990). So a Kirby frame shows
entries 1-11 of its colour palette and entries 12-15 of the palette it was drawn with.

The bound renders (render_bound.py, kirby_sweep_bind.py) drew those frames with the pink body (entries 1-11 equal to variant 0's). Each such
image whose only palette source is that one load is drawn again with entries 1-11 of colour c: pixels of the pink entry-i colour become the
colour-c entry i, every other pixel (entries 12-15, transparent) is kept. An image is skipped when its palette's entries 12-15 repeat one of
the pink colours (the remap would be ambiguous) or when it takes colours from more than one load. LAYOUT rows go at the source image's cells,
keys recomputed (FNV-1a 64 over the 8x8 RGBA block, transparent zeroed, blocks of fewer than two colours skipped), so the occlusion rules of
the source rows (oam_layout.py) carry over. The game's brighten at rest (+1 per channel) is the pack builder's --alias-brighten, not drawn here.
Pictures are game data: OUT must be outside the tree.
"""
import argparse, hashlib, os, re, struct, sys
import numpy as np
from PIL import Image

OFFSET, PRIME, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1


def identity(data):
    h = OFFSET
    for b in data:
        h = ((h ^ b) * PRIME) & MASK
    return h or 1


ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ap.add_argument('rom'); ap.add_argument('out'); ap.add_argument('sets', nargs='+')
ap.add_argument('--colours', default='1,2,3', help='colour indexes to draw (0 = pink, already drawn); default the three player colours')
# A7KE01 (gba #1292 (b), Tally #1337): gPlayerPalettes 080dc628, u16 [player][16] (knidl data/sprite_sheets.s:2275-2277); sub_0803d7c4 queues
# entry PlayerState.unk00 into the player task's bank (knidl docs/analysis/renames.csv:1128, src/player_helpers.c). Entries 12-15 are the
# same in [0]-[3]. Frame palettes in render_a7k.py's index are records (u16 byte count, then colours; 64 bytes fill the next bank).
ap.add_argument('--game', choices=('b8ke01', 'a7ke01'), default='b8ke01')
args = ap.parse_args()
rom = open(args.rom, 'rb').read(); B = 0x08000000
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
pal16 = lambda a: [struct.unpack_from('<H', rom, a - B + 2 * i)[0] for i in range(16)]
rgba = lambda c: (((c & 31) << 3) | ((c & 31) >> 2), (((c >> 5) & 31) << 3) | (((c >> 5) & 31) >> 2), (((c >> 10) & 31) << 3) | (((c >> 10) & 31) >> 2), 255)

colour_pal = {}
if args.game == 'b8ke01':
    HDR = 0x083b909c; A, Bt, C, P = (u32(HDR + 4 * i) for i in range(4))
    # anim 0x15 variant k: its script's -2 load, palette index at +4
    va = u32(A + 4 * 0x15)
    for k in range(16):
        c = u32(va + 4 * k)
        assert struct.unpack_from('<i', rom, c - B)[0] == -2, 'anim 0x15 variant %d does not start with a palette load' % k
        colour_pal[k] = P + 32 * u32(c + 4)
    LOADER = 'anim 0x15 variant %d %08x entries 1-11 (sub_0803E558, kirby.c:5937-5993)'
else:
    for k in range(8):
        colour_pal[k] = 0x080dc628 + 32 * k
    LOADER = 'gPlayerPalettes %08x (PlayerLoadPlayerPalette, player_helpers.c:589-601; set offset %d, PlayerGetPlayerPaletteOffset :616)'
# Palette sets: (offset, the player-0 palette, colour k's palette). B8KE01: one set, entries 1-11 replaced (entries 12-15 stay the
# ability's). A7KE01: PlayerLoadPlayerPalette copies 16 colours from gPlayerPalettes + 2 * offset + 32 * player, the offset by ability and
# frame (player_helpers.c:616-700: 0, 64, 192, 256, 320, 448, 512, 640); a frame whose own palette equals a set's player-0 palette (entries
# 1-15) shows that set's colour k for player k. Player 0 keeps the frame's own palette (:593-594), as drawn by render_a7k.py.
if args.game == 'b8ke01':
    SETS = [(0, pal16(colour_pal[0]), {k: pal16(colour_pal[k]) for k in range(16)}, 11)]
else:
    SETS = [(o, pal16(0x080dc628 + 2 * o), {k: pal16(0x080dc628 + 2 * o + 32 * k) for k in range(4)}, 15)
            for o in (0, 64, 192, 256, 320, 448, 512, 640)]
    # records Task_Player plays (gPlayerFrames 0874cfec, 4,713 entries; knidl src/data/frame_tables.c:3419-3425), except those played only at
    # frames where PlayerGetPlayerPaletteOffset returns -1 for every ability (252-272, 372-388: the frame's own palette for every player)
    PLAYER_REC = {}
    for i in range(4713):
        r = u32(0x0874cfec + 4 * i)
        if not (252 <= i <= 272 or 372 <= i <= 388):
            PLAYER_REC.setdefault(r, []).append(i)
pink = pal16(colour_pal[0])[1:12]
pink_rgb = {rgba(q)[:3] for q in pink}


def frame_palettes(col):
    """(bank-0 colours, every other colour the frame can draw) from an index palette column, or None when it names no palette"""
    if args.game == 'b8ke01':
        srcs = list(dict.fromkeys(re.findall(r'([0-9a-f]{8}):(\d+)@(\d+)', col)))   # a script reloading the same colours is one load
        body = [s for s in srcs if int(s[2]) == 0 and int(s[1]) >= 12]
        if not body:
            return None
        first = pal16(int(body[0][0], 16)); others = first[12:16]
        for a, n, o in srcs:
            if (a, n, o) != body[0]:
                others = others + pal16(int(a, 16))[1:min(16, int(n))]      # entry 0 of a bank is never drawn
        return first, others
    main, _, extra = col.partition(' (')
    recs = re.findall(r'\b(08[0-9a-f]{6})\b', main)          # palette[;nextBank]: records, u16 byte count then colours
    if not recs:
        return None
    def record(a):
        size = struct.unpack_from('<H', rom, a - B)[0]
        return [c if i else None for j in range(max(1, size // 32)) for i, c in enumerate(pal16(a + 2 + 32 * j))]   # None: entry 0
    cols = record(int(recs[0], 16)); first = cols[:16]; others = cols[12:]
    for t in recs[1:]:
        others = others + record(int(t, 16))
    for t in re.findall(r'\b(08[0-9a-f]{6})\b', extra):       # "(banks 14-15 gameplay 080d0788)": two raw banks
        others = others + pal16(int(t, 16))[1:] + pal16(int(t, 16) + 32)[1:]
    return first, [c for c in others if c is not None]
colours = [int(x) for x in args.colours.split(',')]


def mapping(st):
    """(source colour -> colour k) for the set's entries, or None when two entries share a source colour but go to different ones"""
    o, base, cols, n = st; maps = {}
    for k in colours:
        m = {}
        for i in range(1, 1 + n):
            if base[i] != cols[k][i]:
                if m.get(base[i], cols[k][i]) != cols[k][i]:
                    return None
                m[base[i]] = cols[k][i]
        for i in range(1, 1 + n):      # an unchanged entry whose colour another entry changes is ambiguous too
            if base[i] == cols[k][i] and base[i] in m:
                return None
        maps[k] = m
    return maps


os.makedirs(args.out, exist_ok=True)
index, skipped, drawn = [], [], 0
for sd in args.sets:
    sname = os.path.basename(os.path.normpath(sd))
    layouts = {}
    for dp, _, fs in os.walk(sd):
        if 'LAYOUT.tsv' in fs:
            rel = os.path.relpath(dp, sd)
            for l in open(os.path.join(dp, 'LAYOUT.tsv')):
                if l[0] != '#' and l.strip():
                    n, x, y, _ = l.split('\t')
                    layouts.setdefault(os.path.join(rel, n), []).append((int(x), int(y)))
    done = set()
    for l in open(os.path.join(sd, 'index.tsv')):
        p = l.rstrip('\n').split('\t')
        if len(p) < 5 or p[0] not in ('sprite', 'piece', 'sweep-sprite', 'frame'):
            continue
        f = p[-1]
        fp = frame_palettes(p[3])
        if fp is None or f in done:
            continue
        st = next((x for x in SETS if fp[0][1:1 + x[3]] == x[1][1:1 + x[3]]), None)
        if st is None:
            continue
        if args.game == 'a7ke01':
            if int(p[1], 16) not in PLAYER_REC:
                continue                                      # not a record the player task plays
            if 'sub_0803db74' in p[3]:
                skipped.append((sname, f, p[1], "player 0's fixed load (sub_0803db74), not drawn for other players")); done.add(f); continue
        done.add(f)
        maps = mapping(st)
        if maps is None:
            skipped.append((sname, f, p[1], 'set %d: one colour goes to two colours (ambiguous)' % st[0])); continue
        changed = {rgba(c)[:3] for m in maps.values() for c in m}
        if any(rgba(c)[:3] in changed for c in fp[1] if c not in st[1][1:1 + st[3]] or args.game == 'b8ke01'):
            skipped.append((sname, f, p[1], 'another colour it can draw repeats a changed colour (ambiguous): ' + p[3])); continue
        img = np.array(Image.open(os.path.join(sd, f)).convert('RGBA'))
        cells = layouts.get(f, [])
        for k in colours:
            out = img.copy()
            for src_c, dst_c in maps[k].items():
                m = (img[..., 3] == 255) & np.all(img[..., :3] == rgba(src_c)[:3], axis=-1)
                out[m] = rgba(dst_c)
            name = hashlib.sha1(out.tobytes() + bytes(str((out.shape[1], out.shape[0])), 'ascii')).hexdigest()[:16] + '.png'
            sub = os.path.join(args.out, 'colour%02d' % k, os.path.dirname(f))
            os.makedirs(sub, exist_ok=True)
            if not os.path.exists(os.path.join(sub, name)):
                Image.fromarray(out, 'RGBA').save(os.path.join(sub, name))
                with open(os.path.join(sub, 'LAYOUT.tsv'), 'a') as lay:
                    if lay.tell() == 0:
                        lay.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
                    for x, y in cells:
                        blk = out[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
                        if blk.shape[:2] == (8, 8) and len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                            lay.write('%s\t%d\t%d\t%016x\n' % (name, x, y, identity(blk.tobytes())))
                drawn += 1
            index.append(('kirby-colour', '%s colour %d (from %s/%s)' % (p[1], k, sname, f), p[2],
                          ((LOADER % (k, colour_pal[k])) if args.game == 'b8ke01' else (LOADER % (0x080dc628 + 2 * st[0] + 32 * k, st[0]))) + ' over ' + p[3],
                          os.path.join('colour%02d' % k, os.path.dirname(f), name)))
with open(os.path.join(args.out, 'index.tsv'), 'w') as fo:
    fo.write('# kind\twhat\ttiles\tpalette\tfile\n')
    for r in index:
        fo.write('\t'.join(r) + '\n')
with open(os.path.join(args.out, 'skipped.tsv'), 'w') as fo:
    fo.write('# set\tfile\twhat\treason\n')
    for r in skipped:
        fo.write('\t'.join(r) + '\n')
print('colours %s: %d images (%d index rows), %d source images skipped' % (colours, drawn, len(index), len(skipped)), file=sys.stderr)
