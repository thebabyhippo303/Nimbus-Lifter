#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A7KE01: render the screens built from gfx sets and BG layouts, as their loaders build them (Marrow/OPUSB).

  render_a7k_screens.py ROM SCREENS.tsv OUTDIR

LoadGfxSet(set) = RequestCopyList(gUnk_0873185C[set]) (knidl src/mode_gfx_loaders.c:65-68): TransferNodes {cmd: mode bits 0-3, size
bits 8-31; src; dst} to cmd 0, executed here as main_copy_queue.c:104-210 does: 1/2/5 copy, 3 copy 0x200-byte rows to dst stride 0x400,
4 the same from dst + 0x200, 6 fill a halfword, 8 LZ77UnCompVram. LoadBgLayout(n) = ApplyBgLayout(gUnk_08730884[n])
(link_run_frames.c:192-205): a non-zero entry sets BGxCNT, zero keeps the earlier value. Memory is simulated as the game has it: BG/OBJ
VRAM 0x06000000-0x06017FFF, the WRAM staging buffers (0x02020000.., 0x02028000..) and the palette shadow at 0x03001270 (BG colours,
OBJ colours at +0x200) that the VBlank copies to palette RAM.

SCREENS.tsv: screen, state, step, load, arg (the screen survey's form): load = layout (arg = layout id) | gfxset (arg = set id) | lz77
(arg = src:dst) | huff (arg = src:dst, HuffUnComp then LZ77) | copy (arg = src:dst:bytes) | palette (arg = src:colour:count). Steps run in order per (screen, state).
After a state's loads, every BG whose screen block that state wrote is drawn over its whole BGCNT screen size from its char base (4bpp or
8bpp by BGCNT bit 7): a BG is drawn only when every tile its map names and every colour it uses was loaded in that state (else
skipped.tsv). Output form as render_bound.py: OUTDIR/screens/<sha1-16>.png + LAYOUT.tsv, index.tsv, skipped.tsv, drawn_tiles.txt.
"""
import collections, hashlib, os, struct, sys
import numpy as np
from PIL import Image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[3]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1
SETS, LAYOUTS = 0x0873185C, 0x08730884
VRAM, PALSH = 0x06000000, 0x03001270


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def rgba(c, i):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i == 0 else 255)


def lz77(at):
    at -= B; n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16; o = bytearray(); ip = at + 4
    while len(o) < n:
        fl = rom[ip]; ip += 1
        for b in range(8):
            if len(o) >= n:
                break
            if fl & (0x80 >> b):
                b0, b1 = rom[ip], rom[ip + 1]; ip += 2; d = (((b0 & 15) << 8) | b1) + 1
                for _ in range((b0 >> 4) + 3):
                    o.append(o[-d])
            else:
                o.append(rom[ip]); ip += 1
    return bytes(o[:n])


def huff(at):
    """BIOS HuffUnComp (SWI 0x13), as a7k_gfx.py:78-104: header 0x2N | size << 8, tree size byte, tree from +4 (root at +5), then
    32-bit words read MSB first; node offset bits 0-5, bit 7 / bit 6 = left / right child is a leaf"""
    u8 = lambda a: rom[a - B]
    bits = u8(at) & 0xF; n = u8(at + 1) | u8(at + 2) << 8 | u8(at + 3) << 16
    tree = at + 4; ip = tree + (u8(tree) + 1) * 2; root = tree + 1
    out = bytearray(); acc = nacc = 0; node = root
    while len(out) < n:
        word = u32(ip); ip += 4
        for k in range(31, -1, -1):
            bit = (word >> k) & 1; v = u8(node); nxt = (node & ~1) + ((v & 0x3F) << 1) + 2 + bit
            if v & (0x80 >> bit):
                acc |= u8(nxt) << nacc; nacc += bits; node = root
                if nacc == 8:
                    out.append(acc & 0xFF); acc = nacc = 0
                    if len(out) >= n:
                        break
            else:
                node = nxt
    return bytes(out[:n])


def lz77_bytes(d):
    n = d[1] | d[2] << 8 | d[3] << 16; o = bytearray(); ip = 4
    while len(o) < n:
        fl = d[ip]; ip += 1
        for b in range(8):
            if len(o) >= n:
                break
            if fl & (0x80 >> b):
                b0, b1 = d[ip], d[ip + 1]; ip += 2; dd = (((b0 & 15) << 8) | b1) + 1
                for _ in range((b0 >> 4) + 3):
                    o.append(o[-dd])
            else:
                o.append(d[ip]); ip += 1
    return bytes(o[:n])


class Mem:
    """the address ranges a screen loader writes: VRAM, the WRAM staging buffers, the palette shadow"""
    REGIONS = {'vram': (0x06000000, 0x18000), 'wram': (0x02020000, 0x10000), 'pal': (PALSH, 0x400)}

    def __init__(self):
        self.buf = {k: bytearray(n) for k, (a, n) in self.REGIONS.items()}
        self.ok = {k: bytearray(n) for k, (a, n) in self.REGIONS.items()}
        self.vram_written = bytearray(0x18000)          # written in this state (screen blocks a state actually uses)

    def where(self, a):
        for k, (base, n) in self.REGIONS.items():
            if base <= a < base + n:
                return k, a - base
        return None, None

    def read(self, a, n):
        if B <= a < B + len(rom):
            return bytes(rom[a - B:a - B + n]), True
        k, o = self.where(a)
        if k is None:
            return bytes(n), False
        return bytes(self.buf[k][o:o + n]), all(self.ok[k][o:o + n])

    def write(self, a, data, valid=True):
        k, o = self.where(a)
        if k is None:
            return
        n = min(len(data), len(self.buf[k]) - o)
        self.buf[k][o:o + n] = data[:n]; self.ok[k][o:o + n] = (b'\1' if valid else b'\0') * n
        if k == 'vram':
            self.vram_written[o:o + n] = b'\1' * n


def run_set(mem, s):
    p = u32(SETS + 4 * s)
    while u32(p):
        cmd, src, dst = u32(p), u32(p + 4), u32(p + 8); mode, size = cmd & 15, cmd >> 8
        if mode in (1, 2, 5):
            d, v = mem.read(src, size); mem.write(dst, d, v)
        elif mode in (3, 4):
            if mode == 4:
                dst += 0x200
            while size:
                c = min(size, 0x200); d, v = mem.read(src, c); mem.write(dst, d, v); size -= c; src += 0x200; dst += 0x400
        elif mode == 6:
            mem.write(dst, struct.pack('<H', src & 0xFFFF) * (size // 2))
        elif mode == 8:
            mem.write(dst, lz77(src))
        p += 12


layouts = []; index = []; skipped = []; drawn = set(); done = set()
def save(img):
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, 'screens'); os.makedirs(d, exist_ok=True)
    if not os.path.exists(os.path.join(d, name)):
        im.save(os.path.join(d, name))
        for y in range(0, img.shape[0], 8):
            for x in range(0, img.shape[1], 8):
                blk = img[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
                if len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                    layouts.append((name, x, y, identity(blk.tobytes())))
    return name


def draw_state(name, mem, bgcnt, cite):
    for bg in range(4):
        cnt = bgcnt[bg]
        if not cnt:
            continue
        cb, sb, c256, size = ((cnt >> 2) & 3) * 0x4000, ((cnt >> 8) & 31) * 0x800, bool(cnt & 0x80), cnt >> 14
        w, h = ((32, 32), (64, 32), (32, 64), (64, 64))[size]
        blocks = [sb + 0x800 * k for k in range((w // 32) * (h // 32))]
        if not any(any(mem.vram_written[b:b + 0x800]) for b in blocks):
            continue                                   # this state never wrote the BG's map: not its screen
        if len(blocks) > 1 and not all(all(mem.ok['vram'][b:b + 0x800]) for b in blocks):
            # the BG's screen size reaches a block this state never loaded: draw each fully loaded 32x32 block by itself
            for k, b0 in enumerate(blocks):
                if all(mem.ok['vram'][b0:b0 + 0x800]) and any(mem.vram_written[b0:b0 + 0x800]):
                    draw_layer('%s BG%d block %d' % (name, bg, k), mem, cnt, cb, c256, [b0], 32, 32, 0, cite)
            continue
        draw_layer('%s BG%d' % (name, bg), mem, cnt, cb, c256, blocks, w, h, size, cite)


def draw_layer(name, mem, cnt, cb, c256, blocks, w, h, size, cite):
    if True:
        key = (cnt, bytes(mem.buf['vram'][cb:cb + 0x10000]), b''.join(bytes(mem.buf['vram'][b:b + 0x800]) for b in blocks), bytes(mem.buf['pal'][:0x200]))
        if key in done:
            return
        done.add(key)
        idx = np.zeros((8 * h, 8 * w), np.int16); pend = []; bad = ''
        for ty in range(h):
            for tx in range(w):
                blk_i = (ty // 32) * (w // 32) + tx // 32 if size != 2 else ty // 32
                ma = blocks[blk_i] + 2 * (32 * (ty % 32) + tx % 32)
                if not mem.ok['vram'][ma]:
                    bad = 'map cell %d,%d (VRAM %05x) never loaded' % (tx, ty, ma); break
                e = mem.buf['vram'][ma] | mem.buf['vram'][ma + 1] << 8
                tsz = 64 if c256 else 32; a = cb + tsz * (e & 0x3ff)
                if a + tsz > 0x10000 or not all(mem.ok['vram'][a:a + tsz]):
                    bad = 'map names tile %d (VRAM %05x) the state never loads' % (e & 0x3ff, a); break
                t = bytes(mem.buf['vram'][a:a + tsz])
                if c256:
                    pend += [t[:32], t[32:]]; blk = np.frombuffer(t, np.uint8).reshape(8, 8).astype(np.int16)
                else:
                    pend.append(t); d = np.frombuffer(t, np.uint8); blk = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
                if e & 0x400: blk = blk[:, ::-1]
                if e & 0x800: blk = blk[::-1, :]
                if not c256:
                    blk = np.where(blk > 0, blk + 16 * (e >> 12), 0)
                idx[8 * ty:8 * ty + 8, 8 * tx:8 * tx + 8] = blk
            if bad:
                break
        if not bad:
            used = sorted(set(np.unique(idx).tolist()) - {0})
            miss = [u for u in used if (u % 16 or c256) and not all(mem.ok['pal'][2 * u:2 * u + 2])]
            if miss:
                bad = 'map uses colours the state never loads: %s' % miss[:8]
        if bad:
            skipped.append((name, '', bad)); return
        lut = np.array([rgba(mem.buf['pal'][2 * i] | mem.buf['pal'][2 * i + 1] << 8, i if c256 else i % 16) for i in range(256)], np.uint8)
        img = lut[idx]; img[(idx == 0) if c256 else (idx % 16 == 0)] = 0
        fn = save(img); drawn.update(pend)
        index.append(('screen', '%s (BGCNT %04x)' % (name, cnt), cite, 'screens/' + fn))


states = collections.OrderedDict()
for line in open(sys.argv[2]):
    if line.startswith('#') or line.startswith('screen\t'):
        continue
    f = line.rstrip('\n').split('\t')
    states.setdefault((f[0], f[1]), []).append(f)
for (screen, state), steps in states.items():
    mem = Mem(); bgcnt = [0, 0, 0, 0]; cites = []; bad = ''
    for f in sorted(steps, key=lambda f: int(f[2])):
        load, arg = f[3], f[4]; cites.append(f[7] if len(f) > 7 else '')
        try:
            if load == 'layout':
                p = u32(LAYOUTS + 4 * int(arg, 0))
                for k in range(4):
                    if u16(p + 2 + 2 * k):
                        bgcnt[k] = u16(p + 2 + 2 * k)
            elif load == 'gfxset':
                run_set(mem, int(arg, 0))
            elif load == 'lz77':
                s, d = (int(x, 16) for x in arg.split(':')); mem.write(d, lz77(s))
            elif load == 'huff':                      # HuffUnComp to a WRAM buffer, then LZ77UnCompVram (mode_gfx_loaders.c:161-194)
                s, d = (int(x, 16) for x in arg.split(':')); mem.write(d, lz77_bytes(huff(s)))
            elif load == 'copy':
                s, d, n = (int(x, 16) for x in arg.split(':')); dd, v = mem.read(s, n); mem.write(d, dd, v)
            elif load == 'palette':
                s, c, n = (int(x, 16) for x in arg.split(':')); dd, v = mem.read(s, 2 * n); mem.write(PALSH + 2 * c, dd, v)
        except (ValueError, IndexError, struct.error) as e:
            bad = 'step %s %s %s: %s' % (f[2], load, arg, e); break
    if bad:
        skipped.append(('%s / %s' % (screen, state), '-', bad)); continue
    draw_state('%s / %s' % (screen, state), mem, bgcnt, '; '.join(c for c in cites if c)[:300])
os.makedirs(os.path.join(OUT, 'screens'), exist_ok=True)
with open(os.path.join(OUT, 'screens', 'LAYOUT.tsv'), 'w') as f:
    f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
    for row in layouts:
        f.write('%s\t%d\t%d\t%016x\n' % row)
with open(os.path.join(OUT, 'drawn_tiles.txt'), 'w') as f:
    for t in sorted(drawn):
        f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as f:
    f.write('# kind\titem\tsource\tfile\n')
    for row in index:
        f.write('\t'.join(row) + '\n')
with open(os.path.join(OUT, 'skipped.tsv'), 'w') as f:
    f.write('# state\tbg\treason\n')
    for row in skipped:
        f.write('\t'.join(row) + '\n')
print('BG layers drawn', len(index), 'images', len({r[-1] for r in index}), 'skipped', len(skipped), 'tiles drawn', len(drawn))
