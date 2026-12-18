#!/usr/bin/env python3
"""render_bound.py ROM WALKDIR DEPTH8.tsv OUTDIR --engine 1|2|3

Static lift of the bound graphics of a Sonic Advance cart for the pack builder: pictures composed from the ROM only, the
Taiketsu way (static-decode/render_frames.py:1-11, 119-121). Reads agb_sat_inventory.py's walk (frames.tsv, anims.tsv,
tilemaps.tsv, summary.json).
  sprites   every frame whose own script loads both its tiles and its palette: the frame record's OAM pieces placed in its
            width x height box as the engine places them (sprite.c DisplaySprite: x = attr1 & 0x1FF, y = attr0 & 0xFF; the record's
            flip mirrors a piece's position and toggles its flip bits; SA3 keeps the flips in oamIndex bits 14/15; piece 0 on top), tiles
            from the block the script's GetTiles loaded (1D mapping; an 8bpp tileNum is doubled in every engine), colours from the script's GetPalette
            (numColors at insertOffset of the sprite's palette slot; a piece's bank is relative to that slot).
  bg        every Tilemap record with a palette: xTiles x yTiles from its map (tile, h/v flip, bank; a u8 map is an affine BG:
            plain tile numbers); stage layers: every metatile (12 x 12 tiles) of its metatile array that a layer map uses.
Pixels of colour index 0 are transparent; 5-bit colour expands as (c<<3)|(c>>2). Frames or cells that need tiles or colours the
script/record did not load are not drawn and are listed (skipped.tsv). OUTDIR/<set>/<hash>.png (content hash), OUTDIR/index.tsv
(what -> file), OUTDIR/<set>/LAYOUT.tsv (name, x, y, FNV-1a 64 RGBA tile key with transparent pixels zeroed, as agb_assets_build.py).
Pictures are game data: OUTDIR goes outside the tree. Taught by SABA (Quill/OPUSC, GBA sweep 2026-12-01).
"""
import argparse, ast, bisect, collections, hashlib, json, os, struct, sys
import numpy as np
from PIL import Image

B = 0x08000000
OBJ = {(0, 0): (8, 8), (0, 1): (16, 16), (0, 2): (32, 32), (0, 3): (64, 64), (1, 0): (16, 8), (1, 1): (32, 8), (1, 2): (32, 16), (1, 3): (64, 32),
       (2, 0): (8, 16), (2, 1): (8, 32), (2, 2): (16, 32), (2, 3): (32, 64)}
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


class Rom:
    def __init__(self, p, base=B):
        self.b = open(p, 'rb').read(); self.base = base

    def u16(self, a):
        return struct.unpack_from('<H', self.b, a - self.base)[0]

    def raw(self, a, n):
        return self.b[a - self.base:a - self.base + n]


def rgba(c, transparent):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if transparent else 255)


def palarr(vpal):
    arr = np.zeros((256, 4), np.uint8); ok = np.zeros(256, bool)
    for i, c in enumerate(vpal):
        if c is not None:
            arr[i] = rgba(c, False); ok[i] = True
    return arr, ok


def tile4(d):
    a = np.frombuffer(d, np.uint8)
    return np.stack([a & 15, a >> 4], -1).reshape(8, 8)


def tile8(d):
    return np.frombuffer(d, np.uint8).reshape(8, 8).copy()


class Out:
    def __init__(self, root):
        self.root = root; self.layout = collections.defaultdict(list); self.index = []; self.skipped = []; self.written = collections.Counter(); self.seen = set(); self.drawn = set()

    def save(self, st, img, cells, what):
        """img: HxWx4 uint8; cells: [(x, y)] 8x8 cells that hold drawn tiles"""
        im = Image.fromarray(img, 'RGBA')
        h = hashlib.sha1(img.tobytes() + bytes(str(img.shape), 'ascii')).hexdigest()[:16]
        name = h + '.png'; d = os.path.join(self.root, st); os.makedirs(d, exist_ok=True)
        if (st, name) not in self.seen:
            self.seen.add((st, name)); im.save(os.path.join(d, name)); self.written[st] += 1
            for x, y in cells:
                blk = img[y:y + 8, x:x + 8].copy()
                if blk.shape[:2] != (8, 8):
                    continue
                blk[blk[..., 3] == 0] = 0
                if len({tuple(q) for q in blk.reshape(-1, 4)}) < 2:
                    continue
                self.layout[st].append((name, x, y, identity(blk.tobytes())))
        self.index.append((what, '%s/%s' % (st, name)))

    def close(self):
        for st, rows in self.layout.items():
            with open(os.path.join(self.root, st, 'LAYOUT.tsv'), 'w') as f:
                f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
                for n, x, y, k in rows:
                    f.write('%s\t%d\t%d\t%016x\n' % (n, x, y, k))
        with open(os.path.join(self.root, 'index.tsv'), 'w') as f:
            f.write('# what\tfile\n')
            for w, p in self.index:
                f.write('%s\t%s\n' % (w, p))
        with open(os.path.join(self.root, 'drawn_tiles.txt'), 'w') as f:   # every source tile drawn into an emitted image: depth, sha1 of its bytes
            for d, raw in sorted(self.drawn):
                f.write('%d %s\n' % (d, hashlib.sha1(raw).hexdigest()))
        with open(os.path.join(self.root, 'skipped.tsv'), 'w') as f:
            f.write('# what\twhy\n')
            for w, why in self.skipped:
                f.write('%s\t%s\n' % (w, why))


def sprites(rom, wd, engine, out):
    sm = json.load(open(os.path.join(wd, 'summary.json')))['sprites']
    t4, t8, palb = int(sm['tiles_4bpp'], 16), int(sm['tiles_8bpp'], 16), int(sm['palettes'], 16)
    oam_of = {}
    for l in open(os.path.join(wd, 'anims.tsv')):
        if not l.startswith('#'):
            f = l.split('\t'); oam_of[int(f[0])] = int(f[5], 16)
    for l in open(os.path.join(wd, 'frames.tsv')):
        if l.startswith('#'):
            continue
        f = l.rstrip('\n').split('\t'); a, fr, rec = int(f[0]), int(f[1]), int(f[2], 16)
        what = 'sprite anim %d frame %d record %08x' % (a, fr, rec)
        tl = ast.literal_eval(f[10]) if f[10] != 'None' else None; pl = ast.literal_eval(f[11]) if f[11] != 'None' else None
        if not tl or not pl:
            out.skipped.append((what, 'no tile load' if not tl else 'no palette load in its own script (unbound)')); continue
        W, H = int(f[6]), int(f[7]); ns = int(f[5]); raw16 = rom.u16(rec)
        oi = (raw16 & 0x3fff) if engine == 3 else rom.b[rec - rom.base + 1]
        fx, fy = ((raw16 >> 14) & 1, (raw16 >> 15) & 1) if engine == 3 else (rom.b[rec - rom.base] & 1, (rom.b[rec - rom.base] >> 1) & 1)
        dep, first, cnt = tl
        blk = rom.raw((t4 + 32 * first) if dep == 4 else (t8 + 64 * first), cnt * (32 if dep == 4 else 64))
        vpal = [None] * 256; pid, ncol, ins = pl
        for j in range(ncol):
            if ins + j < 256:
                vpal[ins + j] = rom.u16(palb + 2 * (pid * 16 + j))
        if W <= 0 or H <= 0 or W > 512 or H > 512 or not oam_of.get(a):
            out.skipped.append((what, 'empty or oversized box %dx%d' % (W, H))); continue
        idx = np.zeros((H, W), np.int16) - 1; bank = np.zeros((H, W), np.int16); bpp8 = np.zeros((H, W), bool); cells = []; bad = None; pend = set()
        for i in reversed(range(ns)):   # piece 0 is on top (OamMalloc order): draw the last piece first
            o = oam_of[a] + 6 * (oi + i)
            a0, a1, a2 = rom.u16(o), rom.u16(o + 2), rom.u16(o + 4)
            pw, ph = OBJ.get((a0 >> 14, a1 >> 14), (0, 0))
            if not pw:
                bad = 'piece %d: shape/size %d/%d' % (i, a0 >> 14, a1 >> 14); break
            x, y = a1 & 0x1ff, a0 & 0xff; hf, vf = (a1 >> 12) & 1, (a1 >> 13) & 1; e8 = bool(a0 & 0x2000)
            tn = a2 & 0x3ff; pb = a2 >> 12
            if e8:   # every engine doubles an 8bpp piece's tile number (sa1/sa2/sa3 sprite.c: attr2 += attr2 & 0x3FF when attr0 & 0x2000)
                tn *= 2
            if fy:
                vf ^= 1; y = H - ph - y
            if fx:
                hf ^= 1; x = W - pw - x
            tw = pw // 8; unit = 64 if e8 else 32
            for k in range((pw // 8) * (ph // 8)):
                off = tn * 32 + k * unit
                if off + unit > len(blk):
                    bad = 'piece %d tile %d outside the %d B block the script loaded' % (i, k, len(blk)); break
                px = tile8(blk[off:off + 64]) if e8 else tile4(blk[off:off + 32])
                draw_raw = (8 if e8 else 4, bytes(blk[off:off + unit]))
                cx, cy = (k % tw) * 8, (k // tw) * 8
                if hf: cx = pw - 8 - cx; px = px[:, ::-1]
                if vf: cy = ph - 8 - cy; px = px[::-1, :]
                X, Y = x + cx, y + cy
                if X < 0 or Y < 0 or X + 8 > W or Y + 8 > H:
                    continue
                on = px > 0   # only drawn pixels take this piece's index, bank and depth
                idx[Y:Y + 8, X:X + 8] = np.where(on, px, idx[Y:Y + 8, X:X + 8])
                bank[Y:Y + 8, X:X + 8] = np.where(on, pb, bank[Y:Y + 8, X:X + 8]); bpp8[Y:Y + 8, X:X + 8] = np.where(on, e8, bpp8[Y:Y + 8, X:X + 8])
                cells.append((X, Y)); pend.add(draw_raw)
            if bad:
                break
        if bad:
            out.skipped.append((what, bad)); continue
        arr, ok = palarr(vpal)
        valid = idx > 0
        ci = np.where(bpp8, idx, bank * 16 + idx).clip(0, 255)
        if not ok[ci[valid]].all():
            out.skipped.append((what, '%d pixels use colours the script did not load' % int((~ok[ci[valid]]).sum()))); continue
        img = np.zeros((H, W, 4), np.uint8); img[valid] = arr[ci[valid]]
        out.drawn |= pend
        out.save('sprites', img, cells, what)


def bgs(rom, wd, d8, engine, out):
    mi = 1 if engine == 1 else 2
    msz = {}
    for l in open(os.path.join(wd, 'regions.tsv')):
        if not l.startswith('#'):
            f = l.rstrip('\n').split('\t')
            if len(f) > 2 and f[2] == 'bg-maps': msz[int(f[0], 16)] = int(f[1])
    # a zone background record has no palette of its own (SA1 decomp zone_1_act_1_bg: .palette = NULL, .palLength = the zone fg
    # palette's length): it uses the palette the zone's foreground stage record loads; that record is just before it in gTilemaps
    rowsx = [l.rstrip('\n').split('\t') for l in open(os.path.join(wd, 'tilemaps.tsv')) if not l.startswith('#')]
    by_idx = {int(r[15]): r for r in rowsx if int(r[15]) >= 0}
    starts_all = sorted(set(int(r[c], 16) for r in rowsx for c in (0, 6, 9, 12, 13) if int(r[c], 16)))
    done_meta = set()
    fg_pal_of = {}
    for r in rowsx:
        i = int(r[15])
        if int(r[9], 16) == 0 and i >= 0:
            for j in (i - 1, i - 2):
                q = by_idx.get(j)
                if q and int(q[14]) and int(q[9], 16):
                    fg_pal_of[r[0]] = (int(q[9], 16), int(q[10]), int(q[11]), q[0]); break
    for l in open(os.path.join(wd, 'tilemaps.tsv')):
        if l.startswith('#'):
            continue
        f = l.rstrip('\n').split('\t'); rec = f[0]; x, y = int(f[1]), int(f[2]); t = int(f[6], 16); span = int(f[8])
        p = int(f[9], 16); po, pln = int(f[10]), int(f[11]); m = int(f[12], 16); mm = int(f[13], 16); st = int(f[14])
        what = 'bg record %s' % rec
        if not p and rec in fg_pal_of:
            p, po, pln, src = fg_pal_of[rec]; what += ' (palette of the zone fg record %s)' % src
        if not t or not p:
            out.skipped.append((what, 'no tiles in the record (VRAM block sent separately)' if not t else 'no palette in the record (unbound)')); continue
        affine = (not st) and m and msz.get(m) == x * y   # one byte an entry: affine BG, 8bpp by hardware
        dep = 8 if (t in d8 or affine) else 4; ts = 64 if dep == 8 else 32; nt = span // ts; tiles = rom.raw(t, span)
        vpal = [None] * 256
        for j in range(pln):
            if po + j < 256:
                vpal[po + j] = rom.u16(p + 2 * j)
        arr, ok = palarr(vpal)
        def draw(entries, w, h, u8, tiles_override=None):
            ci = np.zeros((h * 8, w * 8), np.int16); cells = []; miss = 0; pend = set()
            for k, e in enumerate(entries):
                ti = e if u8 else e & 0x3ff
                if ti >= nt:
                    miss += 1; continue
                tl_ = tiles_override if tiles_override is not None else tiles
                px = tile8(tl_[ti * 64:ti * 64 + 64]) if dep == 8 else tile4(tl_[ti * 32:ti * 32 + 32])
                if not u8:
                    if e & 0x400: px = px[:, ::-1]
                    if e & 0x800: px = px[::-1, :]
                bk = 0 if (u8 or dep == 8) else (e >> 12)
                pend.add((dep, bytes((tiles_override if tiles_override is not None else tiles)[ti * ts:ti * ts + ts])))
                X, Y = (k % w) * 8, (k // w) * 8
                ci[Y:Y + 8, X:X + 8] = np.where(px > 0, bk * 16 + px.astype(np.int16) if dep == 4 else px.astype(np.int16), 0)
                cells.append((X, Y))
            valid = ci > 0
            miss += int((~ok[ci[valid]]).sum())
            img = np.zeros((h * 8, w * 8, 4), np.uint8); img[valid] = arr[ci[valid]]
            if not miss: out.drawn |= pend
            return img, cells, miss
        if st:
            # metatiles: 144 u16 each at the record's map pointer. Every metatile of the array is drawn (the array ends at the next
            # structure a record names), the ones a layer map places and the ones none does (labelled apart). Animated stage tiles:
            # the engine copies frame k (the k-th animTileSize block after tilesSize) over the start of the tileset in VRAM
            # (background.c UpdateBgAnimationTiles), so a metatile that uses those tiles is drawn once per frame.
            mw, mh = rom.u16(int(rec, 16) + 0x20), rom.u16(int(rec, 16) + 0x22)
            used = set(rom.b[mm - rom.base:mm - rom.base + mw * mh]) if mi == 1 else set(struct.unpack_from('<%dH' % (mw * mh), rom.b, mm - rom.base))
            k_end = bisect.bisect_right(starts_all, m); nxt = starts_all[k_end] if k_end < len(starts_all) else rom.base + len(rom.b)
            nmeta = max((nxt - m) // 288, max(used) + 1 if used else 0)
            if (int(rec, 16), m) in done_meta:
                continue
            done_meta.add((int(rec, 16), m))
            tsz, ats, afc = int(f[7]), int(f[3]), int(f[4])
            nanim = ats // ts if afc else 0
            base_tiles = tiles
            for k in range(nmeta):
                if m - rom.base + 288 * (k + 1) > len(rom.b):
                    break
                ents = struct.unpack_from('<144H', rom.b, m - rom.base + 288 * k)
                lab = '%s metatile %d%s' % (what, k, '' if k in used else ' (no layer map places it)')
                img, cells, miss = draw(ents, 12, 12, False)
                if miss:
                    out.skipped.append((lab, '%d tiles or colours outside the record' % miss))
                else:
                    out.save('stage-metatiles', img, cells, lab)
                if nanim and any((e & 0x3ff) < nanim for e in ents):
                    for fr in range(afc):
                        blk = base_tiles[tsz + fr * ats:tsz + (fr + 1) * ats]
                        if len(blk) < ats:
                            break
                        img, cells, miss = draw(ents, 12, 12, False, blk + base_tiles[ats:])
                        if not miss:
                            out.save('stage-metatiles-animated', img, cells, '%s animation frame %d' % (lab, fr))
        elif m:
            if affine:
                ents = rom.b[m - rom.base:m - rom.base + x * y]; u8 = True
            else:
                ents = struct.unpack_from('<%dH' % (x * y), rom.b, m - rom.base); u8 = False
            img, cells, miss = draw(ents, x, y, u8)
            if miss:
                out.skipped.append((what, '%d tiles or colours outside the record' % miss)); continue
            out.save('bg', img, cells, what)


def litbind(rom, path, d8, out):
    """code-loaded tiles bound to a palette (and a map) named beside them in one literal pool or table row (litbind.py):
    with a map: the screen; without one: a sheet of the tiles in their order, 16 to a row, palette bank 0 = the bound palette."""
    for l in open(path):
        if l.startswith('#') or not l.strip():
            continue
        t, n, p, pn, m, ev = l.rstrip('\n').split('\t'); t = int(t, 16); n = int(n); p = int(p, 16); pn = int(pn)
        dep = 8 if t in d8 else 4; ts = 64 if dep == 8 else 32; nt = n // ts; tiles = rom.raw(t, n)
        vpal = [rom.u16(p + 2 * j) for j in range(min(256, pn // 2))] + [None] * (256 - min(256, pn // 2)); arr, ok = palarr(vpal)
        what = 'code-loaded tiles %08x (%s)' % (t, ev)
        if ':' in m:   # map with a proven size: draw the screen
            ma, wh = m.split(':'); mw, mh = (int(v) for v in wh.split('x')); ma = int(ma, 16); pend = set()
            ents = struct.unpack_from('<%dH' % (mw * mh), rom.b, ma - rom.base)
            ci = np.zeros((mh * 8, mw * 8), np.int16); cells = []; bad = 0
            for k, e in enumerate(ents):
                ti = e & 0x3ff
                if ti >= nt:
                    bad += 1; continue
                px = tile8(tiles[ti * 64:ti * 64 + 64]) if dep == 8 else tile4(tiles[ti * 32:ti * 32 + 32])
                if e & 0x400: px = px[:, ::-1]
                if e & 0x800: px = px[::-1, :]
                X, Y = (k % mw) * 8, (k // mw) * 8
                ci[Y:Y + 8, X:X + 8] = np.where(px > 0, px.astype(np.int16) + (0 if dep == 8 else (e >> 12) * 16), 0); cells.append((X, Y)); pend.add((dep, bytes(tiles[ti * ts:ti * ts + ts])))
            valid = ci > 0
            if bad or not ok[ci[valid]].all():
                out.skipped.append((what, 'screen: %d tiles outside the set or colours outside the palette: drawn as a sheet instead' % bad))
                what += ' (screen did not compose: sheet)'
            else:
                img = np.zeros((mh * 8, mw * 8, 4), np.uint8); img[valid] = arr[ci[valid]]
                out.drawn |= pend
                out.save('code-loaded-screens', img, cells, what); continue
        # no map, or a map whose size is not proven: a sheet of the tiles
        w = 16; h = (nt + w - 1) // w
        ci = np.zeros((h * 8, w * 8), np.int16); cells = []; pend = set()
        for k in range(nt):
            px = tile8(tiles[k * 64:k * 64 + 64]) if dep == 8 else tile4(tiles[k * 32:k * 32 + 32])
            X, Y = (k % w) * 8, (k // w) * 8; ci[Y:Y + 8, X:X + 8] = px; cells.append((X, Y)); pend.add((dep, bytes(tiles[k * ts:k * ts + ts])))
        valid = ci > 0
        if not ok[ci[valid]].all():
            out.skipped.append((what, '%d pixels use colours beyond the bound palette (%d B)' % (int((~ok[ci[valid]]).sum()), pn))); continue
        img = np.zeros((h * 8, w * 8, 4), np.uint8); img[valid] = arr[ci[valid]]
        out.drawn |= pend
        out.save('code-loaded-sheets', img, cells, what)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('rom'); ap.add_argument('walk'); ap.add_argument('depth8'); ap.add_argument('outdir')
    ap.add_argument('--engine', type=int, choices=(1, 2, 3), required=True)
    ap.add_argument('--base', type=lambda v: int(v, 16), default=B, help='load address of the image (a payload or program decoded from the cart)')
    ap.add_argument('--litbind', help='litbind.py TSV: also draw those code-loaded tiles')
    ap.add_argument('--prefix', default='', help='label prefix for index rows (which image)')
    a = ap.parse_args()
    rom = Rom(a.rom, a.base); out = Out(a.outdir)
    d8 = set(int(l.split('\t')[0], 16) for l in open(a.depth8) if l.strip())
    if os.path.exists(os.path.join(a.walk, 'frames.tsv')):
        sprites(rom, a.walk, a.engine, out)
    if os.path.exists(os.path.join(a.walk, 'tilemaps.tsv')):
        bgs(rom, a.walk, d8, a.engine, out)
    if a.litbind:
        litbind(rom, a.litbind, d8, out)
    if a.prefix:
        out.index = [(a.prefix + ' ' + w, f) for w, f in out.index]; out.skipped = [(a.prefix + ' ' + w, y) for w, y in out.skipped]
    out.close()
    print(json.dumps({'written': dict(out.written), 'index_rows': len(out.index), 'skipped': len(out.skipped),
                      'skipped_why': dict(collections.Counter(w.split(' ')[0] if w[0].isdigit() else w.split(':')[0][:40] for _, w in out.skipped)),
                      'layout_rows': {k: len(v) for k, v in out.layout.items()}}, indent=1))


if __name__ == '__main__':
    main()
