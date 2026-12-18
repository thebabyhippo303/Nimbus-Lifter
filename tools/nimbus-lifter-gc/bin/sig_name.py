#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""sig_name.py: name a GameCube game's functions from another game's named functions, by code signature.

  sig_name.py --ref-dol A.dol --ref-symbols A/symbols.txt [--ref-dol B.dol --ref-symbols B/symbols.txt ...]
              --dol T.dol --symbols T/symbols.txt --out T/symbols.named.txt [--report T/naming-report.tsv]

Symbols files are decomp-toolkit (dtk) symbols.txt: `name = .section:0xADDR; // type:function size:0xN ...`.
The target's boundaries come from its own dtk analysis (dtk dol split). Nothing here knows any game.

Why it works: the Nintendo SDK, the Metrowerks runtime (MSL, TRK) and shared middleware are linked as precompiled
code, so the same function is the same instruction words in every game that links that library version, except
where the linker or the game's data layout changes them. Those words are masked before comparing:
  - absolute branch targets outside the function (b / bl to another function);
  - lis immediates (high halves of absolute addresses);
  - D-form immediates whose base is r2 or r13 (small-data offsets differ per game) or a register a lis set in the
    function (low halves of absolute addresses);
  - psq_l / psq_st offsets on the same bases.
Kept as they are: intra-function branches, stack and structure offsets, every opcode and register field.

Passes:
  1. exact masked-signature match: a target function takes the name when exactly one reference name has its
     signature and exactly one target function has it (both sides unambiguous);
  2. call-graph propagation: for every matched pair, the calls at the same instruction positions name the target's
     callees after the reference's (a callee whose code changed between library versions still gets named),
     repeated to a fixed point; conflicting evidence names nothing;
  3. the reference must name it: placeholder names (fn_*, func_*, lbl_*, zz_*) never propagate.
The target's own non-placeholder names (dtk's detections) are kept and win over any proposal.
"""
import argparse
import collections
import re
import struct
import sys

PLACEHOLDER = re.compile(r'^(fn|func|lbl|zz|sub|FUN)_[0-9A-Fa-f]{6,8}$')
SYM = re.compile(r'^(\S+) = (\.[\w.]+):0x([0-9A-Fa-f]+); // (.*)$')


def load_dol(path):
    d = open(path, 'rb').read()
    offs = struct.unpack('>18I', d[0:72]); addrs = struct.unpack('>18I', d[72:144]); sizes = struct.unpack('>18I', d[144:216])
    secs = [(a, s, o) for o, a, s in zip(offs, addrs, sizes) if s]
    def words(addr, size):
        for a, s, o in secs:
            if a <= addr and addr + size <= a + s:
                b = d[o + addr - a: o + addr - a + size]
                return list(struct.unpack('>%dI' % (len(b) // 4), b))
        return None
    return words


def load_symbols(path):
    funcs = {}
    for line in open(path, errors='replace'):
        m = SYM.match(line.strip())
        if not m or 'type:function' not in m.group(4):
            continue
        sz = re.search(r'size:0x([0-9A-Fa-f]+)', m.group(4))
        if not sz:
            continue
        funcs[int(m.group(3), 16)] = (m.group(1), int(sz.group(1), 16))
    return funcs


def masked(words, start):
    """the instruction words with game-specific fields masked; also the call sites (index -> absolute target)"""
    out = []; calls = {}; lis_regs = set(); end = start + 4 * len(words)
    for i, w in enumerate(words):
        op = w >> 26; pc = start + 4 * i
        if op == 18:  # b / bl / ba / bla
            li = w & 0x03FFFFFC
            if li & 0x02000000: li -= 0x04000000
            tgt = (li if w & 2 else pc + li) & 0xFFFFFFFF
            if not (start <= tgt < end):
                if w & 1: calls[i] = tgt
                w &= 0xFC000003
        elif op == 15 and ((w >> 16) & 31) == 0:  # lis rD, imm
            lis_regs.add((w >> 21) & 31); w &= 0xFFFF0000
        elif op in (14, 24, 25) or 32 <= op <= 55:  # addi, ori, oris, loads / stores
            ra = (w >> 16) & 31
            if ra in (2, 13) or ra in lis_regs:
                w &= 0xFFFF0000
        elif op in (56, 57, 60, 61):  # psq_l(u) / psq_st(u): 12-bit offset
            ra = (w >> 16) & 31
            if ra in (2, 13) or ra in lis_regs:
                w &= 0xFFFFF000
        out.append(w)
    return tuple(out), calls


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--ref-dol', action='append', required=True)
    ap.add_argument('--ref-symbols', action='append', required=True)
    ap.add_argument('--dol', required=True)
    ap.add_argument('--symbols', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--report')
    ap.add_argument('--min-words', type=int, default=4, help='shorter functions match only through the call graph')
    a = ap.parse_args()
    assert len(a.ref_dol) == len(a.ref_symbols)

    # reference: signature -> names, and the matched-pair data for propagation
    ref_sig = collections.defaultdict(set); ref_by_addr = {}
    for rd, rs in zip(a.ref_dol, a.ref_symbols):
        words = load_dol(rd); syms = load_symbols(rs)
        for addr, (name, size) in syms.items():
            w = words(addr, size)
            if not w:
                continue
            sig, calls = masked(w, addr)
            named = not PLACEHOLDER.match(name)
            ref_by_addr[(rd, addr)] = (name if named else None, sig, calls, {c: syms.get(t, (None,))[0] for c, t in calls.items()})
            if named and len(sig) >= a.min_words:
                ref_sig[sig].add(name)

    twords = load_dol(a.dol); tsyms = load_symbols(a.symbols)
    tinfo = {}
    for addr, (name, size) in tsyms.items():
        w = twords(addr, size)
        if w:
            tinfo[addr] = (name, masked(w, addr))
    tsig_count = collections.Counter(sig for _, (sig, _) in tinfo.values())

    names = {}; why = {}
    own = {addr: name for addr, (name, _) in tinfo.items() if not PLACEHOLDER.match(name)}
    # pass 1: unambiguous exact signatures
    pairs = []
    for addr, (name, (sig, calls)) in tinfo.items():
        cand = ref_sig.get(sig)
        if cand and len(cand) == 1 and tsig_count[sig] == 1:
            n = next(iter(cand))
            pairs.append((addr, sig, n))
            if addr not in own and n not in own.values():
                names[addr] = n; why[addr] = 'signature'
    # the reference functions behind each matched pair, for their call sites
    ref_calls_by_name = {}
    for (rd, raddr), (rname, sig, calls, callee_names) in ref_by_addr.items():
        if rname:
            ref_calls_by_name.setdefault((rname, sig), callee_names)
    # pass 2: call-graph propagation to a fixed point
    votes = collections.defaultdict(collections.Counter)
    frontier = pairs[:]
    seen_pairs = set()
    while frontier:
        nxt = []
        for taddr, sig, rname in frontier:
            if (taddr, rname) in seen_pairs:
                continue
            seen_pairs.add((taddr, rname))
            rcallees = ref_calls_by_name.get((rname, sig))
            if rcallees is None:
                continue
            _, (tsig, tcalls) = tinfo[taddr]
            for idx, ttgt in tcalls.items():
                rcal = rcallees.get(idx)
                if rcal and not PLACEHOLDER.match(rcal) and ttgt in tinfo:
                    votes[ttgt][rcal] += 1
        # settle the votes that are unanimous and not already decided
        for ttgt, c in list(votes.items()):
            if ttgt in names or ttgt in own or len(c) != 1:
                continue
            n = next(iter(c))
            if n in names.values() or n in own.values():
                continue  # a name lives at one address
            names[ttgt] = n; why[ttgt] = 'call-graph'
            tsig = tinfo[ttgt][1][0]
            nxt.append((ttgt, tsig, n))
        frontier = nxt
    conflicts = {t: c for t, c in votes.items() if len(c) > 1 and t not in own}

    # pass 3: anchored similarity. Libraries are linked in a fixed order, so the unnamed target functions between two
    # named target functions correspond to the reference functions between the same two names. A gap's functions take
    # the reference names in order when the gap has the same count and every pair is similar; otherwise each takes the
    # clearly best similar candidate of that window. Then pass 2 runs again from the new pairs. Repeated until stable.
    import difflib
    ref_funcs = sorted(((addr, v) for (rd, addr), v in ref_by_addr.items() if rd == a.ref_dol[0]), key=lambda x: x[0])
    ref_pos = {v[0]: i for i, (addr, v) in enumerate(ref_funcs) if v[0]}
    def sim(s1, s2):
        if not s1 or not s2 or not (0.6 <= len(s1) / len(s2) <= 1.67):
            return 0.0
        return difflib.SequenceMatcher(None, s1, s2, autojunk=False).ratio()
    fuzzy_n = 0
    for _round in range(8):
        cur = {addr: (own.get(addr) or names.get(addr)) for addr in tinfo}
        taddrs = sorted(tinfo); used = set(n for n in cur.values() if n)
        new = []
        i = 0
        while i < len(taddrs):
            if cur[taddrs[i]] is None:
                j = i
                while j < len(taddrs) and cur[taddrs[j]] is None:
                    j += 1
                left = cur[taddrs[i - 1]] if i > 0 else None; right = cur[taddrs[j]] if j < len(taddrs) else None
                gap = taddrs[i:j]
                if left in ref_pos and right in ref_pos and ref_pos[left] < ref_pos[right] and len(gap) <= 64:
                    window = [v for _, v in ref_funcs[ref_pos[left] + 1:ref_pos[right]] if v[0] and v[0] not in used]
                    if window:
                        if len(window) == len(gap):
                            sims = [sim(tinfo[t][1][0], w[1]) for t, w in zip(gap, window)]
                            if min(sims) >= 0.5:
                                for t, w, s in zip(gap, window, sims):
                                    new.append((t, w[0], 'anchored-order'))
                                i = j; continue
                        for t in gap:
                            scored = sorted(((sim(tinfo[t][1][0], w[1]), w[0]) for w in window), reverse=True)
                            if scored and scored[0][0] >= 0.75 and (len(scored) == 1 or scored[0][0] - scored[1][0] >= 0.1):
                                new.append((t, scored[0][1], 'anchored-similar'))
                i = j
            else:
                i += 1
        taken = set()
        added = []
        for t, n, how in new:
            if n in used or n in taken:
                continue
            taken.add(n); names[t] = n; why[t] = how; added.append((t, tinfo[t][1][0], n)); fuzzy_n += 1
        if not added:
            break
        # call-graph propagation from the new pairs whose code is identical to the reference's
        frontier = added
        while frontier:
            nxt = []
            for taddr, sig, rname in frontier:
                rcallees = ref_calls_by_name.get((rname, sig))
                if rcallees is None:
                    continue
                for idx, ttgt in tinfo[taddr][1][1].items():
                    rcal = rcallees.get(idx)
                    if rcal and not PLACEHOLDER.match(rcal) and ttgt in tinfo and ttgt not in names and ttgt not in own \
                            and rcal not in names.values() and rcal not in own.values():
                        names[ttgt] = rcal; why[ttgt] = 'call-graph'; nxt.append((ttgt, tinfo[ttgt][1][0], rcal))
            frontier = nxt

    # write: the target's symbols.txt with names applied (functions only; other lines unchanged)
    out = []
    for line in open(a.symbols, errors='replace'):
        m = SYM.match(line.rstrip('\n'))
        if m and 'type:function' in m.group(4):
            addr = int(m.group(3), 16)
            if addr in names and PLACEHOLDER.match(m.group(1)):
                line = line.replace(m.group(1) + ' = ', names[addr] + ' = ', 1)
        out.append(line if line.endswith('\n') else line + '\n')
    open(a.out, 'w').write(''.join(out))
    total = len(tinfo); kept = len(own); sig_n = sum(1 for v in why.values() if v == 'signature'); cg_n = sum(1 for v in why.values() if v == 'call-graph')
    an_n = sum(1 for v in why.values() if v.startswith('anchored'))
    print(f'{total} functions: {kept} named by the target analysis, {sig_n} by signature, {cg_n} by call graph, '
          f'{an_n} by anchored similarity, {len(conflicts)} with conflicting evidence (left unnamed); '
          f'{total - kept - sig_n - cg_n - an_n} still unnamed')
    if a.report:
        with open(a.report, 'w') as f:
            f.write('address\tname\thow\n')
            for addr in sorted(tinfo):
                n = own.get(addr) or names.get(addr)
                f.write(f'{addr:08X}\t{n or ""}\t{"target" if addr in own else why.get(addr, "")}\n')


if __name__ == '__main__':
    main()
