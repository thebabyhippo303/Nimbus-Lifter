# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""cp-run: runs of lfs/stfs that copy single-precision words -> straight word copy.

Signature (C text of consecutive instruction items, any registers, any offsets, any order):
  lfs  fX, d(rA)   { u32 ea = A + (u32)(s32)(d); f64 value = CONV(READ(ctx, ea)); LV.. = value; }
  stfs fX, d(rB)   { u32 ea = B + (u32)(s32)(d); WRITE(ctx, ea, dolrecomp_f32_to_bits(SRC)); }
  or   rD, rS, rS  { D = S | S; }                       (register move; Matrix__Copy4x4 has one)
each optionally preceded by `if (!ppc_fp_available_inline(ctx, 0x..u)) ...;` (one line) and by labels whose
prologue is only `ctx->pc = ...;` / `ctx->downcount -= N;`. A run is accepted when it holds >= MIN_COPIES
stfs whose source register was loaded by an lfs earlier in the same run (a copy), starts with an lfs and
ends with a copy. CONV is sagas_f32_from_bits or dolrecomp_f32_from_bits, READ/WRITE the tree's mem_read32 /
cg_inl_read32 and mem_write32 / cg_inl_write32.

Transform: before the run's first instruction,
  { const u32 gco_b0 = <base0 at run entry> + (u32)(s32)(dmin0); ...
    if ((ctx->msr & 0x2000u) && gcopt_ram_span(gco_b0, span0) && ...) {
        u32 gco_w0 = READ(ctx, gco_b0 + 0u); WRITE(ctx, gco_bK + Du, gco_w0); ...   program order
        <the run's register moves, verbatim>; <the run's downcount statements, verbatim>;
        LV = CONV(gco_wLast); ...                       every lvalue the run's lfs wrote, final word
        ctx->pc = <the run's last pc store>;
        goto <label after the run>; } }
Exactness (see README "cp-run"): with MSR[FP] set every fp-available check of the run is a no-op (the inline
check returns true without side effects); with every access wholly inside main RAM through the 0x8/0xC
mirrors the header's mem_read32/mem_write32 take their plain RAM path (no hook, no exception, MSR unchanged),
so the run is straight-line code. The fast path makes the same READ/WRITE calls with the same addresses
(computed from the same register values: bases are resolved through the run's own moves) in the same order;
each stored value is dolrecomp_f32_to_bits(CONV(w)) == w for every 32-bit w (verified exhaustively for both
CONV, gcopt selftest `exhaustive`), so storing w is the same store. Final register values are the same
expressions the generated code assigns. Anything else (MSR[FP] clear, an address outside RAM) runs the
generated code from the first instruction, untouched.
"""
import re

from ..items import parse_body, join, Item
from ..tree import split_functions

NAME = 'cp-run'
MIN_COPIES = 4
MAX_SPAN = 4096

LVAL = r'(?:ctx->(?:gpr|fpr|ps1)\[\d+\]|[A-Za-z_]\w*)'
FPCHK_HEAD = re.compile(r'^    if \(!ppc_fp_available_inline\(ctx, 0x[0-9A-F]{8}u\)\) (.*)$')


def is_fpchk(line):
    """`if (!ppc_fp_available_inline(ctx, 0x..u)) return;` or `... { <balanced, one line> }`"""
    m = FPCHK_HEAD.match(line)
    if not m:
        return False
    rest = m.group(1)
    if rest == 'return;':
        return True
    if not (rest.startswith('{') and rest.endswith('}')):
        return False
    depth = 0
    for k, ch in enumerate(rest):
        depth += ch == '{'
        depth -= ch == '}'
        if depth == 0 and k != len(rest) - 1:
            return False
    return depth == 0
EA = re.compile(r'^        u32 ea = (%s) \+ \(u32\)\(s32\)\((-?\d+)\);$' % LVAL)
LOAD = re.compile(r'^        f64 value = (sagas_f32_from_bits|dolrecomp_f32_from_bits)\((mem_read32|cg_inl_read32)\(ctx, ea\)\);$')
ASSIGN = re.compile(r'^        (%s) = value;$' % LVAL)
STORE = re.compile(r'^        (mem_write32|cg_inl_write32)\(ctx, ea, dolrecomp_f32_to_bits\((%s)\)\);$' % LVAL)
MOVE = re.compile(r'^        (%s) = (%s) \| \2;$' % (LVAL, LVAL))
OR_OPS = re.compile(r'^r(\d+), r(\d+), r\2$')


def _core(it):
    """the item's statement lines without comment line, trailing blanks and /* ctx->pc */ markers"""
    body = [l for l in it.lines[1:] if l.strip() and l.strip() != '/* ctx->pc */']
    return body


def classify(it):
    """('lfs', base, off, conv, read, [lvalues]) | ('stfs', base, off, write, src) | ('mov', dst, src, stmt) | None"""
    if it.kind != 'insn':
        return None
    b = _core(it)
    if it.mn in ('lfs', 'stfs'):
        if b and is_fpchk(b[0]):
            b = b[1:]
        if len(b) < 4 or b[0] != '    {' or b[-1] != '    }':
            return None
        m = EA.match(b[1])
        if not m:
            return None
        base, off = m.group(1), int(m.group(2))
        if it.mn == 'lfs':
            ml = LOAD.match(b[2])
            if not ml:
                return None
            lvs = []
            for l in b[3:-1]:
                ma = ASSIGN.match(l)
                if not ma:
                    return None
                lvs.append(ma.group(1))
            if not lvs or base in lvs:
                return None
            return ('lfs', base, off, ml.group(1), ml.group(2), lvs)
        if len(b) != 4:
            return None
        ms = STORE.match(b[2])
        if not ms:
            return None
        return ('stfs', base, off, ms.group(1), ms.group(2))
    if it.mn == 'or' and OR_OPS.match(it.ops or ''):
        if len(b) == 3 and b[0] == '    {' and b[-1] == '    }':
            mm = MOVE.match(b[1])
            if mm:
                return ('mov', mm.group(1), mm.group(2), b[1].strip())
    return None


def _pcstores(it):
    return [l.strip() for l in it.lines if re.match(r'^    ctx->pc = 0x[0-9A-F]{8}u;$', l)]


def _dcstores(it):
    return [l.strip() for l in it.lines if re.match(r'^    ctx->downcount -= \d+;$', l)]


def find_runs(items):
    """[(i0, i1, ops)] item index ranges [i0, i1) of accepted runs, ops = classified insn items in order"""
    runs = []
    i = 0
    n = len(items)
    while i < n:
        c = classify(items[i])
        if not c or c[0] != 'lfs':
            i += 1
            continue
        # grow a candidate from items[i]
        j = i
        seq = []           # (item index, class)
        loaded = set()
        while j < n:
            it = items[j]
            if it.kind == 'label':
                if not it.pre_ok():
                    break
                seq.append((j, None))
                j += 1
                continue
            c = classify(it)
            if c is None:
                break
            if c[0] == 'stfs' and c[4] not in loaded:
                break
            if c[0] == 'lfs':
                loaded.update(c[5])
            if c[0] == 'mov' and c[1] in loaded:
                break
            seq.append((j, c))
            j += 1
        # trim to the last copy
        last = max((k for k, (_, c) in enumerate(seq) if c and c[0] == 'stfs'), default=-1)
        copies = sum(1 for _, c in seq[:last + 1] if c and c[0] == 'stfs')
        if last >= 0 and copies >= MIN_COPIES:
            runs.append((i, seq[last][0] + 1, seq[:last + 1]))
            i = seq[last][0] + 1
        else:
            i += 1
    return runs


def emit(items, i0, i1, seq, tag):
    """(fast-path lines, label after the run or None if one must be inserted, new label name)"""
    env = {}                # register variable -> its value at run entry (through the run's moves)
    groups = {}             # resolved base -> [min off, max off]
    ops = []
    words = {}              # fpr lvalue -> word temp
    finals = {}             # lvalue -> (conv, word temp)
    nw = 0
    stmts = []
    for j, c in seq:
        if c is None:
            continue
        if c[0] == 'mov':
            env[c[1]] = env.get(c[2], c[2])
            stmts.append(c[3])
            continue
        base = env.get(c[1], c[1])
        g = groups.setdefault(base, [c[2], c[2]])
        g[0] = min(g[0], c[2]); g[1] = max(g[1], c[2])
        if c[0] == 'lfs':
            w = 'gco_w%d' % nw; nw += 1
            ops.append(('r', c[4], base, c[2], w))
            for lv in c[5]:
                words[lv] = w
                finals[lv] = (c[3], w)
        else:
            ops.append(('w', c[3], base, c[2], words[c[4]]))
    for base, (lo, hi) in groups.items():
        if hi - lo + 4 > MAX_SPAN:
            return None
    gname = {b: 'gco_b%d' % k for k, b in enumerate(groups)}
    # The fast path is inserted right before the first instruction, so that item's preceding label prologue
    # has already run; the pc / downcount stores of every later label of the run are replayed.
    first_insn = next(j for j, c in seq if c is not None)
    dcs, pcs_after = [], []
    for j in range(first_insn, i1):
        dcs += _dcstores(items[j])
        pcs_after += _pcstores(items[j])
    ind = '    '
    decl = ' '.join('const u32 %s = %s + (u32)(s32)(%d);' % (gname[b], b, groups[b][0]) for b in groups)
    cond = ' && '.join(['(ctx->msr & 0x2000u)'] + ['gcopt_ram_span(%s, %du)' % (gname[b], groups[b][1] - groups[b][0] + 4) for b in groups])
    body = []
    for kind, fn, base, off, w in ops:
        a = '%s + %du' % (gname[base], off - groups[base][0])
        if kind == 'r':
            body.append('u32 %s = %s(ctx, %s);' % (w, fn, a))
        else:
            body.append('%s(ctx, %s, %s);' % (fn, a, w))
    body += stmts + dcs
    for lv, (conv, w) in finals.items():
        body.append('%s = %s(%s);' % (lv, conv, w))
    if pcs_after:
        body.append(pcs_after[-1])
    nxt = items[i1] if i1 < len(items) else None
    if nxt is not None and nxt.kind == 'label':
        target, new = nxt.label, None
    else:
        target = new = 'gcopt_cp_%s' % tag
    body.append('GCOPT_PROBE(); goto %s;' % target)
    copies = sum(1 for k in ops if k[0] == 'w')
    out = [ind + '/* gc-opt cp-run: %d lfs/stfs word copies -> straight copy (exact: gcopt_rt.h, gc-opt README cp-run) */' % copies,
           ind + '{ %s' % decl,
           ind + '  if (%s) {' % cond]
    out += [ind + '    ' + s for s in body]
    out += [ind + '  } }']
    return out, new, copies


def transform_text(text):
    """returns (new text, [site records]); no run -> same text"""
    lines = text.split('\n')
    recs = []
    for name, s, e in reversed(split_functions(text)):
        items = parse_body(lines[s + 1:e])
        runs = find_runs(items)
        ins = []
        frecs = []
        for i0, i1, seq in runs:
            first = next(j for j, c in seq if c is not None)
            it0 = items[first]
            lab = next((items[k].label for k in range(first - 1, -1, -1) if items[k].kind == 'label'), None)
            site = re.fullmatch(r'label_([0-9A-F]{8})_([0-9A-F]{8})', lab or '')
            rec = {'func': name, 'addr': '%08X' % it0.addr, 'inline_site': site.group(1) if site else None,
                   'inline_callee': site.group(2) if site else None,
                   'insns': sum(1 for _, c in seq if c),
                   'regs': sorted({c[1] for _, c in seq if c and c[0] in ('lfs', 'stfs')})}
            # already fast-pathed (a hand fast path such as sagas_cp44, or an earlier gc-opt pass): leave it
            prev = '\n'.join('\n'.join(items[k].lines) for k in range(max(0, i0 - 1), first))
            if 'sagas_cp44(' in prev or 'gc-opt cp-run' in prev:
                rec.update(status='skipped', why='already has a fast path')
                frecs.append(rec)
                continue
            r = emit(items, i0, i1, seq, '%s_%08X' % (name[5:13], it0.addr) if site is None else '%s_%08X' % (site.group(1), it0.addr))
            if r is None:
                rec.update(status='skipped', why='address span > %d bytes' % MAX_SPAN)
                frecs.append(rec)
                continue
            fast, newlabel, copies = r
            rec.update(status='applied', copies=copies)
            frecs.append(rec)
            ins.append((first, fast, i1, newlabel))
        recs = frecs + recs
        if not ins:
            continue
        out = list(items)
        for first, fast, i1, newlabel in sorted(ins, key=lambda x: -x[0]):
            if newlabel:
                out.insert(i1, Item('other', ['%s: ;' % newlabel]))
            out.insert(first, Item('other', fast))
        lines[s + 1:e] = join(out)
    return '\n'.join(lines), recs
