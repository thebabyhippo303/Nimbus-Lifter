#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01: render the gUnk_082D7850 screens as their loaders assemble them (Marrow/OPUSB).

  render_bgscreens.py ROM REFS/katam_labels.tsv KATAM_SRC OUTDIR

gUnk_082D7850 entries {u16 width, u16 height, +8 tileset (LZ77), +0x10 palette, u16 paletteOffset +0x14, u16 paletteSize +0x16, +0x18 raw
map} rarely stand alone: a screen loads one entry's tileset, another's map and a third's palette (survey of all 114 src sites, Marrow
2026-12-01). Each screen below is one loader's set of loads, with its source lines; VRAM (64 KB) and BG palette RAM are filled exactly as
listed, then every map is drawn from its BG's char base (map tile numbers are relative to the char base, so a tileset loaded at a char
offset is reached by the map's own numbers). A map is drawn only when every tile it names was loaded and every colour it uses was loaded;
otherwise it is listed in skipped.tsv with the reason. Index tables are read from the source (KATAM_SRC) by name; language order is the
enum (JP, EN, DE, FR, ES, IT; include/constants/languages.h) and every language is drawn.
  pal(e, at, dst, n)  colours n from entry e's palette + at, to colour dst      gen(e)  the generic loader: e's own offset and size
  rom(a, dst, n)      colours from a fixed ROM palette                           ts(e, addr)  LZ77 tileset to VRAM addr
  map(e, charbase, add)  e's map over the BG whose char base is given; add = the constant the loader adds to every entry
Not drawn here: the intro text overlays (gUnk_082EB2B8..300, the cutscene chain that sets their palette is not traced), the sub-game link
screen's 8x8 blocks (gUnk_082DE93C/96C, entry arithmetic not traced), the area/world map BG0 maps (their tiles and palettes are not from
this table) and sub_08123950 (no caller). In this USA cart the DE/FR/ES/IT slots of these tables are placeholders (a 1-tile tileset
header 10 20 00 00, or none, with a map), so their maps are skipped as naming tiles never loaded; JP and EN draw. Output form as render_bound.py: OUTDIR/bgscreens/<sha1-16>.png + LAYOUT.tsv, index.tsv,
skipped.tsv, drawn_tiles.txt.
"""
import hashlib, os, re, struct, sys
import numpy as np
from PIL import Image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); SRC = sys.argv[3]; OUT = sys.argv[4]
labels = {}
for line in open(sys.argv[2]):
    a, n = line.split(); labels[n] = int(a, 16)
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1
T = labels['gUnk_082D7850']
HELP_PAL = 0x081665D4          # gHelpMenuPalette, 0x80 colours at 0 (pause_help.c:350/353; data/data_1.s:207)


def table(f, name, shape):
    """a static const u16 array from the source, as nested lists of the given shape"""
    s = open(os.path.join(SRC, f)).read()
    m = re.search(r'\b' + name + r'\s*(?:\[[^\]]*\]\s*)+=\s*\{(.*?)\};', s, re.S)
    body = re.sub(r'//[^\n]*', '', m.group(1)); body = re.sub(r'\[[A-Z_]+\]\s*=', '', body)
    v = [int(x, 0) for x in re.findall(r'\b(0x[0-9A-Fa-f]+|\d+)\b', body)]
    n = 1
    for d in shape:
        n *= d
    assert len(v) == n, (name, len(v), n)
    for d in reversed(shape[1:]):
        v = [v[i:i + d] for i in range(0, len(v), d)]
    return v


def entry(i):
    e = u32(T + 4 * i)
    return {'w': u16(e), 'h': u16(e + 2), 'ts': u32(e + 8), 'pal': u32(e + 0x10), 'poff': u16(e + 0x14), 'psz': u16(e + 0x16), 'map': u32(e + 0x18)}


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def rgba(c, i):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i % 16 == 0 else 255)


def lz77(at):
    if not (B <= at < B + len(rom)) or rom[at - B] != 0x10:
        return None
    at -= B; n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16; o = bytearray(); ip = at + 4
    while len(o) < n:
        fl = rom[ip]; ip += 1
        for b in range(8):
            if len(o) >= n:
                break
            if fl & (0x80 >> b):
                b0, b1 = rom[ip], rom[ip + 1]; ip += 2; d = (((b0 & 15) << 8) | b1) + 1
                if d > len(o):
                    return None
                for _ in range((b0 >> 4) + 3):
                    o.append(o[-d])
            else:
                o.append(rom[ip]); ip += 1
    return bytes(o[:n])


layouts = []; index = []; skipped = []; drawn = set(); done = set()
def save(img):
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, 'bgscreens'); os.makedirs(d, exist_ok=True)
    if not os.path.exists(os.path.join(d, name)):
        im.save(os.path.join(d, name))
        for y in range(0, img.shape[0], 8):
            for x in range(0, img.shape[1], 8):
                blk = img[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
                if len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                    layouts.append((name, x, y, identity(blk.tobytes())))
    return name


def screen(name, loads, cite):
    """loads: list of ('ts', e, addr) | ('gen', e) | ('pal', e, at, dst, n) | ('rom', a, dst, n) | ('map', e, charbase, add), in loader order"""
    vram = bytearray(0x10000); loaded = bytearray(0x10000); pal = {}; palsrc = []
    for ld in loads:
        if ld[0] == 'ts':
            e = entry(ld[1]); t = lz77(e['ts'])
            if t is None:
                skipped.append((name, '%03x' % ld[1], 'tileset is not LZ77')); continue
            a = ld[2]; t = t[:0x10000 - a]; vram[a:a + len(t)] = t; loaded[a:a + len(t)] = b'\1' * len(t)
        elif ld[0] == 'gen':
            e = entry(ld[1])
            if e['psz'] and B <= e['pal'] < B + len(rom):
                for k in range(e['psz']):
                    if e['poff'] + k < 256:
                        pal[e['poff'] + k] = rgba(u16(e['pal'] + 2 * k), e['poff'] + k)
                palsrc.append('%03x:%d@%d' % (ld[1], e['psz'], e['poff']))
        elif ld[0] == 'pal':
            e = entry(ld[1])
            for k in range(ld[4]):
                pal[ld[3] + k] = rgba(u16(e['pal'] + 2 * (ld[2] + k)), ld[3] + k)
            palsrc.append('%03x+%d:%d@%d' % (ld[1], ld[2], ld[4], ld[3]))
        elif ld[0] == 'rom':
            for k in range(ld[3]):
                pal[ld[2] + k] = rgba(u16(ld[1] + 2 * k), ld[2] + k)
            palsrc.append('%08x:%d@%d' % (ld[1], ld[3], ld[2]))
    for ld in loads:
        if ld[0] != 'map':
            continue
        i, cb, add = ld[1], ld[2], ld[3]; e = entry(i); w, h = e['w'], e['h']
        if not (w and h and B <= e['map'] < B + len(rom)):
            skipped.append((name, '%03x' % i, 'no map in the entry')); continue
        key = (i, cb, add, tuple(sorted(pal.items())), bytes(vram[cb:cb + 0x8000]))
        if key in done:
            continue
        done.add(key)
        ents = np.frombuffer(rom[e['map'] - B:e['map'] - B + 2 * w * h], '<u2').reshape(h, w)
        idx = np.zeros((8 * h, 8 * w), np.int16); pend = []; bad = ''
        for ty in range(h):
            for tx in range(w):
                v = int(ents[ty, tx]); tn = ((v & 0x3ff) + add) & 0x3ff; a = cb + 32 * tn
                if a + 32 > 0x10000 or not all(loaded[a:a + 32]):
                    bad = 'map names tile %d (VRAM %05x) the screen never loads' % (tn, a); break
                t = bytes(vram[a:a + 32]); pend.append(t)
                d = np.frombuffer(t, np.uint8); blk = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
                if v & 0x400: blk = blk[:, ::-1]
                if v & 0x800: blk = blk[::-1, :]
                idx[8 * ty:8 * ty + 8, 8 * tx:8 * tx + 8] = np.where(blk > 0, blk + 16 * (v >> 12), 0)
            if bad:
                break
        if not bad:
            miss = sorted(u for u in set(np.unique(idx).tolist()) if u % 16 and u not in pal)
            if miss:
                bad = 'map uses colours the screen never loads: %s' % miss[:8]
        if bad:
            skipped.append((name, '%03x' % i, bad)); continue
        lut = np.zeros((256, 4), np.uint8)
        for k, v in pal.items():
            lut[k] = v
        img = lut[idx]; img[idx % 16 == 0] = 0
        fn = save(img); drawn.update(pend)
        index.append(('bgscreen', '%s: gUnk_082D7850[0x%03x] map over char %05x' % (name, i, cb), '%08x' % e['ts'], ';'.join(palsrc), cite,
                      'bgscreens/' + fn))


LANGS = ('JP', 'EN', 'DE', 'FR', 'ES', 'IT')
TITLE = table('title_screen.c', 'gUnk_08387D58', (6, 4)); STORY = table('intro.c', 'gUnk_083871D8', (6, 4))
END100 = table('code_0814EBE4.c', 'gUnk_08387FF0', (6, 4)); HELP = table('pause_help.c', 'sHelpMenuUnkTiledBGsIndices', (6, 0x20))
COLL = table('collection_room.c', 'gUnk_08386664', (6, 0x27)); MENU = table('code_08138D64.c', 'gUnk_08385C14', (6, 0x10))
SGA = table('subgame_menu.c', 'gUnk_082DE8AC', (4, 6)); SGD = table('subgame_menu.c', 'gUnk_082DE8DC', (4, 6))
SGG = table('subgame_menu.c', 'gUnk_082DE90C', (4, 6))
E80 = table('code_080257A8.c', 'gUnk_082DEB80', (6,)); E8C = table('code_080257A8.c', 'gUnk_082DEB8C', (6,))
CRED = table('code_0802B4A8.c', 'gUnk_082EB640', (6, 6, 2)); ENDC = table('code_0802B4A8.c', 'gUnk_082EB634', (6,))
LINK1 = table('multi_08032E98.c', 'gUnk_082EC778', (6,)); LINK2 = table('multi_08032E98.c', 'gUnk_082EC784', (6,))
INTER = table('code_0802E16C.c', 'gUnk_082EB6D0', (6,))
for L, lang in enumerate(LANGS):
    t0, t1, t2, _ = TITLE[L]
    screen('title %s' % lang, [('pal', t0, 0, 0, 0x100), ('ts', t1, 0x0000), ('ts', t0, 0x4000), ('ts', t2, 0x8000),
                               ('map', t1, 0x0000, 0), ('map', t0, 0x4000, 0), ('map', t2, 0x8000, 0)], 'title_screen.c:54, 149-193')
    s0, s1, s2, s3 = STORY[L]
    screen('story intro %s' % lang, [('pal', s2, 0, 0, 0x50), ('pal', s2, 0x80, 0x80, 0x80), ('ts', s2, 0x4000), ('ts', s0, 0xA000), ('ts', s1, 0xB000),
                                     ('ts', s3, 0x0000), ('map', s2, 0x4000, 0), ('map', s0, 0x8000, 0), ('map', s1, 0x8000, 0), ('map', s3, 0x0000, 0)],
           'intro.c:2864-2877, 2913, 2937, 3579 (sub_08148CD8, sub_08149C80, sub_081495B4)')
    f0, f1, f2, f3 = END100[L]
    screen('100%% ending %s' % lang, [('pal', f1, 0, 0, 0x20), ('ts', f0, 0x0000), ('ts', f1, 0x4000), ('ts', f2, 0x8000), ('ts', f3, 0xA000),
                                      ('map', f0, 0x0000, 0), ('map', f1, 0x4000, 0), ('map', f2, 0x8000, 0), ('map', f3, 0x8000, 0)],
           'code_0814EBE4.c:37-46, 89-141, 190-199')
    H = HELP[L]
    for k, page in enumerate(H[2:]):
        frame = H[0] if k else H[1]          # the frame layer is [0], or [1] when gUnk_0203AD10 & 4 (pause_help.c:373-376); both drawn
        screen('help menu %s' % lang, [('rom', HELP_PAL, 0, 0x80), ('ts', frame, 0x0000), ('gen', frame), ('ts', page, 0x4000), ('gen', page),
                                       ('map', frame, 0x0000, 0), ('map', page, 0x4000, 0)], 'pause_help.c:168-193, 342-378')
    C = COLL[L]
    for col in range(1, 0x27):
        screen('collection room %s' % lang, [('pal', C[0], 0, 0, 0x100), ('ts', C[0], 0x0000), ('ts', C[col], 0x4000), ('map', C[0], 0x0000, 0),
                                             ('map', C[col], 0x4000, 0)], 'collection_room.c:945-1008, 1143-1164, 1343-1469, 1796-1803')
    M = MENU[L]
    for k in range(0xF):
        screen('main menu %s' % lang, [('pal', 0xE3, 0, 0, 0x100), ('ts', 0xE2, 0x8000), ('ts', 0xE1, 0x4000), ('ts', M[k], 0x0000),
                                       ('map', 0xE2, 0x8000, 0), ('map', 0xE1, 0x4000, 0), ('map', M[k], 0x0000, 0)],
               'code_08138D64.c:1960-2003, 1984-4604 (gUnk_08385C14 columns), 3856-3857 (0xE3 full palette)')
    screen('main menu message %s' % lang, [('pal', M[0xF], 0, 0, 0x100), ('pal', 0xE3, 0, 0, 0x90), ('ts', M[0xF], 0x0000), ('map', M[0xF], 0x0000, 0)],
           'code_08138D64.c:3839-3841 (and the 0x90-colour cycle buffer from 0xE3 over colours 0-0x8F)')
    for sb in range(4):
        A = SGA[sb][L]
        if sb == 3:
            D = SGD[3][L]
            screen('sub-game menu %d %s' % (sb, lang), [('gen', A), ('ts', A, 0x8000), ('ts', D, 0x0000), ('map', A, 0x8000, 0), ('map', D, 0x0000, 0)],
                   'subgame_menu.c:534-560, 696-720 (sub_0801EDF8, sub_0801F34C)')
        else:
            D = SGD[sb][L]
            screen('sub-game menu %d %s' % (sb, lang), [('gen', A), ('ts', A, 0x8000), ('ts', D, 0xC000), ('map', A, 0x8000, 0), ('map', D, 0xC000, 0)],
                   'subgame_menu.c:534-560, 696-720 (sub_0801EDF8, sub_0801F34C, sub_0801F4BC)')
            G = SGG[sb][L]
            screen('sub-game link screen %d %s' % (sb, lang), [('pal', A, 0, 0, 0x100), ('ts', A, 0x8000), ('ts', G, 0xC000), ('map', A, 0x8000, 0),
                                                              ('map', G, 0xC000, 0)], 'subgame_menu.c:420-470 (sub_0801E754)')
    screen('interlude 0x28A %s' % lang, [('gen', 0x28A), ('ts', 0x28A, 0x0000), ('ts', E80[L], 0x8000), ('map', 0x28A, 0x0000, 0), ('map', E80[L], 0x8000, 0)],
           'code_080257A8.c:26, sub_080257A8')
    screen('interlude 0x28B %s' % lang, [('gen', 0x28B), ('gen', E8C[L]), ('ts', 0x28B, 0x0000), ('ts', E8C[L], 0x8000), ('map', 0x28B, 0x0000, 0),
                                         ('map', E8C[L], 0x8000, 0)], 'code_080257A8.c:35, sub_08025914')
    pages = [CRED[L][p][0] for p in range(6)]
    for p in pages:
        screen('ending A + credits %s' % lang, [('gen', 0x2B0), ('ts', 0x2B0, 0x8000), ('ts', p, 0x0000), ('map', 0x2B0, 0x8000, 0), ('map', p, 0x0000, 0)],
               'code_0802B4A8.c:446-460 (sub_0802BCEC), 798-813 (sub_0802CC7C), 1177-1183 (credits task from scene A)')
    screen('ending C %s' % lang, [('gen', 0x2B1), ('ts', ENDC[L], 0x8000), ('ts', 0x2B1, 0x0000), ('map', ENDC[L], 0x8000, 0), ('map', 0x2B1, 0x0000, 0)],
           'code_0802B4A8.c:685-720 (sub_0802C770)')
    for idx in (LINK1[L], LINK2[L]):
        screen('link error %s' % lang, [('gen', idx), ('ts', idx, 0x0000), ('map', idx, 0x0000, 0)], 'multi_08032E98.c:28-33, 104 (sub_080330A4)')
    screen('in-game interlude %s' % lang, [('pal', INTER[L], 0, 0, 0x20), ('ts', INTER[L], 0x8000), ('map', INTER[L], 0x8000, 0)], 'code_0802E16C.c:21, 45-47')
screen('intro cutscene I1', [('gen', 0x2EB), ('ts', 0x2EA, 0x0000), ('ts', 0x2EB, 0x4000), ('map', 0x2EA, 0x0000, 0), ('map', 0x2EB, 0x4000, 0)],
       'code_08026044.c:470-520 (sub_08026940)')
screen('intro cutscene I2', [('gen', 0x2EC), ('ts', 0x2EC, 0x0000), ('map', 0x2EC, 0x0000, 0)], 'code_08026044.c:648 (sub_08027108)')
screen('intro cutscene I3', [('gen', 0x2ED), ('ts', 0x2ED, 0x4000), ('map', 0x2ED, 0x4000, 0)], 'code_08026044.c:736 (sub_08027444)')
screen('ending A', [('gen', 0x2B0), ('ts', 0x2B0, 0x8000), ('map', 0x2B0, 0x8000, 0)], 'code_0802B4A8.c:446-460')
screen('in-game interlude 0x307', [('pal', 0x307, 0, 0, 0x60), ('ts', 0x307, 0x8000), ('ts', 0x308, 0x8000 + 0x5D80), ('map', 0x307, 0x8000, 0),
                                   ('map', 0x308, 0x8000, 0x2EC)], 'code_0801DA58.c:28, 87-229 (sub_0801DA58, sub_0801DD20: entries + 0x2EC)')
screen('logo', [('pal', 0xC6, 0x50, 0x50, 0x30), ('ts', 0xC6, 0x8000), ('map', 0xC6, 0x8000, 0)], 'logo.c:63-64, 118-137')
os.makedirs(os.path.join(OUT, 'bgscreens'), exist_ok=True)
with open(os.path.join(OUT, 'bgscreens', 'LAYOUT.tsv'), 'w') as f:
    f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
    for row in layouts:
        f.write('%s\t%d\t%d\t%016x\n' % row)
with open(os.path.join(OUT, 'drawn_tiles.txt'), 'w') as f:
    for t in sorted(drawn):
        f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as f:
    f.write('# kind\titem\ttileset\tpalette loads\tsource\tfile\n')
    for row in index:
        f.write('\t'.join(row) + '\n')
with open(os.path.join(OUT, 'skipped.tsv'), 'w') as f:
    f.write('# screen\tentry\treason\n')
    for row in skipped:
        f.write('\t'.join(row) + '\n')
print('maps drawn', len(index), 'images', len({row[-1] for row in index}), 'skipped', len(skipped), 'tiles drawn', len(drawn))
