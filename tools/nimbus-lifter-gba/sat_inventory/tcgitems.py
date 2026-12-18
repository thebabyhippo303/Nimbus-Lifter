import sys, os, collections
G = sys.argv[1]; S = {"ASOE78": "sa1", "A2NE78": "sa2"}[G]
img = open("scratch/tcg/%s_tcg.bin" % S, "rb").read(); BASE = 0x02000000
def lz(b, at):
    n = b[at + 1] | b[at + 2] << 8 | b[at + 3] << 16; out = bytearray(); ip = at + 4
    while len(out) < n:
        fl = b[ip]; ip += 1
        for k in range(8):
            if len(out) >= n: break
            if fl & (0x80 >> k):
                b0, b1 = b[ip], b[ip + 1]; ip += 2; ln = (b0 >> 4) + 3; d = (((b0 & 15) << 8) | b1) + 1
                for _ in range(ln): out.append(out[-d])
            else: out.append(b[ip]); ip += 1
    return bytes(out[:n])
os.makedirs("%s/tcg_decoded" % G, exist_ok=True)
items = []; glyphs = 0; other = collections.Counter()
for l in open("tcg/%s_graphics.tsv" % S):
    if l.startswith("program_addr"): continue
    f = l.rstrip("\n").split("\t"); a = int(f[0], 16); n = int(f[1]); comp = f[2] == "yes"; dsz = int(f[3]); cls = f[4]
    kind = {"tiles4": "tiles4", "tiles8": "tiles8", "palette": "palette", "tilemap": "map"}.get(cls)
    if cls == "tiles4_strip": glyphs += int(f[5]) if f[5].isdigit() else 0
    if not kind: other[cls] += 1; continue
    if comp:
        d = lz(img, a - BASE); assert len(d) == dsz, (f[0], len(d), dsz)
        fn = "%s/tcg_decoded/%08x.bin" % (G, a); open(fn, "wb").write(d); items.append((fn, "00000000", "00000000", str(len(d)), "Tiny Chao Garden: " + {"tiles4": "tiles", "tiles8": "tiles", "palette": "palettes", "map": "maps"}[kind], kind, f[8][:40]))
    else:
        items.append(("scratch/tcg/%s_tcg.bin" % S, "%08x" % BASE, "%08x" % a, str(n), "Tiny Chao Garden: " + {"tiles4": "tiles", "tiles8": "tiles", "palette": "palettes", "map": "maps"}[kind], kind, f[8][:40]))
# Tiles the program composes in VRAM from its own glyphs (found as sweep gaps, owner gba #834; Quill 2026-12-01). Each set is
# closed by the code that writes it, so it is enumerated here from the ROM glyphs, never taken from a capture:
#  counter strip (written to 0x06000010+32n by sub_0200a1c4 / sub_02009894, SA1 func_02008014): 24 halfwords = 12 rows from strip row
#    12*glyph+shift to tile row 4 of slot n: top tile = rows 0-3 never written (0) + strip rows s..s+3, bottom = strip rows s+4..s+11.
#    glyph 0..9 (a units/tens digit; counts capped at 99, sub_0200c1a8 cmp #0x62), shift 0..11 (wraps at 12: sub_0200a21c cmp #0xc,
#    sub_0200c474 resets to 0xb, sub_0200c030 uses it only while <= 0xb): s = 0..119 (the 11th glyph is the roll-over of 9).
#  whole-glyph strip (SA2 0x0202e91e, CpuSet 24 halfwords -> 0x06001C50+, sub_0200d538 / sub_0200f51c, glyph clamped to 0..9, after a
#    zero fill of 0x06001C40): s = 12*glyph, shift 0.
#  2-digit numbers 00..99: left digit tile (0x76+tens) OR right digit tile (0x6c+units) of the decoded set; all 100 are in VRAM tiles
#    0x7c-0xdf of every SA1 garden snapshot (sweep chao1), 100 of 100 equal to this rule.
NUMFONT = {"ASOE78": "%s/tcg_decoded/0201b418.bin" % G, "A2NE78": "%s/tcg_decoded/020235fc.bin" % G}[G]
ev = []
def composed(name, tiles, note):
    fn = "%s/tcg_decoded/composed_%s.bin" % (G, name); open(fn, "wb").write(b"".join(t for t, _ in tiles))
    items.append((fn, "00000000", "00000000", str(32 * len(tiles)), "Tiny Chao Garden: tiles composed by code", "tiles4", note[:40]))
    ev.extend("%s\t%d\t%s\t%s\n" % (name, i, t.hex(), why) for i, (t, why) in enumerate(tiles))
for l in open("tcg/%s_graphics.tsv" % S):
    f = l.rstrip("\n").split("\t")
    if f[0] == "program_addr" or f[4] != "tiles4_strip": continue
    a = int(f[0], 16); st = img[a - BASE:a - BASE + int(f[1])]; row = lambda r, k: st[4 * r:4 * r + 4 * k]
    if "0x06000010+32n" in f[7]: ss = range(120); kind = "counter"
    elif "0x06001C50" in f[7]: ss = range(0, 120, 12); kind = "glyphs"
    else: raise SystemExit("strip %08x: writer not known: %s" % (a, f[7][:80]))
    assert 4 * (max(ss) + 12) <= len(st)
    tiles = []
    for s in ss:
        tiles.append((bytes(16) + row(s, 4), "%08x rows %d-%d at tile rows 4-7 (rows 0-3 zero)" % (a, s, s + 3)))
        tiles.append((row(s + 4, 8), "%08x rows %d-%d" % (a, s + 4, s + 11)))
    composed("%s_%08x" % (kind, a), tiles, "%s strip %08x composed" % (kind, a))
nf = open(NUMFONT, "rb").read(); T = lambda t: nf[32 * t:32 * t + 32]
for k in range(10):   # the font halves: 0x6c+ digit on the right 4 px (left colour 0), 0x76+ on the left
    assert all(T(0x6c + k)[4 * r:4 * r + 2] == b"\0\0" for r in range(8)) and all(T(0x76 + k)[4 * r + 2:4 * r + 4] == b"\0\0" for r in range(8))
composed("numbers_" + os.path.basename(NUMFONT)[:-4], [(bytes(x | y for x, y in zip(T(0x76 + v // 10), T(0x6c + v % 10))),
         "%02d = tile 0x%x | tile 0x%x of %s" % (v, 0x76 + v // 10, 0x6c + v % 10, os.path.basename(NUMFONT))) for v in range(100)], "numbers 00-99 composed")
open(G + "/tcg_composed.tsv", "w").write("# set\tindex\ttile_bytes\tcomposed_from\n" + "".join(ev))
open(G + "/gfx_items_tcg.tsv", "w").write("".join("\t".join(x) + "\n" for x in items))
print(G, "tcg items", len(items), "glyph strips:", glyphs, "non-pixel rows:", dict(other), "composed tiles:", len(ev))
