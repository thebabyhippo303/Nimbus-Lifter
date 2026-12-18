#!/usr/bin/env python3
"""tcg_screens.py TCG_IMAGE GRAPHICS_TSV OUTDIR

Tiny Chao Garden background screens assembled statically from the program's own loads, as listed with code evidence in the
helper's <game>_graphics.tsv (mini ~/gba-sweep/inventory/tcg/): every load of one screen function (the evidence names it: sub_XXXXXXXX,
'garden'/InitGarden) goes to a virtual VRAM (BG/OBJ chars at the destination the loader names) and palette RAM; every tilemap of that
function is then drawn from char base 0 with the entry offset its loader adds ('(+0xNNN)'), 8bpp where the evidence says so
(BG3 8bpp / BGCNT bit 7). A map whose tiles or colours the function did not load is skipped and listed. Outputs as render_bound.py
(PNGs, index.tsv, LAYOUT.tsv, drawn_tiles.txt, skipped.tsv). Taught by SABA (Quill/OPUSC, GBA sweep 2026-12-01).
"""
import os, re, struct, sys, collections
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import render_bound as rb

BASE = 0x02000000


def lz(b, at):
    n = b[at + 1] | b[at + 2] << 8 | b[at + 3] << 16; out = bytearray(); ip = at + 4
    while len(out) < n:
        fl = b[ip]; ip += 1
        for k in range(8):
            if len(out) >= n:
                break
            if fl & (0x80 >> k):
                b0, b1 = b[ip], b[ip + 1]; ip += 2; ln = (b0 >> 4) + 3; d = (((b0 & 15) << 8) | b1) + 1
                for _ in range(ln):
                    out.append(out[-d])
            else:
                out.append(b[ip]); ip += 1
    return bytes(out[:n])


def tokens(ev):
    t = set(re.findall(r'sub_[0-9a-fA-F]{8}', ev))
    if re.search(r'\bgarden\b|InitGarden', ev):
        t.add('garden')
    return t


def main():
    img_p, tsv, out_d = sys.argv[1:4]
    img = open(img_p, 'rb').read(); out = rb.Out(out_d)
    rows = []
    for l in open(tsv):
        if l.startswith('program_addr'):
            continue
        f = l.rstrip('\n').split('\t')
        a, n, comp, dsz, cls, ev, lab = int(f[0], 16), int(f[1]), f[2] == 'yes', int(f[3]), f[4], f[7], f[8]
        if cls not in ('tiles4', 'tiles8', 'palette', 'tilemap'):
            continue
        data = lz(img, a - BASE) if comp else img[a - BASE:a - BASE + n]
        head = ev.split(' | ')[0]
        rows.append({'a': a, 'cls': cls, 'data': data, 'ev': ev, 'head': head, 'tok': tokens(head), 'lab': lab})
    groups = collections.defaultdict(list)
    for r in rows:
        for t in r['tok']:
            groups[t].append(r)
    def load(toks, own=()):
        vram = bytearray(0x18000); vok = bytearray(0x18000); pal = [None] * 512
        for t in toks:
            for q in groups[t]:
                if q['cls'].startswith('tiles'):
                    m = re.search(r'(?:BG|OBJ) chars -> 0x([0-9A-Fa-f]{8})', q['head'])
                    if m:
                        d = int(m.group(1), 16) - 0x06000000; vram[d:d + len(q['data'])] = q['data']
                        vok[d:d + len(q['data'])] = (b'\2' if t in own else b'\1') * len(q['data'])
                elif q['cls'] == 'palette':
                    m = re.search(r'-> 0x(050[0-9A-Fa-f]{5})', q['head'])
                    if m:
                        d = (int(m.group(1), 16) - 0x05000000) // 2
                        for j in range(len(q['data']) // 2):
                            if d + j < 512:
                                pal[d + j] = struct.unpack_from('<H', q['data'], 2 * j)[0]
        return vram, vok, pal
    # a screen is drawn over what VRAM already holds: try the map's own function, then the same over the garden's loads
    bases = [[], ['garden']]   # another screen's VRAM is never borrowed: it can hold other art in the same slots (seen: garbled renders)
    for r in [x for x in rows if x['cls'] == 'tilemap']:
        tried = []
        for extra in bases:
            toks = list(r['tok']) + [t for t in extra if t not in r['tok']]
            vram, vok, pal = load(extra + [t for t in r['tok'] if t not in extra], own=r['tok'])   # the map's own loads land last
            tried.append((toks, vram, vok, pal))
        r['tries'] = tried
    for r in [x for x in rows if x['cls'] == 'tilemap']:
        best = None
        h = r['head']; what = 'tcg map %08x %s' % (r['a'], r['lab'])
        dims = re.findall(r'(\d+)x(\d+) entries', h) or re.findall(r'(\d+)x(\d+) maps', h)
        if not dims:
            m2 = re.search(r'\[(\d+)\]\[(\d+)x(\d+)\]', h) or re.search(r'(\d+) pieces of (\d+)x(\d+)', h) or re.search(r'(\d+) x (\d+)x(\d+)', h)
            if m2:
                dims = [(m2.group(2), m2.group(3))]
        if not dims:
            m3 = re.search(r'(\d+) rows x (\d+) entries', h)
            if m3:
                dims = [(m3.group(2), m3.group(1))]
        if not dims:
            m4 = re.search(r'BG\dCNT 0x([0-9A-Fa-f]+)', h)
            if m4 and ('map' in h):
                sz = (int(m4.group(1), 16) >> 14) & 3; dims = [((32, 64, 32, 64)[sz], (32, 32, 64, 64)[sz])]
        if not dims:
            out.skipped.append((what, 'map shape not parsed from the evidence: ' + h[:80])); continue
        w, hh = (int(v) for v in dims[0])
        off = int(re.search(r'\(\+0x([0-9A-Fa-f]+)\)', h).group(1), 16) if re.search(r'\(\+0x([0-9A-Fa-f]+)\)', h) else 0
        e8 = bool(re.search(r'8bpp', h)) or any(int(v, 16) & 0x80 for v in re.findall(r'BG\dCNT 0x([0-9A-Fa-f]+)', h))
        mbg = re.search(r'\(BG(\d) map', h)
        if mbg and not e8:   # the BG's depth is stated on the tile load of the same function ('BG3 8bpp, BG3CNT 0x1F83')
            for t in r['tok']:
                for q in groups[t]:
                    if q['cls'].startswith('tiles') and re.search(r'BG%s 8bpp' % mbg.group(1), q['head']):
                        e8 = True
        ents_all = struct.unpack_from('<%dH' % (len(r['data']) // 2), r['data'])
        per = w * hh; nmap = len(ents_all) // per if per else 0
        for toks, vram, vok, pal in r['tries']:
          arr = np.zeros((512, 4), np.uint8); ok = np.zeros(512, bool)
          for i, c in enumerate(pal[:256]):
              if c is not None:
                  arr[i] = rb.rgba(c, False); ok[i] = True
          results = []; fail = None
          for k in range(max(1, nmap)):
            ents = ents_all[k * per:(k + 1) * per]
            ci = np.zeros((hh * 8, w * 8), np.int16); cells = []; bad = 0; pend = set(); ownhits = 0
            for j, e in enumerate(ents):
                e = (e + off) & 0xffff; ti = e & 0x3ff; sz = 64 if e8 else 32; o = ti * sz
                if not all(vok[o:o + sz]) or o + sz > len(vram):
                    bad += 1; continue
                raw = bytes(vram[o:o + sz]); px = rb.tile8(raw) if e8 else rb.tile4(raw); ownhits += vok[o] == 2
                if e & 0x400: px = px[:, ::-1]
                if e & 0x800: px = px[::-1, :]
                X, Y = (j % w) * 8, (j // w) * 8
                ci[Y:Y + 8, X:X + 8] = np.where(px > 0, px.astype(np.int16) + (0 if e8 else (e >> 12) * 16), 0); cells.append((X, Y)); pend.add((8 if e8 else 4, raw))
            valid = ci > 0
            if 'garden' not in r['tok'] and ownhits * 2 < len(ents):
                fail = 'char base not proven: only %d of %d entries use tiles its own function loads' % (ownhits, len(ents)); break
            if bad or not ok[ci[valid]].all():
                fail = '%d entries reach tiles not loaded; %d pixels use colours not loaded' % (bad, int((~ok[ci[valid]]).sum()) if valid.any() else 0); break
            im = np.zeros((hh * 8, w * 8, 4), np.uint8); im[valid] = arr[ci[valid]]
            results.append((k, im, cells, pend))
          if fail is None:
            for k, im, cells, pend in results:
                out.drawn |= pend
                out.save('tcg-screens', im, cells, '%s part %d (VRAM from %s)' % (what, k, ', '.join(toks)))
            break
        else:
            out.skipped.append((what, 'no screen function covers it: ' + fail))
    out.close()
    print('written', dict(out.written), 'skipped', len(out.skipped), 'drawn tiles', len(out.drawn))


if __name__ == '__main__':
    main()
