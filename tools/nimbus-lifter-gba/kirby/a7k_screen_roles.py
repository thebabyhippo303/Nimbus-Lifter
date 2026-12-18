#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A7KE01: what each screen load IS to the BG that reads it, map or tiles, from the screens' own loads and layouts (Marrow/OPUSB).

  a7k_screen_roles.py ROM SCREENS.tsv OUT.tsv

Replays every (screen, state) of SCREENS.tsv exactly as render_a7k_screens.py does (LoadBgLayout BGCNTs, LoadGfxSet TransferNodes in
main_copy_queue.c:104-210 order, direct LZ77 / Huffman / copy steps), tagging every byte written to VRAM or the WRAM staging buffers
with the ROM object it came from (copies out of WRAM keep the tag). Then, for every BG whose BGCNT the state's layout sets and whose
screen blocks the state wrote (the BGs render_a7k_screens.py draws): bytes in its screen blocks (BGCNT bits 8-12, size bits 14-15) are
read by the hardware as map entries, and the tiles those entries name (char base BGCNT bits 2-3, 4bpp/8bpp by bit 7) as pixels. An
object is a 'map' when some such BG reads its bytes as map entries, 'tiles' when one reads them as pixels, 'both' when both happen.
OUT.tsv: rom, role, states (count), first evidence (state, BG, BGCNT, VRAM range). a7k_gfx.py reads it (--screen-roles) to count
the 'map' objects as maps.
"""
import collections, struct, sys

B = 0x08000000
rom = open(sys.argv[1], 'rb').read()
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
SETS, LAYOUTS = 0x0873185C, 0x08730884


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
    """as render_a7k_screens.py (BIOS HuffUnComp)"""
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


class Tags:
    """the ROM object each byte of VRAM / WRAM staging came from (0: none, a fill)"""
    REGIONS = {'vram': (0x06000000, 0x18000), 'wram': (0x02020000, 0x10000)}

    def __init__(self):
        self.tag = {k: [0] * n for k, (a, n) in self.REGIONS.items()}
        self.vram_written = bytearray(0x18000)

    def where(self, a):
        for k, (base, n) in self.REGIONS.items():
            if base <= a < base + n:
                return k, a - base
        return None, None

    def read(self, a, n):
        if B <= a < B + len(rom):
            return [a] * n
        k, o = self.where(a)
        return self.tag[k][o:o + n] if k else [0] * n

    def write(self, a, tags):
        k, o = self.where(a)
        if k is None:
            return
        n = min(len(tags), len(self.tag[k]) - o)
        self.tag[k][o:o + n] = tags[:n]
        if k == 'vram':
            self.vram_written[o:o + n] = b'\1' * n


def run_set(mem, s):
    p = u32(SETS + 4 * s)
    while u32(p):
        cmd, src, dst = u32(p), u32(p + 4), u32(p + 8); mode, size = cmd & 15, cmd >> 8
        if mode in (1, 2, 5):
            mem.write(dst, mem.read(src, size))
        elif mode in (3, 4):
            if mode == 4:
                dst += 0x200
            while size:
                c = min(size, 0x200); mem.write(dst, mem.read(src, c)); size -= c; src += 0x200; dst += 0x400
        elif mode == 6:
            mem.write(dst, [0] * size)
        elif mode == 8:
            mem.write(dst, [src] * len(lz77(src)))
        p += 12


roles = collections.defaultdict(lambda: {'map': [], 'tiles': []})
states = collections.OrderedDict()
for line in open(sys.argv[2]):
    if line.startswith('#') or line.startswith('screen\t'):
        continue
    f = line.rstrip('\n').split('\t')
    states.setdefault((f[0], f[1]), []).append(f)
for (screen, state), steps in states.items():
    mem = Tags(); bgcnt = [0, 0, 0, 0]
    for f in sorted(steps, key=lambda f: int(f[2])):
        load, arg = f[3], f[4]
        if load == 'layout':
            p = u32(LAYOUTS + 4 * int(arg, 0))
            for k in range(4):
                if u16(p + 2 + 2 * k):
                    bgcnt[k] = u16(p + 2 + 2 * k)
        elif load == 'gfxset':
            run_set(mem, int(arg, 0))
        elif load == 'lz77':
            s, d = (int(x, 16) for x in arg.split(':')); mem.write(d, [s] * len(lz77(s)))
        elif load == 'huff':
            s, d = (int(x, 16) for x in arg.split(':')); mem.write(d, [s] * len(lz77_bytes(huff(s))))
        elif load == 'copy':
            s, d, n = (int(x, 16) for x in arg.split(':')); mem.write(d, mem.read(s, n))
    # the final VRAM bytes, for the map entries
    vbytes = bytearray(0x18000)
    # rebuild the byte values with the same replay (values are needed to follow map entries to tiles)
    vals = {'vram': bytearray(0x18000), 'wram': bytearray(0x10000)}

    def vread(a, n):
        if B <= a < B + len(rom):
            return bytes(rom[a - B:a - B + n])
        k, o = mem.where(a)
        return bytes(vals[k][o:o + n]) if k else bytes(n)

    def vwrite(a, d):
        k, o = mem.where(a)
        if k:
            n = min(len(d), len(vals[k]) - o); vals[k][o:o + n] = d[:n]
    for f in sorted(steps, key=lambda f: int(f[2])):
        load, arg = f[3], f[4]
        if load == 'gfxset':
            p = u32(SETS + 4 * int(arg, 0))
            while u32(p):
                cmd, src, dst = u32(p), u32(p + 4), u32(p + 8); mode, size = cmd & 15, cmd >> 8
                if mode in (1, 2, 5):
                    vwrite(dst, vread(src, size))
                elif mode in (3, 4):
                    dd = dst + (0x200 if mode == 4 else 0); ss = src
                    while size:
                        c = min(size, 0x200); vwrite(dd, vread(ss, c)); size -= c; ss += 0x200; dd += 0x400
                elif mode == 6:
                    vwrite(dst, struct.pack('<H', src & 0xFFFF) * (size // 2))
                elif mode == 8:
                    vwrite(dst, lz77(src))
                p += 12
        elif load == 'lz77':
            s, d = (int(x, 16) for x in arg.split(':')); vwrite(d, lz77(s))
        elif load == 'huff':
            s, d = (int(x, 16) for x in arg.split(':')); vwrite(d, lz77_bytes(huff(s)))
        elif load == 'copy':
            s, d, n = (int(x, 16) for x in arg.split(':')); vwrite(d, vread(s, n))
    v = vals['vram']; tag = mem.tag['vram']
    for bg in range(4):
        cnt = bgcnt[bg]
        if not cnt:
            continue
        cb, sb, c256, size = ((cnt >> 2) & 3) * 0x4000, ((cnt >> 8) & 31) * 0x800, bool(cnt & 0x80), cnt >> 14
        nblk = (1, 2, 2, 4)[size]
        blocks = [sb + 0x800 * k for k in range(nblk)]
        if not any(any(mem.vram_written[b:b + 0x800]) for b in blocks):
            continue
        ev = '%s / %s BG%d (BGCNT %04x)' % (screen, state, bg, cnt)
        seen_map, seen_tiles = set(), set()
        for b0 in blocks:
            for o in range(b0, min(b0 + 0x800, 0x10000), 2):
                if not mem.vram_written[o]:
                    continue
                t = tag[o]
                if t:
                    seen_map.add(t)
                e = v[o] | v[o + 1] << 8; tsz = 64 if c256 else 32; a = cb + tsz * (e & 0x3ff)
                if a + tsz <= 0x10000:
                    for q in range(a, a + tsz, 32):
                        if tag[q]:
                            seen_tiles.add(tag[q])
        for t in seen_map:
            roles[t]['map'].append(ev + ' screen blocks %05x-%05x' % (sb, sb + 0x800 * nblk - 1))
        for t in seen_tiles:
            roles[t]['tiles'].append(ev + ' char base %05x' % cb)
with open(sys.argv[3], 'w') as f:
    f.write('# rom\trole\tstates_as_map\tstates_as_tiles\tfirst evidence\n')
    for t in sorted(roles):
        r = roles[t]; role = 'both' if r['map'] and r['tiles'] else ('map' if r['map'] else 'tiles')
        f.write('%08x\t%s\t%d\t%d\t%s\n' % (t, role, len(r['map']), len(r['tiles']), (r['map'] or r['tiles'])[0]))
c = collections.Counter('both' if r['map'] and r['tiles'] else ('map' if r['map'] else 'tiles') for r in roles.values())
print('objects read by drawn BGs', len(roles), dict(c))
