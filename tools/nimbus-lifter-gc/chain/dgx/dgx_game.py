#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""dgx_game.py --dol MAIN.dol --symbols SYMBOLS.txt [--out dgx.json]: the per-game values kit/chain/dgx/mk_c18d.py needs,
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
"""
import argparse, json, os, re, struct, sys

SAGAS_DOL = os.path.expanduser('~/agentlab/luna-01-disk/workspace/dbzsagas/private/orig/GZEE70/sys/main.dol')
SAGAS_SYMS = os.path.expanduser('~/agentlab/luna-01-disk/workspace/dbzsagas/repo/config/GZEE70/symbols.txt')
ap = argparse.ArgumentParser()
ap.add_argument('--dol', required=True); ap.add_argument('--symbols', required=True); ap.add_argument('--out')
a = ap.parse_args()

def load(p):
    d = open(p, 'rb').read()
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
GW, SW = load(a.dol), load(SAGAS_DOL)
GS, SS = syms(a.symbols), syms(SAGAS_SYMS)
SDA_LS = {32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 48, 49, 50, 51, 52, 53, 54, 55}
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

out = {'symbols': os.path.abspath(a.symbols)}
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
for n in ('__GXSetVCD', '__GXSetVAT', '__GXXfVtxSpecs', '__GXSetDirtyState'):
    if n in GS and n in SS:
        same(n, sda=True); checked.append(n)
out['layout_checked'] = checked
gx = sorted(v[0] for k, v in GS.items() if re.match(r'^_*GX', k))
if 'GXSetGPMetric' not in GS:
    sys.exit('GXSetGPMetric not named')
end = GS['GXSetGPMetric'][0] + GS['GXSetGPMetric'][1]
out['gx_lib'] = ['%08X' % gx[0], '%08X' % end]
js = json.dumps(out, indent=1) + '\n'
if a.out:
    open(a.out, 'w').write(js)
print(js, end='')
