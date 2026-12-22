#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""dgx_game.py --dol MAIN.dol --symbols SYMBOLS.txt [--out dgx.json] [--ref-dol SAGAS.dol --ref-symbols SAGAS.txt]
              [--ref-dol REF.dol|REF.iso --ref-gxbegin ADDR]:
the per-game values kit/chain/dgx/mk_c18d.py needs,
found by name in the game's symbol map (kit/bin/sig_name.py names the SDK by signature) and checked against Sagas's
code, so every Sagas assumption the Direct GX hooks make is proven for the game or the tool stops:

  GXLoadPosMtxImm / GXLoadTexMtxImm / GXLoadNrmMtxImm  the natives' functions: the same words as Sagas's (the natives
                                                       replay those exact instructions: registers, cycle charge)
  GXBegin, GXBegin_sth                                 GXBegin and its header's `sth r30, -32768(r3)` (Sagas +0xAC):
                                                       the same words as Sagas's except call targets and the __GXData load
  gxdata                                               (base register, offset) of GXBegin's `lwz r6, d(rA)` of __GXData
                                                       (Sagas: r13 - 23240; the C6 lift reads VCD / VAT through it)
  __GXSetVCD / __GXSetVAT / __GXXfVtxSpecs             checked when named: the same code, so __GXData's VCD / VAT
                                                       layout (offsets 20 / 24 / 28 / 60 / 92) is Sagas's
  gx_lib                                               kind-1 scope range: the GX library's first function .. the end of
                                                       GXSetGPMetric (Sagas's range runs from below GXInit to just past
                                                       GXSetGPMetric: 802DF000 .. 802E6200)
  symbols                                              the map, for the scope names in DGX_SITES.tsv

A game on an older SDK build than Sagas's (2002: Beyblade VForce, Super Mario Sunshine) has a different GXBegin
(the vertex count in r31, its header's sth at +0xD0) and matrix loads. Check it against a proven game of that build
instead: --ref-dol (a DOL, or a disc image: its main.dol is used) and --ref-gxbegin (that game's GXBegin address,
when the reference has no symbol map). The sth and the __GXData slot are then found by their instruction pattern,
GXBegin_count_reg is recorded, and the matrix-load natives (Sagas-only, unused by the Nimbus Lifter) are skipped.

dgx_game.py --dol MAIN.dol|DISC.iso --no-reference [--symbols SYMBOLS.txt] [--out dgx.json]:
for a player with one disc and no proven reference (no symbol map, no reference DOL). Opt-in; without it the tool
behaves exactly as before. Every field is proved from the game's own code or the tool stops and writes nothing:
  GXBegin, GXBegin_sth, GXBegin_count_reg, gxdata   the one discovered function (recomp discover) that loads
                                                    0xCC010000 into r3, stores the opcode byte and then exactly one
                                                    `sth rN, -32768(r3)` header count, and reads one small-data slot
                                                    (r2 / r13): __GXData. More than one such function: refused.
                                                    None: the game writes the headers of its draws itself (Ultimate
                                                    Spider-Man). GXBegin_external and own_draws are set, and the core
                                                    finds the draws in the stream (nimbus_hand_gx.h, ngx__own_draw).
  layout_checked                                    __GXData's VCD / VAT layout read from the game's own CP writes:
                                                    CP 0x50 <- +20, 0x60 <- +24, 0x70+i <- +28, 0x80+i <- +60,
                                                    0x90+i <- +92 (the offsets mk_c18d.py's C6 lift reads). Any missing:
                                                    refused.
  gx_lib                                            the run of __GXData-reading functions around GXBegin (gaps of at
                                                    most 40 functions); with --symbols naming GXSetGPMetric, the named
                                                    rule above instead
  gx_scope_skip                                     GX library functions called after `bl GXBegin` by another GX library
                                                    function and storing to the FIFO (GXDrawCube -> GXDrawCubeFace), and
                                                    GX library vertex loops that call GXBegin and store to the FIFO only
                                                    after it (GXDrawSphere): such a loop can yield inside its draw, and a
                                                    scope's entry on the resume would close the draw
Taught by Godzilla: Destroy All Monsters Melee (GZDE70), the first disc RECOMPULATOR lifted with no reference: its
first core had no Direct GX at all and Kami-No-Shinden refused it. Checked against the proven descriptors of Beyblade
VForce, Harvest Moon: A Wonderful Life and Super Mario Sunshine (same GXBegin, header store, count register and
__GXData slot on all three).
"""
import argparse, json, os, re, struct, sys

SAGAS_DOL = os.path.expanduser('~/agentlab/luna-01-disk/workspace/dbzsagas/private/orig/GZEE70/sys/main.dol')
SAGAS_SYMS = os.path.expanduser('~/agentlab/luna-01-disk/workspace/dbzsagas/repo/config/GZEE70/symbols.txt')
ap = argparse.ArgumentParser()
ap.add_argument('--dol', required=True); ap.add_argument('--symbols', required='--no-reference' not in sys.argv[1:]); ap.add_argument('--out')
ap.add_argument('--no-reference', action='store_true', help='prove every field from the game\'s own code, with no reference DOL or map (see above)')
# the reference: Sagas (GZEE70) main.dol and its symbol map, wherever this machine keeps them
ap.add_argument('--ref-dol', default=SAGAS_DOL); ap.add_argument('--ref-symbols', default=SAGAS_SYMS)
ap.add_argument('--ref-gxbegin', help='GXBegin address in --ref-dol when the reference has no symbol map (hex)')
# Opt-in, for a game whose SDK build is not the reference's (Darkened Skye: Dolphin OS revision 49, Dec 17 2001). Without these
# two options the tool behaves exactly as before.
ap.add_argument('--ref-drop', action='append', default=[], metavar='OFF:W,W,..',
                help='with --ref-gxbegin: the reference GXBegin has these words at byte offset OFF (hex, relative to the reference\'s\n'
                     'GXBegin) that the game\'s lacks, and nothing else differs. Each word is checked against the reference (small-data\n'
                     'offsets and call targets masked), the words are removed from the reference, its intra-function conditional\n'
                     'branches are re-based over the gap, and the rest must equal the game\'s GXBegin (same masks). Repeatable.')
ap.add_argument('--layout-check', action='append', default=[], metavar='NAME[=ADDR][:WORDS]',
                help='with --ref-gxbegin and --ref-symbols: prove a function of __GXData\'s layout against the reference function NAME:\n'
                     'the game\'s function is NAME in its map, or the one at ADDR; WORDS compares only that many leading words (else\n'
                     'the sizes must be equal). Calls (bl) must go to the game function of the same name as the reference\'s callee\n'
                     'when both have it. Recorded in layout_checked. Repeatable.')
ap.add_argument('--layout-read', action='append', default=[], metavar='NAME=ADDR:REG=OFF[,REG=OFF..]',
                help='with --ref-gxbegin: prove from the game\'s own code that command-processor register REG (hex) is written from\n'
                     '__GXData+OFF (decimal): in the straight-line code at ADDR (up to its first branch) a byte REG is stored to the\n'
                     'FIFO (stb rX,-32768(rF)), then `lwz rD,OFF(rB)` with rB loaded from the descriptor\'s __GXData slot, then\n'
                     '`stw rD,-32768(rF)`. For a setter whose code differs from the reference\'s. Recorded in layout_checked.')
a = ap.parse_args()

def load(p):
    d = open(p, 'rb').read()
    if len(d) >= 0x440 and d[0x1C:0x20] == b'\xc2\x33\x9f\x3d':   # a GameCube disc image: its main.dol
        dol = struct.unpack('>I', d[0x420:0x424])[0]
        d = d[dol:]
    offs = struct.unpack('>18I', d[0:72]); addrs = struct.unpack('>18I', d[72:144]); sizes = struct.unpack('>18I', d[144:216])
    secs = [(addrs[i], sizes[i], offs[i]) for i in range(18) if sizes[i]]
    def words(at, n):
        for sa, sz, so in secs:
            if sa <= at and at + n <= sa + sz:
                return list(struct.unpack('>%dI' % (n // 4), d[so + at - sa:so + at - sa + n]))
        sys.exit(f'{p}: {at:08X}+{n:X} not in the DOL')
    return words
def syms(p):
    return {m.group(1): (int(m.group(2), 16), int(m.group(3), 16)) for m in re.finditer(
        r'^(\S+) = \.(?:init|text):0x([0-9A-Fa-f]+); // type:function size:0x([0-9A-Fa-f]+)', open(p).read(), re.M)}
def no_reference():
    """--no-reference: every field from the game's own code (docstring); prints the descriptor or exits non-zero."""
    if a.ref_gxbegin or a.ref_drop or a.layout_check or a.layout_read:
        sys.exit('--no-reference takes no --ref-gxbegin, --ref-drop, --layout-check or --layout-read')
    sx16 = lambda v: v - 0x10000 if v & 0x8000 else v
    sx26 = lambda v: v - 0x4000000 if v & 0x2000000 else v
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))   # tools/nimbus-lifter-gc: recomp
    from recomp.frontend import discover as rdiscover, dol as rdol
    d = open(a.dol, 'rb').read()
    if len(d) >= 0x440 and d[0x1C:0x20] == b'\xc2\x33\x9f\x3d':   # a GameCube disc image: its main.dol
        d = d[struct.unpack('>I', d[0x420:0x424])[0]:]
    img = rdol.load(d)
    funcs = sorted(rdiscover.discover(img).ranges, key=lambda r: r.start)
    if not funcs:
        sys.exit('discovery found no functions in the DOL')
    def fw(f):
        b = img.read(f.start, f.end - f.start)
        return struct.unpack('>%dI' % (len(b) // 4), b)
    # GXBegin: lis r3,0xCC01; stb rX,-32768(r3) within six words before the one sth rN,-32768(r3); one __GXData slot
    cands = []
    for f in funcs:
        w = fw(f)
        st = [i for i, x in enumerate(w) if x & 0xFC1FFFFF == 0xB0038000]
        if len(st) != 1:
            continue
        si = st[0]
        if not any(w[j] & 0xFC1FFFFF == 0x98038000 for j in range(max(0, si - 6), si)) or 0x3C60CC01 not in w[:si]:
            continue
        slots = {((x >> 16) & 31, sx16(x & 0xFFFF)) for x in w if x >> 26 == 32 and ((x >> 16) & 31) in (2, 13)}
        if len(slots) == 1:
            cands.append((f, si, (w[si] >> 21) & 31, next(iter(slots))))
    if len(cands) > 1:
        sys.exit('GXBegin: %s functions with the GXBegin shape (%s); give a proven dgx.json instead' % (
            len(cands), ', '.join('%08X' % c[0].start for c in cands[:6])))
    need = ((0x50, 20), (0x60, 24), (0x70, 28), (0x80, 60), (0x90, 92))
    def layout(gd):
        """__GXData's VCD / VAT layout from the CP writes of every function that reads __GXData: (what is proved, the readers)"""
        seen = {}; gdi = []
        for k, f in enumerate(funcs):
            w = fw(f)
            if not any(x >> 26 == 32 and ((x >> 16) & 31, sx16(x & 0xFFFF)) == gd for x in w):
                continue
            gdi.append(k)
            R = {}; pv = pa = None; cp = False   # register -> ('c', imm) | ('gd',) | ('cp', reg) | ('off', d) | ('w', off)
            for x in w:
                op, rd, ra, rb, im = x >> 26, (x >> 21) & 31, (x >> 16) & 31, (x >> 11) & 31, x & 0xFFFF
                s = sx16(im)
                if (op == 18 and x & 1) or x == 0x4E800020:   # a call or a return: nothing survives
                    R.clear(); pv = pa = None; cp = False; continue
                if op in (16, 18):   # a branch inside the function: only the __GXData pointer survives (__GXSetVAT's loop)
                    R = {r: v for r, v in R.items() if v[0] == 'gd'}; pv = pa = None; cp = False; continue
                if op == 14:   # addi / li
                    R[rd] = ('c', s) if ra == 0 else ('off', s) if s in (28, 60, 92) else ('cp', s) if s in (0x70, 0x80, 0x90) else None
                    if R[rd] is None: del R[rd]
                elif op == 24:   # ori rA,rS,UIMM
                    if im in (0x70, 0x80, 0x90): R[ra] = ('cp', im)
                    elif not (rd == ra and im == 0): R.pop(ra, None)
                elif op == 32:   # lwz
                    if (ra, s) == gd: R[rd] = ('gd',)
                    elif R.get(ra) == ('gd',): R[rd] = ('w', s)
                    else: R.pop(rd, None)
                elif op == 31 and (x >> 1) & 0x3FF == 23:   # lwzx: __GXData + an indexed table base
                    va, vb = R.get(ra), R.get(rb)
                    o = vb[1] if va == ('gd',) and vb and vb[0] == 'off' else va[1] if vb == ('gd',) and va and va[0] == 'off' else None
                    if o is None: R.pop(rd, None)
                    else: R[rd] = ('w', o)
                elif op == 38 and s == -32768:   # stb: a byte to the FIFO
                    v = R.get(rd)
                    if v == ('c', 0x08): cp = True   # the CP command byte
                    elif v and v[0] == 'c' and v[1] in (0x50, 0x60): pv, pa, cp = v[1], None, False
                    elif v and v[0] == 'cp': pa, pv, cp = v[1], None, False
                    else:
                        if not cp: pv = pa = None
                        cp = False
                elif op == 36 and s == -32768:   # stw: a word to the FIFO
                    v = R.get(rd)
                    if pv is not None and v and v[0] == 'w' and (pv, v[1]) in ((0x50, 20), (0x60, 24)):
                        seen.setdefault((pv, v[1]), f.start)
                    elif pa is not None and v and v[0] == 'w' and (pa, v[1]) in ((0x70, 28), (0x80, 60), (0x90, 92)):
                        seen.setdefault((pa, v[1]), f.start)
                    pv = pa = None
                elif op in (15, 21, 25, 28, 34, 40, 42):
                    R.pop(ra if op in (21, 25, 28) else rd, None)
                elif op == 31:
                    xo = (x >> 1) & 0x3FF
                    if xo == 444 and rd == rb:   # mr rA,rS
                        if rd in R: R[ra] = R[rd]
                        else: R.pop(ra, None)
                    elif xo in (444, 28, 316, 24, 536, 792, 60, 124, 412, 476, 922, 954): R.pop(ra, None)
                    else: R.pop(rd, None)
        return seen, gdi
    if cands:
        gb, si, cnt, gd = cands[0]
        seen, gdi = layout(gd)
    else:   # the game opens its draws itself: the core finds them in the stream. __GXData is the one slot with the whole layout
        gb = None
        slots = {}
        for f in funcs:
            w = fw(f)
            if any(x >> 26 in (36, 38) and sx16(x & 0xFFFF) == -32768 for x in w):
                for s in {((x >> 16) & 31, sx16(x & 0xFFFF)) for x in w if x >> 26 == 32 and ((x >> 16) & 31) in (2, 13)}:
                    slots[s] = slots.get(s, 0) + 1
        proved = [(s, *r) for s in slots if slots[s] >= 5 for r in (layout(s),) if all(n in r[0] for n in need)]
        if len(proved) != 1:
            sys.exit('GXBegin: 0 functions with the GXBegin shape, and %d small-data slots with the layout of __GXData; give a proven dgx.json instead' % len(proved))
        gd, seen, gdi = proved[0]
    miss = ['CP %#x <- __GXData+%d' % n for n in need if n not in seen]
    if miss:
        sys.exit('__GXData layout: no proof in the game\'s code for ' + ', '.join(miss) + '; give a proven dgx.json instead')
    out = {'symbols': os.path.basename(a.symbols)} if a.symbols else {}
    if gb:
        out['GXBegin'] = '%08X' % gb.start
        out['GXBegin_sth'] = '%08X' % (gb.start + 4 * si)
        out['GXBegin_count_reg'] = cnt
    out['gxdata'] = [gd[0], gd[1]]
    out['natives'] = 'skipped (no reference; not used by the Nimbus Lifter)'
    out['layout_checked'] = ['VCD@%08X: CP 0x50 <- __GXData+20, CP 0x60 <- __GXData+24' % seen[(0x50, 20)],
                             'VAT@%08X: CP 0x70+i <- __GXData+28+4i, CP 0x80+i <- __GXData+60+4i, CP 0x90+i <- __GXData+92+4i' % seen[(0x70, 28)]]
    GS = syms(a.symbols) if a.symbols else {}
    core = gb.start if gb else seen[(0x50, 20)]
    k0 = [k for k, f in enumerate(funcs) if f.start == core][0]
    run = []
    for k in gdi:   # the run of __GXData readers that holds GXBegin (without one: the function that sends the vertex format)
        if not run or k - run[-1][-1] > 40: run.append([k])
        else: run[-1].append(k)
    run = next((r for r in run if r[0] <= k0 <= r[-1]), None)
    if 'GXSetGPMetric' in GS:
        gx = sorted(v[0] for n, v in GS.items() if re.match(r'^_*GX', n))
        lo, hi = gx[0], GS['GXSetGPMetric'][0] + GS['GXSetGPMetric'][1]
    elif run:
        lo, hi = funcs[run[0]].start, funcs[run[-1]].end
    else:
        sys.exit('gx_lib: %08X is not inside a run of __GXData-reading functions' % core)
    if not gb:
        out.update(GXBegin='%08X' % lo, GXBegin_sth='%08X' % (lo + 4), GXBegin_external=True, own_draws=True)   # nothing to hook
    elif not lo <= gb.start < gb.start + 4 * si < hi:
        sys.exit('gx_lib %08X..%08X does not hold GXBegin and its header store' % (lo, hi))
    out['gx_lib'] = ['%08X' % lo, '%08X' % hi]
    starts = {f.start: f for f in funcs}
    fifo = lambda y: sx16(y & 0xFFFF) == -32768 and y >> 26 in (36, 38, 44, 52)   # stw / stb / sth / stfs to the FIFO
    skip = set()
    for f in funcs:
        if not lo <= f.start < hi:
            continue
        w = fw(f); opened = False; before = after = 0
        for i, x in enumerate(w):
            if x >> 26 == 18 and x & 3 == 1:   # bl
                t = (f.start + 4 * i + sx26(x & 0x3FFFFFC)) & 0xFFFFFFFF
                if gb and t == gb.start: opened = True
                elif opened and lo <= t < hi and t in starts and any(fifo(y) for y in fw(starts[t])):
                    skip.add(t)   # called inside an open draw to write its vertices (GXDrawCube -> GXDrawCubeFace)
            if fifo(x):
                if opened: after += 1
                else: before += 1
        # a vertex loop: calls GXBegin and stores to the FIFO only after it (GXDrawSphere, GXDrawTorus). Its loop can
        # yield on the cycle budget inside the draw; a scope's entry on the resume would close the open draw (Godzilla
        # GZDE70: GXDrawSphere 801A4D9C, "incomplete Direct GX draw at a command boundary")
        if opened and not before and after:
            skip.add(f.start)
    if skip:
        out['gx_scope_skip'] = ['%08X' % t for t in sorted(skip)]
    js = json.dumps(out, indent=1) + '\n'
    if a.out:
        open(a.out, 'w').write(js)
    print(js, end='')
    sys.exit(0)
if a.no_reference:
    no_reference()
GW, SW = load(a.dol), load(a.ref_dol)
GS = syms(a.symbols)
SS = {} if (a.ref_gxbegin and not a.layout_check) else syms(a.ref_symbols)
if (a.ref_drop or a.layout_check or a.layout_read) and not a.ref_gxbegin:
    sys.exit('--ref-drop, --layout-check and --layout-read need --ref-gxbegin')
SDA_LS = {32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 48, 49, 50, 51, 52, 53, 54, 55}
def sx16(v):
    return v - 0x10000 if v & 0x8000 else v
def sx26(v):
    return v - 0x4000000 if v & 0x2000000 else v
def mask(w, sda):
    op = w >> 26
    if op == 18:
        return w & 0xFC000003                       # b / bl: target
    if sda and op in SDA_LS | {14} and ((w >> 16) & 31) in (2, 13):
        return w & 0xFC000000                       # small-data access: register, base and offset are the game's
    return w
def same(name, sda=False):
    if name not in GS or name not in SS:
        sys.exit(f'{name}: not named in {"the game" if name not in GS else "Sagas"}: name it first (sig_name.py)')
    (ga, gs), (sa, ss) = GS[name], SS[name]
    if gs != ss:
        sys.exit(f'{name}: size {gs:#x}, Sagas {ss:#x}')
    g, s = GW(ga, gs), SW(sa, ss)
    bad = [i * 4 for i, (x, y) in enumerate(zip(g, s)) if mask(x, sda) != mask(y, sda)]
    if bad:
        sys.exit(f'{name}: differs from Sagas at +{", +".join("%X" % o for o in bad[:8])}')
    return ga, g

out = {'symbols': os.path.basename(a.symbols)}   # the file name only: dgx.json is committed to public port repos
if a.ref_gxbegin:   # an older SDK build: GXBegin against a proven game of that build, found by pattern
    if 'GXBegin' not in GS:
        sys.exit('GXBegin: not named in the game: name it first (sig_name.py)')
    ga, gs = GS['GXBegin']
    drops = []   # (reference byte offset, expected reference words)
    for spec in a.ref_drop:
        try:
            o, ws = spec.split(':'); drops.append((int(o, 16), [int(x, 16) for x in ws.split(',')]))
        except ValueError:
            sys.exit(f'--ref-drop {spec!r}: expected OFF:W,W,.. in hex')
    drops.sort()
    dropped = sum(4 * len(ws) for _, ws in drops)
    g, s = GW(ga, gs), SW(int(a.ref_gxbegin, 16), gs + dropped)
    if drops:
        gone = set()   # reference word indexes removed
        for o, ws in drops:
            for k, w in enumerate(ws):
                i = o // 4 + k
                if o % 4 or i >= len(s) or i in gone:
                    sys.exit(f'--ref-drop {o:X}: not a free word of the reference GXBegin')
                if mask(s[i], True) != mask(w, True):
                    sys.exit(f'--ref-drop: the reference has {s[i]:08X} at +{i * 4:X}, expected {w:08X} (masked)')
                gone.add(i)
        newpos = {}   # reference word index -> index once the dropped words are gone
        n = 0
        for i in range(len(s)):
            if i not in gone:
                newpos[i] = n; n += 1
        for i in sorted(gone):   # a branch to the first dropped word of a gap lands, in the game, on the word after the gap
            if i - 1 not in gone:
                j = i
                while j in gone: j += 1
                if j in newpos: newpos[i] = newpos[j]
        out_s = []
        for i, x in enumerate(s):
            if i in gone:
                continue
            if x >> 26 == 16 and not x & 3:   # conditional branch inside the function: re-base its displacement over the gap
                t = i + sx16(x & 0xFFFC) // 4
                if t not in newpos or (t in gone and t - 1 in gone):
                    sys.exit(f'reference GXBegin +{i * 4:X}: a branch into the middle of the dropped words or out of the function')
                x = (x & 0xFFFF0003) | (((newpos[t] - newpos[i]) * 4) & 0xFFFC)
            out_s.append(x)
        s = out_s
    bad = [i * 4 for i, (x, y) in enumerate(zip(g, s)) if mask(x, True) != mask(y, True)]
    if bad:
        sys.exit(f'GXBegin: differs from the reference at +{", +".join("%X" % o for o in bad[:8])}')
    if drops:
        out['gxbegin_ref_delta'] = [{'reference_offset': '%X' % o, 'reference_words': ['%08X' % w for w in ws]} for o, ws in drops]
    out['GXBegin'] = '%08X' % ga
    sth = [i * 4 for i, x in enumerate(g) if x & 0xFC1FFFFF == 0xB0038000]   # sth rN, -32768(r3): the FIFO header
    if len(sth) != 1:
        sys.exit(f'GXBegin: {len(sth)} stores "sth rN, -32768(r3)" (one expected)')
    out['GXBegin_sth'] = '%08X' % (ga + sth[0])
    out['GXBegin_count_reg'] = (g[sth[0] // 4] >> 21) & 31
    lw = [x for x in g if x >> 26 == 32 and ((x >> 16) & 31) in (2, 13)]   # lwz rD, d(r2 / r13)
    if not lw or (lw[0] >> 21) & 31 != 6:
        sys.exit('GXBegin: its first small-data load is not lwz r6, d(r2 / r13) (__GXData)')
    w = lw[0]
    if any((v & 0x001FFFFF) != (w & 0x001FFFFF) for v in lw):
        sys.exit('GXBegin: loads from more than one small-data slot (__GXData expected only)')
    d = w & 0xFFFF
    out['gxdata'] = [(w >> 16) & 31, d - 0x10000 if d & 0x8000 else d]
    out['natives'] = 'skipped (the Sagas matrix-load natives; not used by the Nimbus Lifter)'
else:
    for n in ('GXLoadPosMtxImm', 'GXLoadTexMtxImm', 'GXLoadNrmMtxImm'):
        ga, _ = same(n)
        out[n] = '%08X' % ga
    ga, g = same('GXBegin', sda=True)
    out['GXBegin'] = '%08X' % ga
    if g[0xAC // 4] != 0xB3C38000:
        sys.exit('GXBegin+0xAC is not sth r30, -32768(r3)')
    out['GXBegin_sth'] = '%08X' % (ga + 0xAC)
    w = g[0x28 // 4]
    if w >> 26 != 32 or (w >> 21) & 31 != 6 or ((w >> 16) & 31) not in (2, 13):
        sys.exit('GXBegin+0x28 is not lwz r6, d(r2 / r13)')
    d = w & 0xFFFF
    out['gxdata'] = [(w >> 16) & 31, d - 0x10000 if d & 0x8000 else d]
    for chk in (0x80, 0x8C):   # Sagas's two later loads of __GXData (lwz r3) use the same slot
        v = g[chk // 4]
        if (v & 0x001FFFFF) != (w & 0x001FFFFF):
            sys.exit(f'GXBegin+{chk:X}: another __GXData slot than +28')
checked = []
RS = {}   # reference address -> name, for the --layout-check call targets
for k, v in SS.items():
    RS[v[0]] = k
def layout_check(spec):
    head, _, w = spec.partition(':')
    nm, _, ad = head.partition('=')
    addr = int(ad, 16) if ad else None
    words = int(w) if w else None
    if nm not in SS:
        sys.exit(f'--layout-check {nm}: not named in the reference map')
    sa, ss = SS[nm]
    if addr is None:
        if nm not in GS:
            sys.exit(f'--layout-check {nm}: not named in the game: name it, or give NAME=ADDR')
        addr, gsz = GS[nm]
        if words is None and gsz != ss:
            sys.exit(f'--layout-check {nm}: size {gsz:#x}, reference {ss:#x}')
    n = words if words else ss // 4
    g, s = GW(addr, 4 * n), SW(sa, 4 * n)
    bad = []
    for i, (x, y) in enumerate(zip(g, s)):
        if x >> 26 == 18 and y >> 26 == 18 and x & 1 and y & 1 and not (x & 2 or y & 2):   # bl: same named callee
            gt = (addr + i * 4 + sx26(x & 0x3FFFFFC)) & 0xFFFFFFFF; st = (sa + i * 4 + sx26(y & 0x3FFFFFC)) & 0xFFFFFFFF
            rn = RS.get(st)
            if rn in GS and gt != GS[rn][0]:
                bad.append(i * 4)
            continue
        if mask(x, True) != mask(y, True):
            bad.append(i * 4)
    if bad:
        sys.exit(f'--layout-check {nm}: differs from the reference at +{", +".join("%X" % o for o in bad[:8])}')
    checked.append(nm + ('@%08X' % addr if ad else '') + ('[%d words]' % n if words else ''))
def layout_read(spec):
    head, _, regs = spec.partition(':')
    nm, _, ad = head.partition('=')
    if not ad or not regs:
        sys.exit(f'--layout-read {spec!r}: expected NAME=ADDR:REG=OFF[,..]')
    addr = int(ad, 16); want = [(int(r.split('=')[0], 16), int(r.split('=')[1])) for r in regs.split(',')]
    gd = tuple(out['gxdata'])
    val = {}; gdreg = set(); pend = None; cand = None; done = set()
    for x in GW(addr, 4 * 64):
        op, rd, ra, d = x >> 26, (x >> 21) & 31, (x >> 16) & 31, x & 0xFFFF
        if op in (16, 18) or x == 0x4E800020:   # straight-line code only: stop at the first branch, call or return
            break
        if op == 14 and ra == 0:                 # li rD,IMM
            val[rd] = d; gdreg.discard(rd)
        elif op == 32 and (ra, sx16(d)) == gd:   # lwz rD,__GXData slot: rD points at __GXData
            gdreg.add(rd); val.pop(rd, None)
        elif op == 38 and sx16(d) == -32768:     # stb rS,-32768(rF): a byte to the FIFO
            pend = val.get(rd)
        elif op == 32 and ra in gdreg and pend is not None:   # lwz rD,OFF(__GXData) right after that byte
            cand = (pend, sx16(d), rd); pend = None; val.pop(rd, None); gdreg.discard(rd)
        elif op == 36 and sx16(d) == -32768:     # stw rS,-32768(rF): a word to the FIFO
            if cand and rd == cand[2]:
                done.add((cand[0], cand[1]))
            cand = None
        elif op in (15, 24, 25, 28, 21, 31, 32, 34, 40, 14):   # anything else that writes rD
            val.pop(rd, None); gdreg.discard(rd)
    for r, o in want:
        if (r, o) not in done:
            sys.exit(f'--layout-read {nm}: no `CP {r:#x} <- __GXData+{o}` (stb, lwz, stw) in the code at {addr:08X}')
    checked.append('%s@%08X: %s' % (nm, addr, ', '.join('CP %#x <- __GXData+%d' % (r, o) for r, o in want)))
for spec in a.layout_check:
    layout_check(spec)
for spec in a.layout_read:
    layout_read(spec)
for n in (() if a.ref_gxbegin else ('__GXSetVCD', '__GXSetVAT', '__GXXfVtxSpecs', '__GXSetDirtyState')):
    if n in GS and n in SS:   # (with --ref-gxbegin the reference has no map: not checked)
        same(n, sda=True); checked.append(n)
out['layout_checked'] = checked
gx = sorted(v[0] for k, v in GS.items() if re.match(r'^_*GX', k))
if 'GXSetGPMetric' not in GS:
    sys.exit('GXSetGPMetric not named')
end = GS['GXSetGPMetric'][0] + GS['GXSetGPMetric'][1]
out['gx_lib'] = ['%08X' % gx[0], '%08X' % end]
# GX library helpers the game calls while a draw is open, to write vertices: no Direct GX scope
# (a scope's entry closes the open draw). GXDrawCube opens one GXBegin and calls GXDrawCubeFace
# for each face.
skip = [n for n in ('GXDrawCubeFace',) if n in GS]
if skip:
    out['gx_scope_skip'] = ['%08X' % GS[n][0] for n in skip]
js = json.dumps(out, indent=1) + '\n'
if a.out:
    open(a.out, 'w').write(js)
print(js, end='')
