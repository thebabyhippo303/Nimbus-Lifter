#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""vu1aot.py (Nimbus 1.8, ORCH "VU1 AOT"): VU1 micro programs -> C against runtime/nimbus-ps2-hle/src/ps2_vu1_model.h.

Input: a NIMBUS_PS2_VU1_AOT_DUMP directory (programs.txt lines "<key> <start pc hex>", <key>.imem = the 16 KB micro memory before
that run). For every (imem, start) the statically reachable pairs are walked (fallthrough, constant branch targets, the delay slot,
the E-bit pair); programs with the same reachable (pc, word) set are one program. Each pair becomes the host's own always-inline
handler (fu_* / fl_* of ps2_vu1_model.h) applied to a `static const FPair` whose fields this script fills exactly as fdecode()
does (the generated selfcheck() re-decodes every pair at load and the host refuses the AOT on any mismatch), preceded by the
fast path's tag check: the 64-bit word in micro memory must still equal the compiled one, else the program returns to the host's
fast path at that pair with the loop state (NimbusPs2Vu1AotBail). Control flow mirrors vu1_run_fast_from() pair by pair: branch
delay slot inlined on the taken path, E bit = one more pair then vu1_finish(); shapes deeper than AOT_DEPTH pending states, or
a dynamic (JR/JALR) target outside the program, bail to the fast path. Output: vu1_aot.c in the lift directory (+ MANIFEST.txt
line), game-derived, built into the core by build_lifted.sh.

usage: vu1aot.py --dump DIR --out LIFTDIR [--model-id ID]
"""
import argparse, hashlib, os, sys

VERSION = "1"
AOT_DEPTH = 4

# ---- decoders: exact mirrors of fdecode_upper / fdecode_lower / fdecode (ps2_vu1_model.h); selfcheck() proves them at load ----
FMAC = {0: 'add', 1: 'sub', 2: 'madd', 3: 'msub', 6: 'mul'}
UP_FCT = {0x1C: 'mul_q', 0x1D: 'max_i', 0x1F: 'min_i', 0x1E: 'mul_i', 0x20: 'add_q', 0x21: 'madd_q', 0x22: 'add_i', 0x23: 'madd_i',
          0x24: 'sub_q', 0x25: 'msub_q', 0x26: 'sub_i', 0x27: 'msub_i', 0x28: 'add_v', 0x29: 'madd_v', 0x2A: 'mul_v', 0x2B: 'max_v',
          0x2F: 'min_v', 0x2C: 'sub_v', 0x2D: 'msub_v', 0x2E: 'opmsub'}
UP_OP2 = {0x10: 'itof0', 0x11: 'itof4', 0x12: 'itof12', 0x13: 'itof15', 0x14: 'ftoi0', 0x15: 'ftoi4', 0x16: 'ftoi12', 0x17: 'ftoi15',
          0x1C: 'mula_q', 0x1E: 'mula_i', 0x20: 'adda_q', 0x21: 'madda_q', 0x22: 'adda_i', 0x23: 'madda_i', 0x24: 'suba_q',
          0x25: 'msuba_q', 0x26: 'suba_i', 0x27: 'msuba_i', 0x1D: 'abs', 0x1F: 'clipw', 0x28: 'adda_v', 0x29: 'madda_v',
          0x2A: 'mula_v', 0x2C: 'suba_v', 0x2D: 'msuba_v', 0x2E: 'opmula', 0x2F: 'nop'}


def dec_upper(uw):
    fct, bc = uw & 0x3F, uw & 3
    if fct < 0x3C:
        if fct < 0x1C:
            g = fct >> 2
            if g == 4: return 'max_bc'
            if g == 5: return 'min_bc'
            op = FMAC.get(g)
            return (op + '_bc') if op else 'generic'
        return UP_FCT.get(fct, 'generic')
    op2 = ((uw >> 4) & 0x7C) | bc
    if op2 < 0x10 or 0x18 <= op2 < 0x1C:
        op = 'add' if op2 < 4 else 'sub' if op2 < 8 else 'madd' if op2 < 0xC else 'msub' if op2 < 0x10 else 'mul'
        return op + 'a_bc'
    return UP_OP2.get(op2, 'generic')


LO_OP = {0x00: 'lq', 0x01: 'sq', 0x04: 'ilw', 0x05: 'isw', 0x08: 'iaddiu', 0x09: 'isubiu', 0x12: 'fcand', 0x20: 'b', 0x21: 'bal',
         0x24: 'jr', 0x25: 'jalr', 0x28: 'ibeq', 0x29: 'ibne', 0x2C: 'ibltz', 0x2D: 'ibgtz', 0x2E: 'iblez', 0x2F: 'ibgez'}
LO_F = {0x30: 'iadd', 0x31: 'isub', 0x32: 'iaddi', 0x34: 'iand', 0x35: 'ior'}
LO_OP2 = {0x31: 'mr32', 0x34: 'lqi', 0x35: 'sqi', 0x3B: 'waitq', 0x3C: 'mtir', 0x3D: 'mfir', 0x68: 'xtop', 0x69: 'xitop', 0x6C: 'xgkick',
          0x36: 'lqd', 0x37: 'sqd', 0x38: 'div', 0x39: 'sqrt', 0x3A: 'rsqrt', 0x64: 'mfp', 0x7B: 'waitp'}
BRANCHES = {'b', 'bal', 'jr', 'jalr', 'ibeq', 'ibne', 'ibltz', 'ibgtz', 'iblez', 'ibgez'}
DYNAMIC = {'jr', 'jalr'}


def dec_lower(lo):
    op = lo >> 25
    if op in LO_OP: return LO_OP[op]
    if op != 0x40: return 'generic'
    f = lo & 0x3F
    if f in LO_F: return LO_F[f]
    if f < 0x3C: return 'generic'
    op2 = ((lo >> 4) & 0x7C) | (lo & 3)
    if op2 == 0x30:
        it, is_ = (lo >> 16) & 31, (lo >> 11) & 31
        return 'nop' if (it == 0 and is_ == 0) else 'move'
    return LO_OP2.get(op2, 'generic')


class Pair:
    __slots__ = ('pc', 'raw', 'lo', 'hi', 'uw', 'uop', 'lop', 'ebit', 'fields', 'tgt', 'var_branch')

    def __init__(self, pc, raw):
        self.pc, self.raw = pc, raw
        lo, hi = raw & 0xFFFFFFFF, raw >> 32
        self.lo, self.hi = lo, hi
        uw = hi & 0x07FFFFFF
        self.uw = uw
        f = {'dest': (uw >> 21) & 0xF, 'bc': uw & 3, 'ft': (uw >> 16) & 31, 'fs': (uw >> 11) & 31, 'fd': (uw >> 6) & 31,
             'ldest': 0, 'it': 0, 'is': 0, 'id': 0, 'fsf': 0, 'ftf': 0, 'imm': 0, 'tgt': 0}
        up = dec_upper(uw)
        if up == 'nop' and f['fs'] == 0 and f['ft'] == 0: up = 'nop0'
        self.uop = up
        self.ebit = 1 if hi & 0x40000000 else 0
        if hi & 0x80000000:
            self.lop = 'loi'
        else:
            op = lo >> 25
            f['ldest'] = (lo >> 21) & 0xF; f['it'] = (lo >> 16) & 31; f['is'] = (lo >> 11) & 31; f['id'] = (lo >> 6) & 31
            f['fsf'] = (lo >> 21) & 3; f['ftf'] = (lo >> 23) & 3
            imm11 = lo & 0x7FF
            if imm11 & 0x400: imm11 -= 0x800
            f['tgt'] = (pc + 1 + imm11) & 0x7FF
            if op in (0x08, 0x09): f['imm'] = ((lo >> 10) & 0x7800) | (lo & 0x7FF)
            elif op == 0x12: f['imm'] = lo & 0xFFFFFF
            elif op == 0x40 and (lo & 0x3F) == 0x32: f['imm'] = f['id'] - 32 if f['id'] & 16 else f['id']
            else: f['imm'] = imm11
            self.lop = dec_lower(lo)
        self.fields = f
        self.tgt = f['tgt']
        self.var_branch = False   # B/BAL whose immediate the game patches per upload: target computed at run time

    @property
    def is_branch(self): return self.lop in BRANCHES

    @property
    def is_dynamic(self): return self.lop in DYNAMIC or self.var_branch

    def initializer(self):
        f = self.fields
        return ('{ .raw = 0x%016xull, .imm = %d, .tgt = %d, .uop = FU_%s, .lop = FL_%s, .fs = %d, .ft = %d, .fd = %d, .dest = %d, .bc = %d, '
                '.it = %d, .is = %d, .id = %d, .ldest = %d, .fsf = %d, .ftf = %d, .ebit = %d, .valid = 1 }'
                % (self.raw, f['imm'], f['tgt'], self.uop, self.lop, f['fs'], f['ft'], f['fd'], f['dest'], f['bc'], f['it'], f['is'],
                   f['id'], f['ldest'], f['fsf'], f['ftf'], self.ebit))


def word(imem, pc):
    pc &= 0x7FF
    return int.from_bytes(imem[8 * pc:8 * pc + 8], 'little')


UNCOND = {'b', 'bal', 'jr', 'jalr'}


def reachable(imem, start):
    """statically reachable pcs from start: fallthrough, constant branch targets, delay slots, the pair after an E bit.
    Work items are (pc, slot_of): slot_of = the pair whose delay slot this is (None otherwise); after the delay slot of an
    unconditional branch or of an E bit nothing falls through."""
    seen, work = {}, [(start & 0x7FF, None)]
    while work:
        pc, slot_of = work.pop()
        if pc in seen: continue
        p = Pair(pc, word(imem, pc)); seen[pc] = p
        nxt = (pc + 1) & 0x7FF
        if p.is_branch and not p.is_dynamic: work.append((p.tgt, None))
        if p.lop in ('bal', 'jalr'): work.append(((pc + 2) & 0x7FF, None))   # the return point of a call
        if slot_of is not None and (slot_of.ebit or slot_of.lop in UNCOND): continue
        if p.is_branch or p.ebit: work.append((nxt, p))
        else: work.append((nxt, None))
        if len(seen) > 2048: break
    return seen


class Emitter:
    def __init__(self, prog, pairs, fn):
        self.prog, self.pairs, self.fn = prog, pairs, fn
        self.out = []
        self.labels_done, self.todo = set(), []

    def pair_ref(self, p): return 'e_%s_%03x' % (self.fn, p.pc)

    @staticmethod
    def cval(x): return ('0x%03x' % (x & 0x7FF)) if isinstance(x, int) else x

    def bail(self, pc, bp, btgt, ep):
        return ('{ bail->pc = %s; bail->branch_pending = %d; bail->branch_tgt = %s; bail->ebit_pending = %d; AOT_RET(2); }'
                % (self.cval(pc), bp, self.cval(btgt), ep))

    def body(self, p, bp, btgt, ep, ind):
        """the fast path's per-pair work for p; first the tag check (a bail there = nothing of p executed)."""
        e = self.pair_ref(p); o = []
        if p.var_branch:
            o.append('%smemcpy(&raw, I + 8 * 0x%03x, 8); if (__builtin_expect((raw & ~0x7FFull) != 0x%016xull, 0)) %s' % (ind, p.pc, p.raw & ~0x7FF, self.bail(p.pc, bp, btgt, ep)))
        else:
            o.append('%smemcpy(&raw, I + 8 * 0x%03x, 8); if (__builtin_expect(raw != 0x%016xull, 0)) %s' % (ind, p.pc, p.raw, self.bail(p.pc, bp, btgt, ep)))
        o.append('%sv->insns++; if (ps2_vu1_eager) flags_retire(v); p_sync(v); q_sync(v);' % ind)
        o.append('%sif (!fu_%s(v, &%s, &uo)) { ps2_trap(m, NIMBUS_PS2_TRAP_VU, 0x%03x * 8, 0x%08xu, "VU1 upper op not modelled"); AOT_RET(1); }' % (ind, p.uop, e, p.pc, p.hi))
        if p.var_branch:
            # fl_b / fl_bal with the immediate read from micro memory (same statement order as the handlers)
            if p.lop == 'bal': o.append('%sset_vi(v, %d, 0x%03x + 2);' % (ind, p.fields['it'], p.pc))
            o.append('%s{ int32_t imm11 = (int32_t)(raw & 0x7FF); if (imm11 & 0x400) imm11 -= 0x800; tgt = (0x%03x + 1 + (uint32_t)imm11) & 0x7FF; } took = 1; wr_vf = 0;' % (ind, p.pc))
        elif p.lop != 'nop':
            o.append('%stook = fl_%s(m, v, &%s, 0x%03x, &tgt, &wr_vf, &wr_val);' % (ind, p.lop, e, p.pc))
            o.append('%sif (took < 0) { ps2_trap(m, NIMBUS_PS2_TRAP_VU, 0x%03x * 8, 0x%08xu, "VU1 lower op not modelled"); AOT_RET(1); }' % (ind, p.pc, p.lo))
            o.append('%sif (wr_vf) v->r.vf[wr_vf] = wr_val;' % ind)
        o.append('%sif (uo.kind == 1 && uo.reg) { v->r.vf[uo.reg] = uo.val; v->vf_ready[uo.reg] = v->cycle + 4; } else if (uo.kind == 2) v->r.acc = uo.val;' % ind)
        o.append('%sv->cycle++;' % ind)
        return o

    def goto_label(self, pc):
        pc &= 0x7FF
        if pc not in self.pairs: return None
        if pc not in self.labels_done: self.todo.append(pc)
        return 'goto L_%03x;' % pc

    def emit_from(self, pc, bp, btgt, ep, depth, ind):
        """code for the pair at pc in loop state (bp, btgt, ep) and what follows until a label, a finish or a bail.
        pc: int, or 'ptgt' (dynamic: only a bail is possible). btgt: int or 'tgt' (just produced by a JR/JALR handler)."""
        o = self.out
        if btgt == 'tgt':
            o.append('%sptgt = tgt;' % ind); btgt = 'ptgt'     # the next handler may overwrite tgt
        if not isinstance(pc, int):
            o.append(ind + self.bail(pc, bp, btgt, ep)); return
        pc &= 0x7FF
        p = self.pairs.get(pc)
        if p is None or depth > AOT_DEPTH:
            o.append(ind + self.bail(pc, bp, btgt, ep)); return
        if bp == 0 and ep == 0 and depth > 0:
            o.append(ind + self.goto_label(pc)); return            # plain state: shared code at its label
        o.extend(self.body(p, bp, btgt, ep, ind))
        nxt = (pc + 1) & 0x7FF
        # the loop after a pair: next = bp ? btgt : pc+1 (pending cleared); took -> pending(tgt); ep -> finish at next; p.ebit -> ep
        if ep:
            o.append('%sv->pc = %s; vu1_finish(v); AOT_RET(0);' % (ind, self.cval(btgt) if bp else self.cval(nxt)))
            return
        if p.is_branch:
            ntgt = 'tgt' if p.is_dynamic else p.tgt
            if p.lop in UNCOND:   # always taken: no fallthrough code
                self.emit_from(btgt if bp else nxt, 1, ntgt, p.ebit, depth + 1, ind); return
            o.append('%sif (took) {' % ind)
            self.emit_from(btgt if bp else nxt, 1, ntgt, p.ebit, depth + 1, ind + '  ')
            o.append('%s}' % ind)
        if bp and not isinstance(btgt, int):
            o.append('%sswitch (%s) {' % (ind, btgt))
            for t in sorted(self.pairs):
                o.append('%s  case 0x%03x: %s' % (ind, t, self.goto_label(t) if not p.ebit else self.bail(t, 0, 0, 1)))
            o.append('%s  default: %s' % (ind, self.bail(btgt, 0, 0, p.ebit)))
            o.append('%s}' % ind)
            return
        after = btgt if bp else nxt
        if p.ebit:
            self.emit_from(after, 0, 0, 1, depth + 1, ind)
        else:
            g = self.goto_label(after)
            o.append(ind + (g if g else self.bail(after, 0, 0, 0)))

    def emit(self, entries):
        o = self.out
        o.append('static int %s(Ps2Machine* m, Vu1* v, const uint8_t* I, uint32_t pc0, NimbusPs2Vu1AotBail* bail) {' % self.fn)
        o.append('  uint64_t raw; UpperOut uo; int took = 0, wr_vf = 0; uint32_t tgt = 0, ptgt = 0; NimbusPs2Reg128 wr_val;')
        o.append('  (void)took; (void)tgt; (void)ptgt; (void)wr_val;')
        o.append('  AOT_ENTER();')
        o.append('  switch (pc0) {')
        for e in sorted(entries): o.append('    case 0x%03x: goto L_%03x;' % (e, e))
        o.append('    default: %s' % self.bail('pc0', 0, 0, 0))
        o.append('  }')
        self.todo = sorted(entries)
        while self.todo:
            pc = self.todo.pop(0)
            if pc in self.labels_done: continue
            self.labels_done.add(pc)
            o.append('L_%03x:' % pc)
            self.emit_from(pc, 0, 0, 0, 0, '  ')
        o.append('}')
        return o


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dump', required=True)
    ap.add_argument('--out', required=True, help='lift directory (vu1_aot.c + MANIFEST.txt line)')
    ap.add_argument('--model-id', default='')
    ap.add_argument('--local-state', type=int, default=1, help='1: each program runs on a local copy of the Vu1 state (written back on every exit) so the compiler can keep registers; 0: through the pointer')
    a = ap.parse_args()
    lines = [l.split() for l in open(os.path.join(a.dump, 'programs.txt')) if l.strip()]
    inputs = sorted(set((k, int(s, 16)) for k, s in lines))
    progs = []   # [pairs, set(entries), keys]
    insha = hashlib.sha256()
    for key, start in inputs:
        imem = open(os.path.join(a.dump, key + '.imem'), 'rb').read()
        insha.update(imem); insha.update(('%03x' % start).encode())
        progs.append([reachable(imem, start), {start}, [key]])
    # merge upload variants: the game patches the immediates of B/BAL pairs (a trampoline at the entry picks the subroutine);
    # two programs whose common pairs agree except for such immediates become one, with those pairs dispatching at run time
    def patched_pair(x, y): return x.lop in ('b', 'bal') and y.lop in ('b', 'bal') and x.hi == y.hi and (x.lo & ~0x7FF) == (y.lo & ~0x7FF)
    merged = True
    while merged:
        merged = False
        for i in range(len(progs)):
            for j in range(i + 1, len(progs)):
                A, B = progs[i][0], progs[j][0]
                common = set(A) & set(B)
                if not common: continue
                if all(A[pc].raw == B[pc].raw or patched_pair(A[pc], B[pc]) for pc in common):
                    for pc in common:
                        if A[pc].raw != B[pc].raw: A[pc].var_branch = True
                    for pc, p in B.items():
                        if pc not in A: A[pc] = p
                        elif p.var_branch: A[pc].var_branch = True
                    progs[i][1] |= progs[j][1]; progs[i][2] += progs[j][2]
                    del progs[j]; merged = True; break
            if merged: break
    programs = {}
    for pairs, entries, keys in progs:
        h = hashlib.sha256(b''.join(b'%03x:%016x;' % (pc, p.raw & (~0x7FF if p.var_branch else ~0)) for pc, p in sorted(pairs.items()))).hexdigest()[:12]
        programs[h] = (pairs, entries, keys)
    out = []
    out.append('// Generated by MASTER-TOOL-MIRROR/tools/ps2recomp/vu1aot.py %s from %d dumped runs: %d VU1 programs, game-derived (SLUS-21842). Do not edit.' % (VERSION, len(inputs), len(programs)))
    out.append('#include "ps2_vu1_model.h"')
    out.append('#include "nimbus_ps2_vu1_aot.h"')
    out.append('#pragma GCC diagnostic push')
    out.append('#pragma GCC diagnostic ignored "-Wpsabi"')
    out.append('#pragma GCC diagnostic ignored "-Wunused-label"')
    if a.local_state:
        out.append('/* each program works on a local copy of the host Vu1 (no aliasing with VU1 data memory stores: the compiler keeps registers); every exit writes it back */')
        out.append('#define AOT_ENTER() Vu1 L; memcpy(&L, v, sizeof L); Vu1* const v0 = v; v = &L')
        out.append('#define AOT_RET(x) do { memcpy(v0, v, sizeof *v); return (x); } while (0)')
    else:
        out.append('#define AOT_ENTER() (void)0')
        out.append('#define AOT_RET(x) return (x)')
    npairs = 0
    fns = []
    checks = []
    for h, (pairs, entries, keys) in sorted(programs.items()):
        fn = 'vu1p_%s' % h
        fns.append((fn, pairs, entries))
        out.append('/* program %s: %d pairs, entries %s, dumps %s */' % (h, len(pairs), ' '.join('%03x' % e for e in sorted(entries)), ' '.join(keys)))
        for pc, p in sorted(pairs.items()):
            out.append('static const FPair e_%s_%03x = %s;' % (fn, pc, p.initializer()))
            checks.append((fn, pc, p.raw)); npairs += 1
        em = Emitter(h, pairs, fn)
        out.extend(em.emit(entries))
    # dispatcher: by entry pc, then the entry's own word
    out.append('static int aot_run(void* mv, void* vv, uint32_t pc, NimbusPs2Vu1AotBail* bail) {')
    out.append('  Ps2Machine* m = (Ps2Machine*)mv; Vu1* v = (Vu1*)vv; const uint8_t* I = imem(m); uint64_t w0; memcpy(&w0, I + 8 * (pc & 0x7FF), 8);')
    out.append('#define AOT_W(P) (memcpy(&w, I + 8 * (P), 8), w)')
    out.append('  uint64_t w; (void)w;')
    out.append('  switch (pc & 0x7FF) {')
    # candidates at one entry usually share a prologue (the game swaps subroutines behind it): pick by the words where the
    # candidates differ (masked for patched branches), not by the entry word alone
    def mword(p): return p.raw & (~0x7FF if p.var_branch else ~0)
    by_pc = {}
    for fn, pairs, entries in fns:
        for e in entries: by_pc.setdefault(e, []).append((pairs, fn))
    for e in sorted(by_pc):
        cands = by_pc[e]
        out.append('    case 0x%03x:' % e)
        for pairs, fn in cands:
            distinct = []
            for pc in sorted(pairs):
                others = [op for op, ofn in cands if ofn != fn and pc in op]
                if any(mword(op[pc]) != mword(pairs[pc]) or (op[pc].var_branch != pairs[pc].var_branch) for op in others):
                    distinct.append(pc)
            distinct = distinct[:8]
            conds = ['AOT_W(0x%03x)%s == 0x%016xull' % (pc, ' & ~0x7FFull' if pairs[pc].var_branch else '', mword(pairs[pc])) for pc in distinct]
            if e not in distinct: conds.insert(0, 'w0%s == 0x%016xull' % (' & ~0x7FFull' if pairs[e].var_branch else '', mword(pairs[e])))
            out.append('      if (%s) return %s(m, v, I, 0x%03x, bail);' % (' && '.join(conds), fn, e))
        out.append('      break;')
    out.append('    default: break;')
    out.append('  }')
    out.append('  (void)v; return 3;')
    out.append('}')
    out.append('static const struct { uint32_t pc; uint64_t raw; const FPair* e; } k_check[] = {')
    for fn, pc, raw in checks: out.append('  { 0x%03x, 0x%016xull, &e_%s_%03x },' % (pc, raw, fn, pc))
    out.append('};')
    out.append('static uint32_t aot_selfcheck(void) {')
    out.append('  uint32_t bad = 0; FPair d;')
    out.append('  for (size_t i = 0; i < sizeof k_check / sizeof k_check[0]; i++) { fdecode(&d, k_check[i].pc, k_check[i].raw); if (memcmp(&d, k_check[i].e, sizeof d)) bad++; }')
    out.append('  return bad;')
    out.append('}')
    out.append('static const NimbusPs2Vu1AotTable k_table = { NIMBUS_PS2_VU1_AOT_ABI, %d, %d, 0, NIMBUS_PS2_VU1_MODEL_ID, "vu1aot.py %s %s", aot_run, aot_selfcheck };'
               % (len(programs), npairs, VERSION, insha.hexdigest()[:16]))
    out.append('const NimbusPs2Vu1AotTable* nimbus_ps2_vu1_aot(void) { return &k_table; }')
    out.append('#pragma GCC diagnostic pop')
    os.makedirs(a.out, exist_ok=True)
    with open(os.path.join(a.out, 'vu1_aot.c'), 'w') as fh: fh.write('\n'.join(out) + '\n')
    man = os.path.join(a.out, 'MANIFEST.txt')
    names = [l.strip() for l in open(man)] if os.path.exists(man) else []
    if 'vu1_aot.c' not in names:
        with open(man, 'a') as fh: fh.write('vu1_aot.c\n')
    print('vu1aot.py: %d dumped runs -> %d programs, %d pairs -> %s' % (len(inputs), len(programs), npairs, os.path.join(a.out, 'vu1_aot.c')))
    for h, (pairs, entries, keys) in sorted(programs.items(), key=lambda kv: -len(kv[1][0])):
        nv = sum(1 for p in pairs.values() if p.var_branch)
        print('  %s %4d pairs (%d patched branches) entries %s <- %d uploads' % (h, len(pairs), nv, ' '.join('%03x' % e for e in sorted(entries)), len(keys)))


if __name__ == '__main__':
    main()
