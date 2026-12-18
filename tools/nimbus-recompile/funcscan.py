#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""funcscan.py - function boundaries for a GameCube DOL without a symbol map (Nimbus Phase 1).

  funcscan.py DOL OUT.map [--report OUT.json] [--truth MAP]

Writes "ADDR SIZE func_ADDR" lines (hex, no 0x; DolRecomp's symbol-map format, read by hy_emit).
Correctness does not depend on the boundaries: hy_emit tiles every text byte (gaps become their own
ranges) and every generated function can be entered at any instruction, so a wrong boundary only
costs a dispatcher round trip where code falls from one range into the next. Good boundaries keep
intra-function branches as local gotos and match the call targets the code generator works with.

Seeds (function entries), strongest first:
  entry     the DOL entry point; the start of every text section
  call      targets of `bl` (and `bla`) inside text
  tail      targets of `b` that leave the function they are in (tail calls), when the target starts
            after a terminator / padding
  codeptr   lis/addi (or lis/ori) pairs in code that build a text address (callbacks, thread entries)
  dataptr   words in the data sections that point into text (vtables, callback tables), when the
            target starts after a terminator / padding and is not a jump-table entry
  after     code that follows a function's last terminator and is not reached from that function
            (only called through computed pointers)
Function extent: from its seed, follow branches that stay before the next seed (jump tables of
`bctr` switches count as internal targets); the function ends at the first terminator (blr, bctr,
b out, rfi) past every internal target. Trailing zero words are padding (hy_emit tiles them).
--truth MAP (ADDR SIZE NAME) scores the seeds against a real symbol map (e.g. the Sagas map).
"""
import argparse, bisect, json, struct, sys
from collections import Counter

def be32(b, o): return struct.unpack_from('>I', b, o)[0]
def sext(v, bits): return v - (1 << bits) if v & (1 << (bits - 1)) else v

class Dol:
    def __init__(self, path):
        d = open(path, 'rb').read()
        self.raw = d
        off = struct.unpack('>18I', d[0:72]); addr = struct.unpack('>18I', d[72:144]); size = struct.unpack('>18I', d[144:216])
        self.entry = be32(d, 0xE0)
        self.text = [(addr[i], size[i], off[i]) for i in range(7) if size[i]]
        self.data = [(addr[i], size[i], off[i]) for i in range(7, 18) if size[i]]
        self.words = {}
        for a, s, o in self.text:
            for k in range(0, s, 4): self.words[a + k] = be32(d, o + k)
        self.dwords = {}
        for a, s, o in self.data:
            for k in range(0, s - 3, 4): self.dwords[a + k] = be32(d, o + k)
    def in_text(self, x): return x in self.words
    def section_of(self, x):
        for a, s, o in self.text:
            if a <= x < a + s: return (a, a + s)
        return None

BLR = 0x4E800020; BCTR = 0x4E800420; RFI = 0x4C000064

def decode_branch(w, pc):
    """-> (kind, target) kind in b, bl, bc, bclr, bcctr, rfi or None"""
    op = w >> 26
    if op == 18:
        t = sext(w & 0x03FFFFFC, 26) & 0xFFFFFFFF
        if not (w & 2): t = (pc + t) & 0xFFFFFFFF
        return ('bl' if w & 1 else 'b'), t
    if op == 16:
        t = sext(w & 0xFFFC, 16) & 0xFFFFFFFF
        if not (w & 2): t = (pc + t) & 0xFFFFFFFF
        bo = (w >> 21) & 31
        if w & 1: return 'bcl', t
        return ('b' if (bo & 0x14) == 0x14 else 'bc'), t
    if op == 19:
        xo = (w >> 1) & 0x3FF; bo = (w >> 21) & 31
        always = (bo & 0x14) == 0x14
        if xo == 16: return ('bclrl' if w & 1 else ('blr' if always else 'bclr_c')), None
        if xo == 528: return ('bcctrl' if w & 1 else ('bctr' if always else 'bcctr_c')), None
        if xo == 50: return 'rfi', None
    return None, None

def is_terminator(kind): return kind in ('blr', 'bctr', 'rfi', 'b')

def scan(dol):
    W = dol.words
    seeds = {}  # addr -> kind
    def add(a, k):
        if a in W and a not in seeds: seeds[a] = k
    add(dol.entry, 'entry')
    for a, s, o in dol.text: add(a, 'entry')
    # call targets, lis/addi code pointers
    lis = {}
    codeptr = set()
    for pc in sorted(W):
        w = W[pc]
        k, t = decode_branch(w, pc)
        if k in ('bl', 'bcl') and t in W: add(t, 'call')
        op = w >> 26; rd = (w >> 21) & 31; ra = (w >> 16) & 31; imm = w & 0xFFFF
        if op == 15 and ra == 0: lis[rd] = (pc, imm << 16)
        elif op in (14, 24) and ra in lis and pc - lis[ra][0] <= 32:
            v = (lis[ra][1] + (sext(imm, 16) if op == 14 else imm)) & 0xFFFFFFFF
            if v in W: codeptr.add(v)
            if rd != ra: pass
            else: lis.pop(ra, None)
        elif k is not None and k not in ('bc', 'bcl', 'bl'):
            lis.clear()
    # jump tables: bctr preceded (within 12 words) by lis/addi of a data address, lwzx, mtctr
    jt_entries = set(); jt_of = {}
    for pc in sorted(W):
        if W[pc] != BCTR: continue
        base = None; regs = {}
        for q in range(pc - 48, pc, 4):
            w = W.get(q)
            if w is None: continue
            op = w >> 26; rd = (w >> 21) & 31; ra = (w >> 16) & 31; imm = w & 0xFFFF
            if op == 15 and ra == 0: regs[rd] = imm << 16
            elif op == 14 and ra in regs:
                v = (regs[ra] + sext(imm, 16)) & 0xFFFFFFFF
                if v in dol.dwords or v in W: base = v
        if base is None: continue
        sec = dol.section_of(pc); ents = []
        a = base
        while True:
            v = dol.dwords.get(a, W.get(a))
            if v is None or v not in W or not (sec[0] <= v < sec[1]) or abs(v - pc) > 0x10000: break
            ents.append(v); a += 4
            if len(ents) > 4096: break
        if len(ents) >= 2:
            jt_of[pc] = ents; jt_entries.update(ents)
    def starts_clean(a):
        """previous word is a terminator or padding (or a section start)"""
        p = W.get(a - 4)
        if p is None: return True
        k, _ = decode_branch(p, a - 4)
        return p == 0 or is_terminator(k) or k == 'bctr'
    for v in codeptr:
        if v not in jt_entries and starts_clean(v): add(v, 'codeptr')
    for a, v in dol.dwords.items():
        if v in W and v & 3 == 0 and v not in jt_entries and starts_clean(v): add(v, 'dataptr')
    # extents, iterated: tail-call targets and code after a function become new seeds
    for it in range(8):
        order = sorted(seeds); funcs = []; new = 0
        for i, s in enumerate(order):
            sec = dol.section_of(s); limit = min(order[i + 1] if i + 1 < len(order) else sec[1], sec[1])
            pc = s; maxt = s; end = None
            while pc < limit:
                w = W[pc]; k, t = decode_branch(w, pc)
                if k in ('bc', 'b') and t is not None and s <= t < limit and t > maxt: maxt = t
                if pc in jt_of:
                    for t2 in jt_of[pc]:
                        if s <= t2 < limit and t2 > maxt: maxt = t2
                if k == 'b' and t is not None and not (s <= t < limit) and t in W and t not in seeds and starts_clean(t) and t not in jt_entries:
                    seeds[t] = 'tail'; new += 1
                if (is_terminator(k) and not (k == 'b' and t is not None and s <= t < limit and t > pc)) and pc >= maxt:
                    end = pc + 4; break
                pc += 4
            if end is None: end = pc
            # padding, then unreached code -> new seed
            q = end
            while q < limit and W[q] == 0: q += 1 * 4
            if q < limit and q not in seeds:
                seeds[q] = 'after'; new += 1
            funcs.append((s, end))
        if not new: break
    return seeds, funcs, jt_of, it + 1

def load_truth(path):
    t = {}
    for line in open(path):
        p = line.split()
        if len(p) >= 2:
            try: t[int(p[0], 16)] = int(p[1], 16)
            except ValueError: pass
    return t

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('dol'); ap.add_argument('out'); ap.add_argument('--report'); ap.add_argument('--truth')
    a = ap.parse_args()
    dol = Dol(a.dol)
    seeds, funcs, jts, iters = scan(dol)
    with open(a.out, 'w') as f:
        for s, e in funcs: f.write('%08X %08X func_%08X\n' % (s, e - s, s))
    text_bytes = sum(s for _, s, _ in dol.text); covered = sum(e - s for s, e in funcs)
    rep = dict(dol=a.dol, functions=len(funcs), seed_kinds=dict(Counter(seeds.values())), jump_tables=len(jts),
               jump_table_entries=sum(len(v) for v in jts.values()), iterations=iters, text_bytes=text_bytes,
               function_bytes=covered, function_coverage=round(covered / text_bytes, 4),
               padding_or_gap_bytes=text_bytes - covered)
    if a.truth:
        t = load_truth(a.truth); tt = {x for x, sz in t.items() if dol.in_text(x) and sz}
        mine = {s for s, _ in funcs}
        rep['truth'] = dict(map=a.truth, truth_functions=len(tt), found=len(mine & tt), missed=len(tt - mine), extra=len(mine - tt),
                            recall=round(len(mine & tt) / max(1, len(tt)), 4), precision=round(len(mine & tt) / max(1, len(mine)), 4),
                            extra_by_kind=dict(Counter(seeds.get(x, '?') for x in mine - tt)),
                            exact_extent=sum(1 for s, e in funcs if t.get(s) == e - s),
                            missed_sample=['%08X' % x for x in sorted(tt - mine)[:20]],
                            extra_sample=['%08X:%s' % (x, seeds.get(x)) for x in sorted(mine - tt)[:20]])
    js = json.dumps(rep, indent=1)
    if a.report: open(a.report, 'w').write(js + '\n')
    print(js)

if __name__ == '__main__': main()
