#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""psfast.py SRC_FUNCS OUT_FUNCS [--base DIR]: paired-single code on host locals, for the finished tree of a game (ARM cores).

regalloc.py treats every paired-single statement as a barrier: registers spill to ctx around it, the helper works on ctx through
indices, and each statement repeats the FP-available check and the ctx->pc store. A 66-instruction matrix function comes out at
5,000 hot ARM instructions. This pass rewrites func_X and loop_X bodies (never func_X_orig) in straight-line regions:

  - a region opens at a paired-single statement and closes at anything it cannot see through: a goto target, a branch, a return,
    a call that may read guest registers. At the close every value it holds goes back to ctx, so the code outside is unchanged;
  - inside, ctx->gpr[n], ctx->fpr[n], ctx->ps1[n] live in locals q_Gn, q_Fn, q_Pn, loaded at first use (spill and reload lines from
    regalloc become plain copies);
  - arithmetic goes through nimbus_fp_inline.h, the runtime's own rules on values, so every input gives what the helper gives. FPRF is
    written once, from the last operation, at the close or on an exit;
  - psq loads and stores use cg_ps.h, the same fast path as nimbus_ppc_psq_*_inline on values. What it refuses goes to
    nimbus_ppc_psq_load/store with every held value in ctx, as before;
  - one FP-available check per region: MSR[FP] only changes through a barrier (regalloc's rule). The ctx->pc stores go: exceptions take
    cia as an argument, and the last one is written back at the close.

Every statement it does not know closes the region and passes through byte for byte. Files with no paired-single statement are not
written. --base DIR: read a file from DIR when it exists there (a game's ARM overlay), else from SRC_FUNCS.
"""
import argparse, os, re, sys
from pathlib import Path

HEAD = re.compile(r'^(static )?(__attribute__\(\([^)]*\)\) )?void ((?:func|loop|hy|nix)_\w+)\(CPUState\* (?:restrict )?ctx\) \{$')
LABEL = re.compile(r'^(label_[0-9A-F_]+|return_dispatch_[0-9A-F]+):$')
INSN = re.compile(r'^    // ([0-9A-F]{8}): (\S+)')
PC = re.compile(r'^\s*ctx->pc = 0x[0-9A-F]+u;$')
REG = re.compile(r'ctx->(gpr|fpr|ps1)\[(\d+)\]')
ASSIGN = re.compile(r'\s*=(?!=)')
COMPOUND = re.compile(r'\s*(\+=|-=|\|=|&=|\^=|<<=|>>=|\*=|/=|%=|\+\+|--)')
COPY = re.compile(r'^\s*((?:ctx->(?:gpr|fpr|ps1)\[\d+\]|r_[GFP]\d+) = (?:ctx->(?:gpr|fpr|ps1)\[\d+\]|r_[GFP]\d+);\s*)+$')
CHECK = re.compile(r'^\s*if \(!ppc_fp_available_inline\(ctx, (0x[0-9A-F]+u)\)\) (.+)$')
PSQ = re.compile(r'^\s*ppc_psq_(load|store)_inline\(ctx, (\d+)u?, ea, (true|false), (\d+)u?, (true|false), (0x[0-9A-F]+u)\);$')
EXC = re.compile(r'^\s*if \(ctx->exception\) (.+)$')
EA = re.compile(r'^\s*u32 ea = (.+);$')
UPD = re.compile(r'^\s*(ctx->gpr\[\d+\]|r_G\d+) = ea;$')
ARITH = re.compile(r'^\s*ppc_(ps_add_op|ps_sub_op|ps_mul_op|ps_muls0|ps_muls1|ps_madd_op|ps_madds0|ps_madds1|ps_sum0|ps_sum1)\(ctx, ([^)]*)\);$')
# what a statement inside a region may call: guest memory (no guest register changes) and pure value functions
PURE = {'mem_read8', 'mem_read16', 'mem_read32', 'mem_read64', 'mem_write8', 'mem_write16', 'mem_write32', 'mem_write64',
        'cg_inl_read8', 'cg_inl_read16', 'cg_inl_read32', 'cg_inl_read64', 'cg_inl_write8', 'cg_inl_write16', 'cg_inl_write32',
        'cg_inl_write64', 'cgs_f32_from_bits', 'cgf_f32_from_bits', 'sagas_f32_from_bits', 'bswap16', 'bswap32', 'bswap64',
        'nimbus_ps_f64_from_f32_bits', 'nimbus_ps_f32_bits_from_f64', 'if', 'sizeof', 'u32', 's32', 'u16', 's16', 'u8', 's8', 'u64', 's64', 'f32', 'f64'}
CALLISH = re.compile(r'\b([A-Za-z_]\w*)\s*\(')
OTHER_CTX = re.compile(r'ctx->(?!gpr\[\d+\]|fpr\[\d+\]|ps1\[\d+\]|cr\b|xer\b|lr\b|ctr\b)')
INCLUDE = '#include "/home/charles-ruble/nimbus/runtime/nimbus-cpu-r2/include/nimbus_fp_inline.h"\n#include "cg_ps.h"\n'
# --portable (the nimbus-lift chain, option ps_fast): the runtime's include directory is on the compiler's path and cg_ps.h sits beside
# the function files; the includes go after the file's own, which declare CPUState
PORTABLE = '#include "nimbus_fp_inline.h"\n#include "cg_ps.h"\n'


def q(kind, n):
    return 'q_%s%s' % ({'gpr': 'G', 'fpr': 'F', 'ps1': 'P'}[kind], n)


class Region:
    def __init__(self):
        self.on = False
        self.held = {}          # local -> True when newer than ctx
        self.chk = False        # an FP-available check passed in this region
        self.cls = False        # q_L holds lane 0 of the last arithmetic result, whose FPRF class ctx->fpscr does not have yet
        self.fs = False         # q_S holds ctx->fpscr's control bits
        self.pc = None          # the last ctx->pc store not written
        self.gq = set()         # (kind, gqr, indexed) tested in this region: q_T names the result
        self.used = set()
        self.single = set()     # locals known to hold a rounded single: the multiplier rounding leaves them unchanged

    def field(self, name):
        return {'G': 'ctx->gpr', 'F': 'ctx->fpr', 'P': 'ctx->ps1'}[name[2]] + '[%s]' % name[3:]

    def stores(self):
        s = ' '.join('%s = %s;' % (self.field(k), k) for k, d in sorted(self.held.items()) if d)
        if self.cls:
            s += ' ctx->fpscr = nimbus_fp_set_fprf(ctx->fpscr, nimbus_ppc_classify_f32_((f32)q_L));'
        return s.strip()

    def close(self, out):
        if self.on:
            s = self.stores()
            if s: out.append('    ' + s)
            if self.pc: out.append(self.pc)
        used = self.used
        self.__init__()
        self.used = used

    def need(self, names, out):
        """names read next: load the ones not held"""
        ls = []
        for n in names:
            if n not in self.held:
                self.held[n] = False; self.used.add(n)
                ls.append('%s = %s;' % (n, self.field(n)))
        if ls: out.append('    ' + ' '.join(ls))

    def wrote(self, *names):
        for n in names:
            self.held[n] = True; self.used.add(n)
            self.single.discard(n)

    def rename(self, line):
        return REG.sub(lambda m: q(m.group(1), m.group(2)), line)

    def effects(self, lines):
        """(read, written) locals of a statement group that only names registers by constant index"""
        rd, wr = [], []
        for l in lines:
            for m in REG.finditer(l):
                n = q(m.group(1), m.group(2))
                after = l[m.end():m.end() + 4]
                if COMPOUND.match(after):
                    rd.append(n); wr.append(n)
                else:
                    (wr if ASSIGN.match(after) else rd).append(n)
        return rd, wr


def safe(lines):
    """a statement group the region can hold across: no exits, no calls that see ctx registers"""
    for l in lines:
        if CHECK.match(l): continue
        t = l.split('//')[0]
        if re.search(r'\b(return|goto|switch|case)\b', t) or OTHER_CTX.search(t) or '&ctx' in t or '*ctx' in t: return False
        if re.search(r'ctx->(gpr|fpr|ps1)\b(?!\[\d+\])', t) or re.search(r'(\+\+|--)\s*ctx->', t): return False
        for c in CALLISH.findall(t):
            if c not in PURE: return False
    return True


def arith(r, name, args, out):
    # register numbers come as 7 or as 0x7u (the portable chain writes ps_madds operands in hex)
    a = [x.strip() for x in args.split(',')]
    a = [x if x in ('true', 'false') else str(int(x.rstrip('uU'), 0)) for x in a]
    F, P = (lambda i: 'q_F%s' % i), (lambda i: 'q_P%s' % i)
    d = int(a[0])
    if name in ('ps_add_op', 'ps_sub_op', 'ps_mul_op'):
        x, y = a[1], a[2]
        r.need([F(x), P(x), F(y), P(y)], out)
        s = '_s' if name == 'ps_mul_op' and {F(y), P(y)} <= r.single else ''
        call = 'nimbus_fp_%s%s(%s, %s, %s, %s, &t0, &t1, &c);' % (name[:-3], s, F(x), P(x), F(y), P(y))
    elif name in ('ps_muls0', 'ps_muls1'):
        x, c = a[1], a[2]
        m = F(c) if name == 'ps_muls0' else P(c)
        r.need([F(x), P(x), m], out)
        call = 'nimbus_fp_ps_muls0%s(%s, %s, %s, &t0, &t1, &c);' % ('_s' if m in r.single else '', F(x), P(x), m)
    elif name in ('ps_madd_op', 'ps_madds0', 'ps_madds1'):
        x, c, b = a[1], a[2], a[3]
        if name == 'ps_madd_op':
            # the flags come as false / true or, from the chain printer (ps_nmadd), as 0x0u / 0x1u
            c0, c1, sub, neg = F(c), P(c), *(int(x not in ('false', '0')) for x in a[4:6])
        else:
            c0 = c1 = F(c) if name == 'ps_madds0' else P(c)
            sub = neg = 0
        r.need([F(x), P(x), c0, c1, F(b), P(b)], out)
        if not r.fs:
            out.append('    q_S = ctx->fpscr;'); r.fs = True
        call = 'nimbus_fp_ps_madd%s(q_S, %s, %s, %s, %s, %s, %s, %d, %d, &t0, &t1, &c);' % ('_s' if {c0, c1} <= r.single else '', F(x), P(x), c0, c1, F(b), P(b), sub, neg)
    else:   # ps_sum0, ps_sum1: lane 0 = a0 + b1, lane 1 = c1; lane 0 = c0, lane 1 = a0 + b1
        x, c, b = a[1], a[2], a[3]
        keep = P(c) if name == 'ps_sum0' else F(c)
        r.need([F(x), P(b), keep], out)
        s = 'nimbus_lane2(%s, %s, %s + %s)' % (F(x), P(b), F(x), P(b))
        call = 'nimbus_fp_store_pair_values(%s, %s, &t0, &t1, &c);' % ((s, keep) if name == 'ps_sum0' else (keep, s))
    out.append('    { f64 t0, t1; u32 c; %s %s = t0; %s = t1; q_L = t0; }' % (call, F(d), P(d)))
    r.wrote(F(d), P(d)); r.single |= {F(d), P(d)}; r.cls = True


def psq(r, group, m, out):
    """the block of a psq statement: { ea, the access, the exception exit, [the update] }"""
    kind, s, w, gq, ix, cia = m.groups()
    ea = next(EA.match(l).group(1) for l in group if EA.match(l))
    exc = next(EXC.match(l).group(1) for l in group if EXC.match(l))
    upd = next((UPD.match(l).group(1) for l in group if UPD.match(l)), None)
    F, P = 'q_F%s' % s, 'q_P%s' % s
    rd, _ = r.effects(['ea ' + ea])
    if kind == 'store': rd += [F] + ([] if w == 'true' else [P])
    r.need(rd, out)
    # (a local regalloc named stays as it is: its copy lines keep it equal to the ctx value here)
    T = 'q_T%s%s%s' % (kind[0], gq, 'x' if ix == 'true' else '')
    if (kind, gq, ix) not in r.gq:   # the GQR and HID2 tests, once a region
        out.append('    %s = cgps_float_%s(ctx, %s, %s);' % (T, kind, gq, ix))
        r.gq.add((kind, gq, ix)); r.used.add(T)
    out.append('    {')
    out.append('        u32 ea = %s;' % r.rename(ea))
    st = r.stores()     # what the slow path sees: every newer value, and the destination as it was
    if kind == 'load':
        get = '%s = CGPS_LOADF(ctx, ea); %s = 1.0;' % (F, P) if w == 'true' else 'cgps_loadf2(ctx, ea, &%s, &%s);' % (F, P)
        out.append('        if (__builtin_expect(%s && !(ea & 3u), 1)) { %s }' % (T, get))
        out.append('        else if (!cgps_load(ctx, ea, %s, %s, %s, &%s, &%s)) {' % (w, gq, ix, F, P))
        out.append('            %s ctx->pc = %s; nimbus_ppc_psq_load(ctx, %s, ea, %s, %s, %s, %s); %s = ctx->fpr[%s]; %s = ctx->ps1[%s];' % (st, cia, s, w, gq, ix, cia, F, s, P, s))
        r.wrote(F, P); r.single |= {F, P}   # every psq_l type gives singles (1.0 for a missing lane)
    else:
        put = 'CGPS_STOREF(ctx, ea, %s);' % F if w == 'true' else 'cgps_storef2(ctx, ea, %s, %s);' % (F, P)
        out.append('        if (__builtin_expect(%s && !(ea & 3u), 1)) { %s }' % (T, put))
        out.append('        else if (!cgps_store(ctx, ea, %s, %s, %s, %s, %s)) {' % (w, gq, ix, F, '0.0' if w == 'true' else P))
        out.append('            %s ctx->pc = %s; nimbus_ppc_psq_store(ctx, %s, ea, %s, %s, %s, %s);' % (st, cia, s, w, gq, ix, cia))
    out.append('        }')
    out.append('        if (ctx->exception) { %s %s }' % (r.stores(), exc))
    if upd:
        n = r.rename(upd)
        out.append('        %s = ea;' % n)
        if n.startswith('q_'): r.wrote(n)
    out.append('    }')


def body(lines):
    """the rewritten body of one function, or None when it has no paired-single statement"""
    txt = '\n'.join(lines)
    if 'ppc_psq_' not in txt and 'ppc_ps_' not in txt: return None
    targets = set(re.findall(r'\b((?:label|return_dispatch)_[0-9A-F_]+)\b(?!:)', txt))
    out, r, i, n, sites = [], Region(), 0, len(lines), 0
    while i < n:
        l = lines[i]
        if l == '    switch (ctx->pc) {':
            r.close(out)
            while lines[i] != '    }':
                out.append(lines[i]); i += 1
            out.append(lines[i]); i += 1
            continue
        m = LABEL.match(l)
        if m:
            if m.group(1) in targets or m.group(1).startswith('return_dispatch'):
                r.close(out); out.append(l)
            i += 1
            continue
        if PC.match(l) and r.on:
            r.pc = l; i += 1
            continue
        if not INSN.match(l):
            if l.strip() == '':
                out.append(l)
            elif re.match(r'^\s*r_DC -= \d+;$', l):
                out.append(l)
            elif r.on and COPY.match(l):
                rd, wr = r.effects([l])
                r.need(rd, out)
                out.append(r.rename(l)); r.wrote(*wr)
            else:
                r.close(out); out.append(l)
            i += 1
            continue
        j = i + 1
        while j < n and lines[j] != '' and not LABEL.match(lines[j]) and not INSN.match(lines[j]) and not PC.match(lines[j]):
            j += 1
        group = lines[i:j]
        i = j
        chk = next((CHECK.match(x) for x in group if CHECK.match(x)), None)
        pq = next((PSQ.match(x) for x in group if PSQ.match(x)), None)
        ar = next((ARITH.match(x) for x in group if ARITH.match(x)), None)
        if pq or ar:
            r.on = True
        if not r.on or not (pq or ar or safe(group)):
            r.close(out); out += group
            continue
        out.append(group[0])
        if chk and not r.chk:
            if r.pc: out.append(r.pc); r.pc = None
            st = r.stores()
            out.append('    if (!ppc_fp_available_inline(ctx, %s)) { %s %s }' % (chk.group(1), st, chk.group(2)))
            r.chk = True
        if pq:
            psq(r, group, pq, out); sites += 1
        elif ar:
            arith(r, ar.group(1), ar.group(2), out); sites += 1
        else:
            rest = [x for x in group[1:] if not CHECK.match(x)]
            rd, wr = r.effects(rest)
            r.need(rd, out)
            out += [r.rename(x) for x in rest]
            r.wrote(*wr)
    r.close(out)
    if not sites: return None
    decl = []
    fs = sorted(x for x in r.used if x[2] in 'FP')
    gs = sorted(x for x in r.used if x[2] == 'G')
    ts = sorted(x for x in r.used if x[2] == 'T')
    fs = [x for x in fs]
    if fs: decl.append('f64 ' + ', '.join(fs) + ';')
    if gs: decl.append('u32 ' + ', '.join(gs) + ';')
    if ts: decl.append('int ' + ', '.join(ts) + ';')
    if 'q_L' in '\n'.join(out): decl.append('f64 q_L;')
    if 'q_S' in '\n'.join(out): decl.append('u32 q_S;')
    return ['    ' + ' '.join(decl)] + out, sites


_PS_DST = None
_PS_BASE = None
_PS_PORTABLE = False


def _psfast_one(p):
    q2 = Path(_PS_BASE) / p.name if _PS_BASE and (Path(_PS_BASE) / p.name).exists() else p
    ls = q2.read_text(errors='surrogateescape').split('\n')
    out, i, changed, sites = [], 0, 0, 0
    while i < len(ls):
        m = HEAD.match(ls[i])
        if not m or m.group(3).endswith('_orig'):
            out.append(ls[i]); i += 1
            continue
        j = i + 1
        while ls[j] != '}':
            j += 1
        b = body(ls[i + 1:j])
        out.append(ls[i])
        if b:
            out += b[0]; changed += 1; sites += b[1]
        else:
            out += ls[i + 1:j]
        i = j
    if changed:
        k = next(n for n, x in enumerate(out) if x.startswith('#include'))
        if _PS_PORTABLE:
            while k < len(out) and out[k].startswith('#include'):
                k += 1
        text = '\n'.join(out[:k]) + ('\n' if k else '') + (PORTABLE if _PS_PORTABLE else INCLUDE) + '\n'.join(out[k:])
        (_PS_DST / p.name).write_text(text, errors='surrogateescape')
        return (1, changed, sites)
    return (0, 0, 0)


def main():
    global _PS_DST, _PS_BASE, _PS_PORTABLE
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import par
    ap = argparse.ArgumentParser(); ap.add_argument('src'); ap.add_argument('out'); ap.add_argument('--base')
    ap.add_argument('--portable', action='store_true')
    a = ap.parse_args()
    src, dst = Path(a.src), Path(a.out); dst.mkdir(parents=True, exist_ok=True)
    _PS_DST, _PS_BASE, _PS_PORTABLE = dst, a.base, a.portable
    res = par.par_map(_psfast_one, sorted(src.glob('*.c')))
    files = sum(x[0] for x in res); fns = sum(x[1] for x in res); sites = sum(x[2] for x in res)
    print(f'psfast: {files} files, {fns} functions, {sites} statements')


if __name__ == '__main__':
    main()
