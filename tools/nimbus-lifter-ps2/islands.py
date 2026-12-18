#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""islands (Nimbus 2.2, lane TOOLS; taught by Naruto Ultimate Ninja 5, SLES-55605): find the code a PS2 program reaches OUTSIDE its text range.

Why: a census that decodes only the ELF's text range (discover_*.py, "main code 0x100000..0x3D5780") misses code the linker put in the
data area. UN5 has two such islands and the first boot died on one of them (NO_ENTRY at 0x5E3A00, the static initialisers). They are
different things and need different handling: one is run in place and must be lifted (--code LO:HI), the other is a patch the game COPIES
elsewhere (kernel RAM) and must not be lifted. This tool finds them, gives exact bounds and says which is which, with the evidence.

What it does (ELF32, every PT_LOAD segment; text ranges are given, everything else loaded is the outside):
  1. Reach evidence, from the whole image: direct jal / j from the text into the outside; address formation lui + addiu/ori/lw/sw...
     (the pair, the first user of the register within 7 words) from the text; aligned pointer words anywhere that point into the outside;
     runs of such words are pointer tables (init tables, vtables, handler tables).
  2. Candidate starts: direct call targets, function prologues (addiu sp,sp,-N), entries of pointer tables, and addresses formed right
     before a call to a copy loop / syscall wrapper / init walker (plain loads and stores are data and never start an island; nor does an
     address formed for anything else). From each start it sweeps forward while every word decodes (r5900.decode), stopping at an
     undecodable word, a long run of zeros, or the text range, and needs a `jr ra` whose delay slot decodes. Island = first start ..
     last `jr ra` + delay slot (end exclusive). Islands separated by <= --gap bytes are one (data words between patch routines).
  3. Per island: words before / first / last, zeros after, every reference grouped by kind, pointer tables inside or pointing in, and ROLE:
       RUN IN PLACE  a pointer table into the island whose address the text forms and passes to a callee that loops over loads and
                     calls each entry with jalr (the init walker), or direct calls into it;
       COPIED        an address of the island is formed next to a destination address outside it and a size, then passed to a
                     callee that is a copy loop or a syscall wrapper: prints source, destination, size, callee;
       else          reached, role not decided: the evidence is printed, nothing is guessed.

Usage (plain Python 3, stdlib; imports r5900.py from its own folder; run with -I):
  python3 -I islands.py ELF --text 100000:3d5780 [--text LO:HI ...] [--gap 0x100] [--min-words 8] [--all]
  python3 -I islands.py ELF --lift-report LIFT-REPORT.json     (text = the report's first code section; the others are what the lift knows)
  The text range comes from the census (discover_*.py) or the lift report; it is an input, never guessed. --all also lists code-like
  runs nothing reaches (normally data that happens to decode) and small runs.

Things to know: the sweep proves "decodes and returns", not "was compiled as code"; the reach evidence is what makes an island real, and
an island with no evidence is only printed with --all. It reads the image only: it does not run the game. The delay slot of the last
`jr ra` is part of the island (lift.py --strict refuses an unreadable delay slot).
Status: written 2026-11-14 from ORCH's isl2/isl3/ref1/dis.py. See islands.md and TTT/UN5_2_2/TOOLS-LOG.md for the proof runs.
"""
import argparse
import bisect
import json
import os
import struct
import sys

here = os.path.dirname(os.path.abspath(__file__))
sys.path[0:0] = [here]
import r5900

JR_RA = 0x03E00008
GPR = r5900.GPR_NAMES


class Image:
    def __init__(self, path):
        d = open(path, 'rb').read()
        if d[:4] != b'\x7fELF':
            raise SystemExit('islands: %s is not an ELF' % path)
        phoff, = struct.unpack_from('<I', d, 0x1C)
        phes, phn = struct.unpack_from('<HH', d, 0x2A)
        self.segs = []   # (vaddr, words tuple)
        for k in range(phn):
            t, off, va, pa, fsz, msz, fl, al = struct.unpack_from('<8I', d, phoff + phes * k)
            if t == 1 and fsz:
                n = fsz // 4
                self.segs.append((va, struct.unpack_from('<%dI' % n, d, off), va + n * 4))
        if not self.segs:
            raise SystemExit('islands: no PT_LOAD segment with file bytes')
        self.segs.sort()
        self.starts = [s[0] for s in self.segs]

    def word(self, a):
        i = bisect.bisect_right(self.starts, a) - 1
        if i < 0:
            return None
        va, ws, end = self.segs[i]
        if a >= end or a & 3:
            return None
        return ws[(a - va) >> 2]

    def loaded(self, a):
        return self.word(a & ~3) is not None

    def iter_words(self):
        for va, ws, end in self.segs:
            for k, w in enumerate(ws):
                yield va + 4 * k, w


def parse_range(s):
    lo, hi = s.split(':')
    return int(lo, 16), int(hi, 16)


def dec(w, a):
    try:
        return r5900.decode(w, a)
    except Exception:
        return None


def clean(w, a):
    i = dec(w, a)
    return i is not None and i.kind != 'unknown'


def main():
    ap = argparse.ArgumentParser(description='find the code a PS2 program reaches outside its text range')
    ap.add_argument('elf')
    ap.add_argument('--text', action='append', default=[], metavar='LO:HI', help='hex text range (repeatable)')
    ap.add_argument('--lift-report', help='LIFT-REPORT.json: use its first code section as the text range')
    ap.add_argument('--gap', type=lambda x: int(x, 0), default=0x400, help='decodable runs closer than this are one island (default 0x400: data words between patch routines)')
    ap.add_argument('--min-words', type=int, default=8)
    ap.add_argument('--all', action='store_true', help='also list unreached and small runs')
    ap.add_argument('--maxfn', type=lambda x: int(x, 0), default=0x2000, help='words from a start to its first jr ra (default 0x2000)')
    a = ap.parse_args()
    text = [parse_range(t) for t in a.text]
    if a.lift_report:
        rep = json.load(open(a.lift_report))
        cs = rep['code_sections']
        text.append((int(cs[0][0], 16), int(cs[0][1], 16)))
        print('lift report: code sections %s; text range taken: %08x-%08x' % (', '.join('%s-%s(%s)' % tuple(c) for c in cs), text[-1][0], text[-1][1]))
    if not text:
        ap.error('give the text range: --text LO:HI (from the census) or --lift-report')
    img = Image(a.elf)

    def in_text(x): return any(lo <= x < hi for lo, hi in text)
    def outside(x): return img.loaded(x) and not in_text(x)

    print('%s: %s; text %s' % (a.elf, ', '.join('%08x-%08x' % (va, e) for va, _, e in img.segs), ', '.join('%08x-%08x' % t for t in text)))
    # ---- 1. reach evidence
    calls = {}      # target -> [sites]
    pairs = {}      # formed address -> [(use_pc, op)]
    by_use = {}     # use pc -> (register, formed address)
    lui_of = {}     # use pc -> pc of its lui
    ptrw = {}       # aligned pointer word value -> [word address]
    ACC = {0x20: 'lb', 0x21: 'lh', 0x23: 'lw', 0x24: 'lbu', 0x25: 'lhu', 0x27: 'lwu', 0x37: 'ld', 0x1E: 'lq', 0x28: 'sb', 0x29: 'sh', 0x2B: 'sw', 0x3F: 'sd', 0x1F: 'sq'}
    FORM = {0x09: 'addiu', 0x0D: 'ori', 0x08: 'addi'}
    for lo, hi in text:
        for pc in range(lo, hi, 4):
            x = img.word(pc)
            if x is None:
                continue
            op = x >> 26
            if op in (2, 3):
                t = ((pc & 0xF0000000) | ((x & 0x3FFFFFF) << 2))
                if outside(t):
                    calls.setdefault(t, []).append(pc)
            elif op == 0x0F:
                rt = (x >> 16) & 31
                if rt == 0:
                    continue
                hi16 = (x & 0xFFFF) << 16
                for k in range(1, 8):
                    y = img.word(pc + 4 * k)
                    if y is None:
                        break
                    yo, rs = y >> 26, (y >> 21) & 31
                    if rs == rt and (yo in ACC or yo in FORM):
                        lo16 = y & 0xFFFF
                        v = (hi16 | lo16) if yo == 0x0D else (hi16 + (lo16 - 0x10000 if lo16 & 0x8000 else lo16)) & 0xFFFFFFFF
                        pairs.setdefault(v, []).append((pc + 4 * k, yo, pc))
                        by_use[pc + 4 * k] = (rt, v)
                        lui_of[pc + 4 * k] = pc
                        break
    for pc, x in img.iter_words():
        if not x & 3 and outside(x):
            ptrw.setdefault(x, []).append(pc)
    print('reach evidence: %d call targets, %d formed addresses and %d pointer words are in the outside' % (
        len(calls), sum(1 for v in pairs if outside(v)), sum(len(v) for v in ptrw.values())))

    # ---- 2. what the callee of a use site does, the window around a use site
    def callee_kind(t):
        """what the function at t does, from its first 64 words (to the first jr ra)"""
        sc, loop, ld, st, jalr, v1 = [], False, False, False, None, None
        for k in range(64):
            pc = t + 4 * k
            w = img.word(pc)
            i = dec(w, pc) if w is not None else None
            if i is None:
                break
            if i.mnemonic == 'addiu' and i.rt == 3 and i.rs == 0:
                v1 = i.imm
            if i.kind == 'syscall':
                sc.append(v1)
            if i.kind == 'branch' and i.target < pc:
                loop = True
            if i.kind in ('mem', 'mem128'):
                ld |= i.mnemonic.startswith('l')
                st |= i.mnemonic.startswith('s')
            if i.mnemonic == 'jalr' and jalr is None:
                jalr = pc
            if w == JR_RA:
                break
        if jalr and loop and ld:
            return 'init-walker: loop that loads a word and calls it (jalr at 0x%08X, returns to 0x%08X)' % (jalr, jalr + 8)
        if sc and not loop:
            return 'syscall wrapper (syscall %s)' % ','.join('0x%x' % c if c is not None else '?' for c in sc)
        if loop and ld and st and not jalr:
            return 'copy loop (loads and stores in a loop)'
        return 'other'

    def window(use_pc):
        """addresses formed, small immediates and the first call near a use site"""
        forms, imms, callee = [], [], None
        for k in range(-4, 13):
            pc = use_pc + 4 * k
            w = img.word(pc)
            i = dec(w, pc) if w is not None else None
            if i is None:
                continue
            if i.mnemonic in ('addiu', 'ori') and i.rs == 0 and 0 < i.imm < 0x10000:
                imms.append((GPR[i.rt], i.imm))
            if k > 0 and callee is None and i.mnemonic == 'jal':
                callee = i.target
            if pc in by_use:
                forms.append((pc, GPR[by_use[pc][0]], by_use[pc][1]))
        return sorted(set(forms)), imms, callee

    def ascii_like(w):
        return all(0x20 <= (w >> sh) & 0xFF < 0x7F for sh in (0, 8, 16, 24))

    def sweep(s):
        """forward from s while the words decode; last = the last jr ra (delay slot decodes) or None"""
        pc, zeros, last, n, asc = s, 0, None, 0, 0
        while n <= 0x40000:
            w = img.word(pc)
            if w is None or in_text(pc) or w == 0xFFFFFFFF or not clean(w, pc):
                break
            asc = asc + 1 if ascii_like(w) else 0
            zeros = zeros + 1 if w == 0 else 0
            if zeros > 64 or asc >= 4:
                break
            if w == JR_RA:
                d = img.word(pc + 4)
                di = dec(d, pc + 4) if d is not None else None
                if di is None or di.kind == 'unknown' or di.delay_slot:
                    break
                last = pc
            n += 1
            if last is None and n > a.maxfn:
                break
            pc += 4
        return last

    # ---- 3. starts: calls, prologues, pointer-table entries, and addresses formed for a copy / walker call (not plain data uses)
    why = {}
    for t in calls:
        why.setdefault(t, 'direct call')
    for va, ws, end in img.segs:
        for k, w in enumerate(ws):
            pc = va + 4 * k
            if (w >> 16) == 0x27BD and (w & 0x8000) and outside(pc):
                why.setdefault(pc, 'prologue')
    alltables = []   # (address, entries) runs of >= 3 consecutive aligned words that are outside addresses and mostly sweep to a jr ra
    for va, ws, end in img.segs:
        k = 0
        while k < len(ws):
            if not ws[k] & 3 and outside(ws[k]):
                j = k
                while j < len(ws) and not ws[j] & 3 and outside(ws[j]):
                    j += 1
                if j - k >= 3 and sum(1 for e in ws[k:j] if sweep(e) is not None) >= (j - k) * 3 // 4:
                    alltables.append((va + 4 * k, j - k))
                    for e in ws[k:j]:
                        why.setdefault(e, 'pointer table %08x' % (va + 4 * k))
                k = max(j, k + 1)
            else:
                k += 1
    for v, ss in pairs.items():
        if outside(v) and not v & 3:
            for upc, yo, lpc in ss:
                if yo in FORM:
                    forms, imms, callee = window(upc)
                    ck = callee_kind(callee) if callee else 'other'
                    if ck != 'other':
                        why.setdefault(v, 'address formed at %08x for a call to %08x (%s)' % (upc, callee, ck.split(':')[0].split(' (')[0]))
    starts = sorted(s for s in why if outside(s))
    runs = []   # (start, end, why of the start)
    for s in starts:
        if runs and runs[-1][0] <= s < runs[-1][1]:
            continue
        last = sweep(s)
        if last is not None:
            runs.append((s, last + 8, why[s]))
    isl = []    # (lo, hi, why of lo, number of runs, bytes between runs)
    for lo, hi, w in runs:
        if isl and lo - isl[-1][1] <= a.gap:
            isl[-1] = (isl[-1][0], max(isl[-1][1], hi), isl[-1][2], isl[-1][3] + 1, isl[-1][4] + max(0, lo - isl[-1][1]))
        else:
            isl.append((lo, hi, w, 1, 0))

    def u(x): return '0x%08X' % x

    shown = 0
    for lo, hi, lowhy, nruns, between in isl:
        nw = (hi - lo) // 4
        refs_calls = [(t, s) for t, ss in calls.items() for s in ss if lo <= t < hi]
        refs_form = [(v, upc, yo) for v, ss in pairs.items() if lo <= v < hi for upc, yo, _ in ss if yo in FORM]
        refs_data = [(v, upc, yo) for v, ss in pairs.items() if lo <= v < hi for upc, yo, _ in ss if yo in ACC]
        ptrs = [(v, wa) for v, ws in ptrw.items() if lo <= v < hi for wa in ws if not lo <= wa < hi]
        tables = [(t0, n) for t0, n in alltables if lo <= img.word(t0) < hi and not lo <= t0 < hi]
        reached = bool(refs_calls or refs_form or tables)
        if not (reached and nw >= a.min_words) and not a.all:
            continue
        shown += 1
        print('=' * 78)
        print('ISLAND %s..%s  %d bytes, %d words%s' % (u(lo), u(hi), hi - lo, nw, '' if reached else '   (NOT REACHED by a call, a formed address or a pointer table)'))
        print('  start evidence: %s | %d decodable run(s), %d byte(s) between them (data inside the island)' % (lowhy, nruns, between))
        wl = [img.word(x) for x in range(lo, hi, 4)]
        print('  decode: %d words r5900 cannot decode; %d jr ra; %d prologues (addiu sp,sp,-N); last jr ra %s + delay slot' % (
            sum(1 for k, w in enumerate(wl) if not clean(w, lo + 4 * k)), sum(1 for w in wl if w == JR_RA),
            sum(1 for w in wl if (w >> 16) == 0x27BD and w & 0x8000), u(hi - 8)))
        print('  words before: %s' % ' '.join('%08x' % (img.word(x) or 0) for x in range(lo - 16, lo, 4)))
        print('  first words : %s' % ' '.join('%08x' % w for w in wl[:4]))
        print('  last words  : %s' % ' '.join('%08x' % w for w in wl[-4:]))
        z = hi
        while img.word(z) == 0 and z < hi + 0x1000:
            z += 4
        print('  after       : %d zero byte(s) to %s, then %s' % (z - hi, u(z), ' '.join('%08x' % (img.word(x) or 0) for x in range(z, z + 16, 4))))
        print('  reached by  : %d direct call(s), %d address formation(s) (addiu/ori), %d data access(es) (lw/sw...), %d pointer word(s) in %d table(s)' % (len(refs_calls), len(refs_form), len(refs_data), len(ptrs), len(tables)))
        for t, s in sorted(refs_calls)[:6]:
            print('      call   %s -> %s' % (u(s), u(t)))
        for v, upc, yo in sorted(refs_form, key=lambda r: r[1])[:14]:
            print('      forms  %s at %s (lui) / %s (%s)' % (u(v), u(lui_of[upc]), u(upc), FORM[yo]))
        if len(refs_form) > 14:
            print('      ... %d more' % (len(refs_form) - 14))
        for t0, n in tables:
            print('      pointer table %s: %d entries -> %s..%s' % (u(t0), n, u(img.word(t0)), u(img.word(t0 + 4 * (n - 1)))))
        # ---- role
        roles = []
        for t0, n in tables:
            for upc, yo, lpc in pairs.get(t0, []):
                if yo in FORM:
                    forms, imms, callee = window(upc)
                    roles.append(('walk', t0, n, upc, callee, callee_kind(callee) if callee else 'no call'))
        for v, upc, yo in sorted(refs_form, key=lambda r: r[1]):
            forms, imms, callee = window(upc)
            if callee is None:
                continue
            kind = callee_kind(callee)
            if kind.startswith('copy loop') or kind.startswith('syscall wrapper'):
                dests = [(r, f) for _, r, f in forms if not lo <= f < hi and f != v and f >= 0x80000 and not f & 3]
                roles.append(('copy', v, upc, dests, [i for r, i in imms], callee, kind))
        walks = [r for r in roles if r[0] == 'walk' and r[5].startswith('init-walker')]
        copies = [r for r in roles if r[0] == 'copy' and r[3] and r[4]]
        for r in walks:
            print('  ROLE evidence: table %s (%d entries) address formed at %s (lui), passed to %s: %s' % (u(r[1]), r[2], u(lui_of[r[3]]), u(r[4]), r[5]))
        for r in copies:
            print('  ROLE evidence: %s formed at %s (lui); same window: %s; sizes %s; callee %s: %s' % (u(r[1]), u(lui_of[r[2]]), ', '.join('%s=%s' % (rg, u(f)) for rg, f in r[3]), ','.join('0x%x' % x for x in r[4]), u(r[5]), r[6]))
        if walks and not copies:
            print('  ROLE: RUN IN PLACE (table walked by %s, which calls every entry): lift it (lift.py --code %x:%x)' % (u(walks[0][4]), lo, hi))
        elif copies and not walks:
            print('  ROLE: COPIED ELSEWHERE, not run here: %d copy site(s) %s (lui); destinations %s' % (len(copies), ', '.join(u(lui_of[r[2]]) for r in copies), ', '.join(sorted({u(f) for r in copies for _, f in r[3]}))))
        elif copies and walks:
            print('  ROLE: BOTH a walked table and copy sites: read the evidence above')
        elif refs_calls:
            print('  ROLE: RUN IN PLACE (called directly from the text %d time(s)): lift it (lift.py --code %x:%x)' % (len(refs_calls), lo, hi))
        elif tables:
            print('  ROLE: not decided: reached by %d pointer table(s) whose entries (3 of 4 at least) sweep to a return, but no walker (a loop that calls each entry) was found next to a use of the table address. Look at who forms the table address (lui/addiu may be further apart than 7 words, or gp-relative)' % len(tables))
        else:
            print('  ROLE: not decided (reached, but no walker and no copy found)')
    print('=' * 78)
    print('%d island(s) listed (gap %#x, min %d words)' % (shown, a.gap, a.min_words))
    return 0


if __name__ == '__main__':
    sys.exit(main())
