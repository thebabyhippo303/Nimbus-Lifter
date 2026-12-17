#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""vu1native.py (Nimbus 1.8, ORCH; owner 2026-11-08 01:4x: "no interpreter / FIFO / delayed clocks - hardcoded"):
VU1 micro programs -> straight-line native SIMD C (runtime/nimbus-ps2-hle/src/ps2_vu1_native.h), built into the lifted core.

Input: a NIMBUS_PS2_VU1_AOT_DUMP directory (see vu1aot.py: programs.txt + <key>.imem). Programs are the statically reachable
pairs from each dumped entry; upload variants that differ only in patched B/BAL immediates are merged (run-time target).
Every pair becomes plain C: the register file is in locals for the run (persisted in the host's NimbusPs2VuRegs between runs,
MSCNT continues at the saved pc), upper/lower pair semantics are kept (both read the pre-pair state, lower commits first,
upper wins), float math is float32 vector arithmetic with the VU's saturation; the FDIV/EFU latencies and the 4-pair flag
latency are resolved HERE by program position (a Q/P reader sees the result of a DIV/EFU issued at least <latency> pairs
earlier or after WAITQ/WAITP, including an upper-slot reader paired with that wait; a flag reader sees the newest flag producer at least 4 pairs earlier), so there is no cycle
counter at run time. Branches are gotos (delay slot inlined on the taken path), E bit ends the run after one more pair,
JR/JALR dispatch over the program's labels, XGKICK calls the GS, XTOP/XITOP ask the VIF. A program the dump did not cover is
a loud trap at run time (no fallback path).

usage: vu1native.py --dump DIR --out LIFTDIR [--fast DIR]

2.1 (NATIVE-VU1, Budokai Tenkaichi 3 only): --fast DIR is an opt-in. Without it the output is byte for byte what this tool wrote before. With it, the programs whose
imem key has a file DIR/<key>.imem (the nine real BT3 programs; the filler programs that only satisfy the core gate keep the reference form) are written in the fast
form of games/SLUS21678/natives/vu1/vu1_fast.h (lazy MAC / STATUS, vector FTOI / ITOF / CLIPW, trimmed register load / store, one function per sticky-flag form behind
a wrapper) and the dispatcher compares ranges of micro memory with an early exit instead of counting pairs. Same results bit for bit (MASTER-TOOL-MIRROR/tools/ps2hy and the
difference tests of games/SLUS21678/natives/vu1/tests); see NATIVE-VU1-LOG.md.
"""
import shutil, re
import argparse, glob, hashlib, os, sys
sys.setrecursionlimit(20000)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vu1aot
from vu1aot import Pair, reachable, UNCOND

VERSION = "1"
CARRY_COPIES = 6   # --carry: at most this many state-specialised copies of one label's code
CARRY = False   # 2.2 --carry (opt-in): a label whose incoming edges all have the same in-flight state (pending Q/P/flags, interlocks) keeps it instead of committing it
OWN = False   # 2.2 --own-entries (opt-in): every start is its own program; a JR leaves the program (return 4) and the dispatcher re-enters at the target's own program
EFU_ZERO = False   # 2.2 --efu-zero (opt-in): ERSADD / ERLENG / ERSQRT / ERCPR of zero give 0, as ps2_vu1_model.h (the exact model) does; default: 1/x (+inf)
DEPTH = 4
Q_LAT = {'div': 7, 'sqrt': 7, 'rsqrt': 13}
EFU_LAT = {0x70: 11, 0x71: 18, 0x72: 18, 0x73: 24, 0x74: 54, 0x75: 54, 0x76: 12, 0x78: 12, 0x79: 18, 0x7A: 12, 0x7C: 29, 0x7D: 54, 0x7E: 44}
FLAG_READERS = {0x10, 0x11, 0x12, 0x13, 0x1C, 0x14, 0x15, 0x16, 0x17, 0x18, 0x1A, 0x1B}   # lower op (lo >> 25)
FMAC_UPS = {'add': '+', 'sub': '-', 'mul': '*'}
# --fast (BT3 opt-in): lower ops that READ the MAC or STATUS flag registers (FSEQ FSSET FSAND FSOR / FMEQ FMAND FMOR); a program with one keeps the reference form
MACSTATUS_READERS = {0x14, 0x15, 0x16, 0x17, 0x18, 0x1A, 0x1B}
ACC_WRITER_BASES = ('adda', 'suba', 'mula', 'madda', 'msuba')   # upper ops that write ACC (all four lanes when dest is 15)
ACC_READER_BASES = ('madd', 'msub', 'madda', 'msuba')           # upper ops that read ACC and add / subtract a product to it


def upper_base(u): return u[:-3] if u.endswith('_bc') else u[:-2] if u.endswith(('_q', '_i', '_v')) else u


def sx(x): return ', '.join(x)


class Gen:
    def __init__(self, fn, pairs, needflags, entries, fast=None):
        # fast: None = the reference output (the default, byte for byte as before). 'x' = fast helpers and trimmed register load / store, program has no flag reader.
        # 'o' / 'f' = additionally the lazy MAC / STATUS forms O and F of games/SLUS21678/natives/vu1/vu1_fast.h
        self.fn, self.pairs, self.needflags = fn, pairs, needflags
        self.fast = fast; self.lazy = fast in ('o', 'f'); self.pre = 'vl_' if fast else 'vn_'
        self.out = []; self.labels_done = set(); self.todo = []; self.uid = 0
        self.variants = {}; self.vtodo = []; self.carry_commits = 0   # --carry: label -> in-flight states with their own code copy; copies still to emit
        self.cover = self.compute_cover() if fast == 'o' else set()
        # straight-line code is emitted inline; only control-flow targets are labels (so the static cycle/flag/Q/P resolution
        # spans whole basic blocks the way the hardware pipeline does)
        self.labels = set(e & 0x7FF for e in entries)
        for pc, q in pairs.items():
            if q.is_branch and not q.is_dynamic and not q.var_branch: self.labels.add(q.tgt)
            if q.lop in ('bal', 'jalr'): self.labels.add((pc + 2) & 0x7FF)
            if q.var_branch: self.labels |= set(pairs)   # patched target: any pair may be the target (resolved at run time)
        self.labels &= set(pairs)
        self.reset_seg()

    def compute_cover(self):
        """fast form O: pcs of FMAC pairs whose O (Inf / NaN) flag bit is implied by a later pair's (see VL_OP_L in vu1_fast.h). The pair writes ACC on all four lanes and is
        not a branch, not the delay slot of one and not the pair after an E bit. Walking forward through the pairs that are certain to execute next (address order; a branch
        pair is followed by its delay slot, an E-bit pair by one more pair, and then the walk ends), the first pair that touches ACC must READ it (madd / msub families,
        which also covers madda / msuba) with dest xyzw: lane k of its result is acc[k] +- a product, which is Inf / NaN whenever acc[k] is. A pair that writes ACC without
        reading it, an outer-product form or a partial-dest reader ends the walk with no cover."""
        cov = set(); NOUP = ('nop', 'nop0', 'generic')
        for pc, p in self.pairs.items():
            u = p.uop
            if u in NOUP or u in ('opmula', 'opmsub') or p.fields['dest'] != 15 or p.is_branch: continue
            if upper_base(u) not in ACC_WRITER_BASES: continue
            prev = self.pairs.get((pc - 1) & 0x7FF)
            if prev is not None and (prev.is_branch or prev.ebit): continue
            remaining = 1 if p.ebit else 12      # pairs certain to execute after this one
            q_pc = pc
            while remaining > 0:
                q_pc = (q_pc + 1) & 0x7FF; q = self.pairs.get(q_pc)
                if q is None: break
                qu = q.uop
                if qu in ('opmula', 'opmsub'): break
                if qu not in NOUP:
                    b = upper_base(qu)
                    if b in ACC_READER_BASES:
                        if q.fields['dest'] == 15: cov.add(pc)
                        break
                    if b in ACC_WRITER_BASES: break
                remaining -= 1
                if q.is_branch or q.ebit: remaining = min(remaining, 1)
        return cov

    def lazy_op(self, p):
        if self.fast == 'f': return 'VL_OP_F'
        return 'VL_OP_L' if p.pc in self.cover else 'VL_OP_O'

    def reset_seg(self):
        self.idx = 0                 # pair position within the straight-line segment
        self.cyc = 0                 # static cycle count within the segment (pairs + interlock stalls, as the hardware/model counts them)
        self.ready = {}              # vf register -> cycle its last upper write becomes readable (write cycle + 4)
        self.qpend = None            # (var, ready cycle)
        self.ppend = None
        self.fpend = []              # [(visible cycle, mac var, status var, clip var)] flag snapshots not yet visible

    def seg_state(self): return (self.idx, self.cyc, dict(self.ready), self.qpend, self.ppend, list(self.fpend))
    def seg_restore(self, st): self.idx, self.cyc, self.ready, self.qpend, self.ppend, self.fpend = st[0], st[1], dict(st[2]), st[3], st[4], list(st[5])

    def need(self, *regs):
        """the interlock: reading a register still in flight advances the cycle (static)"""
        for r in regs:
            if r and r in self.ready and self.ready[r] > self.cyc: self.cyc = self.ready[r]

    def reads_of(self, p):
        """vf registers the pair reads through the interlock (upper: fs, ft for every op but nop0/generic; lower: the model's need_vf calls)"""
        f = p.fields; u = p.uop; l = p.lop; up = []; lo = []
        if u not in ('nop0', 'generic'): up = [f['fs'], f['ft']]
        if l in ('sq', 'sqi', 'sqd', 'move', 'mr32', 'mtir'): lo = [f['is']]
        elif l in ('div', 'sqrt', 'rsqrt'): lo = [f['is'], f['it']]
        elif l == 'generic' and (p.lo >> 25) == 0x40 and (((p.lo >> 4) & 0x7C) | (p.lo & 3)) in EFU_LAT and (p.lo & 0x3F) >= 0x3C: lo = [f['is']]
        return up, lo

    def nid(self): self.uid += 1; return self.uid

    def trap(self, pc, word, what, ind):
        return '%sps2_trap(m, NIMBUS_PS2_TRAP_VU, 0x%03x * 8, 0x%08xu, "%s"); VN_EXIT(0x%03x); return 1;' % (ind, pc, word, what, pc)

    # ---- static latency resolution ----
    def promote(self, ind, all_=False):
        """what the model's p_sync/q_sync/flags_visible would see at the current static cycle"""
        o = []
        c = self.cyc
        if self.qpend and (all_ or c >= self.qpend[1]): o.append('%sq = %s;' % (ind, self.qpend[0])); self.qpend = None
        if self.ppend and (all_ or c >= self.ppend[1]): o.append('%sp = %s;' % (ind, self.ppend[0])); self.ppend = None
        keep = []
        for (k, vm, vs, vc) in self.fpend:
            if all_ or k <= c: o.append(('%smac = %s; status = %s; clip = %s;' % (ind, vm, vs, vc)) if vm else ('%sclip = %s;' % (ind, vc)))   # lazy forms: MAC / STATUS are not snapshotted
            else: keep.append((k, vm, vs, vc))
        self.fpend = keep
        return o

    def rel_sig(self):
        """--carry: what is in flight now, relative to the current cycle"""
        c = self.cyc
        return ((self.qpend[1] - c) if self.qpend else None, (self.ppend[1] - c) if self.ppend else None,
                tuple((k - c, vm is not None) for (k, vm, vs, vc) in self.fpend), tuple(sorted((r, rc - c) for r, rc in self.ready.items() if rc > c)))

    def edge(self, L, ind):
        """--carry: an edge into label L. Nothing in flight: the plain label. Otherwise the copy of L's code compiled for exactly this in-flight state (made on demand,
        up to CARRY_COPIES per label); past that, the commit form (all pending results committed, plain label: the behaviour without --carry)."""
        sig = self.rel_sig(); vs = self.variants.setdefault(L, [])
        if sig == (None, None, (), ()): return [ind + self.goto_label(L)]
        if sig in vs: k = vs.index(sig) + 1
        elif len(vs) < CARRY_COPIES: vs.append(sig); k = len(vs); self.vtodo.append((L, k))
        else: self.carry_commits += 1; return self.promote(ind, all_=True) + [ind + self.goto_label(L)]
        o = []
        if self.qpend: o.append('%scq_%03x_%d = %s;' % (ind, L, k, self.qpend[0]))
        if self.ppend: o.append('%scp_%03x_%d = %s;' % (ind, L, k, self.ppend[0]))
        for i, (kk, vm, vs_, vc) in enumerate(self.fpend):
            o.append(('%scfm_%03x_%d_%d = %s; cfs_%03x_%d_%d = %s; ' % (ind, L, k, i, vm, L, k, i, vs_) if vm else ind) + 'cfc_%03x_%d_%d = %s;' % (L, k, i, vc))
        self.goto_label(L)   # the plain label exists too (other edges, entries)
        return o + ['%sgoto L_%03x_c%d;' % (ind, L, k)]

    def carry_start(self, L, k):
        """--carry: the copy k of label L starts with the carried state; its variables are declared at the top of the function"""
        q, p, f, r = self.variants[L][k - 1]; n = '%03x_%d' % (L, k)
        if q is not None: self.qpend = ('cq_' + n, q); self.decls.append('float cq_%s = 0.0f;' % n)
        if p is not None: self.ppend = ('cp_' + n, p); self.decls.append('float cp_%s = 0.0f;' % n)
        for i, (kk, hv) in enumerate(f):
            self.fpend.append((kk, 'cfm_%s_%d' % (n, i) if hv else None, 'cfs_%s_%d' % (n, i) if hv else None, 'cfc_%s_%d' % (n, i)))
            self.decls.append(('uint32_t cfm_%s_%d = 0, cfs_%s_%d = 0, cfc_%s_%d = 0;' % (n, i, n, i, n, i)) if hv else 'uint32_t cfc_%s_%d = 0;' % (n, i))
        self.ready = dict(r)

    def flag_snapshot(self, ind):
        """after a producer updated nmac/nst/nclip: snapshot for visibility 4 pairs later"""
        if not self.needflags: return []
        n = self.nid()
        if self.lazy:   # no program that reads MAC / STATUS: only the clip flags have a visibility latency (vu1_fast.h: the last op and the sticky bits are kept lazily)
            self.fpend.append((self.cyc + 4, None, None, 'fc%d' % n))
            return ['%suint32_t fc%d = nclip;' % (ind, n)]
        self.fpend.append((self.cyc + 4, 'fm%d' % n, 'fs%d' % n, 'fc%d' % n))
        return ['%suint32_t fm%d = nmac, fs%d = nst, fc%d = nclip;' % (ind, n, n, n)]

    # ---- upper ----
    def upper(self, p, ind):
        """returns (lines, commit_lines): commit = the register write after the lower commits"""
        f = p.fields; u = p.uop; o = []; commit = []
        fs, ft, fd, dest, bc = f['fs'], f['ft'], f['fd'], f['dest'], f['bc']
        n = self.nid()
        def src_b(kind):
            if kind == 'bc': return 'VN_BC(vf[%d], %d)' % (ft, bc)
            if kind == 'q': return 'vn_splat(q)'
            if kind == 'i': return 'vn_splat(ii)'
            return 'vf[%d]' % ft
        if u in ('nop', 'nop0', 'generic'):
            if u == 'generic': o.append(self.trap(p.pc, p.hi, 'VU1 upper op not compiled', ind))
            return o, commit
        base = u[:-3] if u.endswith('_bc') else u[:-2] if u.endswith(('_q', '_i', '_v')) else u
        kind = u.rsplit('_', 1)[1] if '_' in u else ''
        if base in ('add', 'sub', 'mul', 'madd', 'msub', 'adda', 'suba', 'mula', 'madda', 'msuba'):
            acc_dst = base.endswith('a'); op = base[:-1] if acc_dst else base
            b = src_b(kind)
            if op in FMAC_UPS: expr = 'vf[%d] %s %s' % (fs, FMAC_UPS[op], b)
            elif op == 'madd': expr = 'acc + vf[%d] * %s' % (fs, b)
            else: expr = 'acc - vf[%d] * %s' % (fs, b)
            o.append('%sv4f ur%d = %s, ut%d = vn_fix(ur%d);' % (ind, n, expr, n, n))
            if self.needflags:
                if self.lazy: o.append('%s%s(ut%d, ur%d, %d);' % (ind, self.lazy_op(p), n, n, dest))
                else: o.append('%snmac = vn_mac(ut%d, ur%d, %d); nst = vn_status_of(nmac, nst);' % (ind, n, n, dest))
                o += self.flag_snapshot(ind)
            if acc_dst: commit.append('%sacc = vn_blend(acc, ut%d, %d);' % (ind, n, dest))
            elif fd: commit.append('%svf[%d] = vn_blend(vf[%d], ut%d, %d);' % (ind, fd, fd, n, dest))
            return o, commit
        if base in ('max', 'min'):
            b = src_b(kind)
            o.append('%sv4f ut%d = vn_%s(vf[%d], %s);' % (ind, n, base, fs, b))
            if fd: commit.append('%svf[%d] = vn_blend(vf[%d], ut%d, %d);' % (ind, fd, fd, n, dest))
            return o, commit
        if u in ('opmula', 'opmsub'):
            o.append('%sv4f oa%d = __builtin_shufflevector(vf[%d], vf[%d], 1, 2, 0, 3), ob%d = __builtin_shufflevector(vf[%d], vf[%d], 2, 0, 1, 3);' % (ind, n, fs, fs, n, ft, ft))
            expr = 'oa%d * ob%d' % (n, n) if u == 'opmula' else 'acc - oa%d * ob%d' % (n, n)
            o.append('%sv4f ur%d = %s, ut%d = vn_fix(ur%d);' % (ind, n, expr, n, n))
            if self.needflags:
                if self.lazy: o.append('%s%s(ut%d, ur%d, 0xE);' % (ind, 'VL_OP_F' if self.fast == 'f' else 'VL_OP_O', n, n))
                else: o.append('%snmac = vn_mac(ut%d, ur%d, 0xE); nst = vn_status_of(nmac, nst);' % (ind, n, n))
                o += self.flag_snapshot(ind)
            if u == 'opmula': commit.append('%sacc = vn_blend(acc, ut%d, 0xE);' % (ind, n))
            elif fd: commit.append('%svf[%d] = vn_blend(vf[%d], ut%d, 0xE);' % (ind, fd, fd, n))
            return o, commit
        if u == 'clipw':
            o.append('%snclip = ((nclip << 6) | %sclipw(vf[%d], vf[%d][3])) & 0xFFFFFFu;' % (ind, self.pre, fs, ft))
            if self.needflags: o += self.flag_snapshot(ind)
            return o, commit
        if u == 'abs':
            o.append('%sv4f ut%d = vn_abs(vf[%d]);' % (ind, n, fs))
            if ft: commit.append('%svf[%d] = vn_blend(vf[%d], ut%d, %d);' % (ind, ft, ft, n, dest))
            return o, commit
        if u.startswith('itof') or u.startswith('ftoi'):
            sc = {'itof0': '1.0f', 'itof4': '(1.0f / 16.0f)', 'itof12': '(1.0f / 4096.0f)', 'itof15': '(1.0f / 32768.0f)',
                  'ftoi0': '1.0f', 'ftoi4': '16.0f', 'ftoi12': '4096.0f', 'ftoi15': '32768.0f'}[u]
            o.append('%sv4f ut%d = %s%s(vf[%d], %s);' % (ind, n, self.pre, u[:4], fs, sc))
            if ft: commit.append('%svf[%d] = vn_blend(vf[%d], ut%d, %d);' % (ind, ft, ft, n, dest))
            return o, commit
        o.append(self.trap(p.pc, p.hi, 'VU1 upper op %s not compiled' % u, ind))
        return o, commit

    def upper_vf_write(self, p):
        u = p.uop; f = p.fields
        if u in ('nop', 'nop0', 'generic', 'clipw'): return 0
        if u.endswith('a_bc') or u.endswith('a_q') or u.endswith('a_i') or u.endswith('a_v') or u == 'opmula': return 0   # acc
        if u in ('abs',) or u.startswith('itof') or u.startswith('ftoi'): return f['ft']
        return f['fd']

    # ---- lower ----
    def lower(self, p, ind, ctx):
        """returns (lines, commit_lines, branch): branch = None | ('static', tgt) | ('cond', cexpr, tgt) | ('dyn',)"""
        f = p.fields; l = p.lop; lo = p.lo; o = []; commit = []; br = None
        it, is_, id_, ldest, imm, fsf, ftf = f['it'], f['is'], f['id'], f['ldest'], f['imm'], f['fsf'], f['ftf']
        n = self.nid()
        D = 'D'
        vi = lambda k: ('vi[%d]' % k) if k else '0'
        def setvi(k, expr): return ['%svi[%d] = (uint16_t)(%s);' % (ind, k, expr)] if k else []
        if l == 'nop': return o, commit, br
        if l == 'loi': o.append('%sii = vn_bits2f(0x%08xu);' % (ind, lo)); return o, commit, br
        if l == 'lq':
            o.append('%sv4f lt%d = vn_load(%s + 16 * (((uint32_t)%s + (uint32_t)%d) & 0x3FF));' % (ind, n, D, vi(is_), imm & 0xFFFFFFFF if imm >= 0 else imm))
            if it: commit.append('%svf[%d] = vn_blend(vf[%d], lt%d, %d);' % (ind, it, it, n, ldest))
            return o, commit, br
        if l == 'sq' and self.fast and ldest == 15:   # one 16-byte store (same bytes as the four 4-byte copies)
            o.append('%svn_store(%s + 16 * (((uint32_t)%s + (uint32_t)%d) & 0x3FF), vf[%d]);' % (ind, D, vi(it), imm, is_)); return o, commit, br
        if l == 'sq':
            o.append('%s{ uint8_t* a = %s + 16 * (((uint32_t)%s + (uint32_t)%d) & 0x3FF); float s[4]; vn_store(s, vf[%d]);' % (ind, D, vi(it), imm, is_))
            for k in range(4):
                if ldest & (8 >> k): o.append('%s  memcpy(a + %d, &s[%d], 4);' % (ind, 4 * k, k))
            o.append('%s}' % ind); return o, commit, br
        if l in ('lqi', 'lqd'):
            if l == 'lqd': o += setvi(is_, '%s - 1' % vi(is_))
            o.append('%sv4f lt%d = vn_load(%s + 16 * ((uint32_t)%s & 0x3FF));' % (ind, n, D, vi(is_)))
            if l == 'lqi': o += setvi(is_, '%s + 1' % vi(is_))
            if it: commit.append('%svf[%d] = vn_blend(vf[%d], lt%d, %d);' % (ind, it, it, n, ldest))
            return o, commit, br
        if l in ('sqi', 'sqd') and self.fast and ldest == 15:
            if l == 'sqd': o += setvi(it, '%s - 1' % vi(it))
            o.append('%svn_store(%s + 16 * ((uint32_t)%s & 0x3FF), vf[%d]);' % (ind, D, vi(it), is_))
            if l == 'sqi': o += setvi(it, '%s + 1' % vi(it))
            return o, commit, br
        if l in ('sqi', 'sqd'):
            if l == 'sqd': o += setvi(it, '%s - 1' % vi(it))
            o.append('%s{ uint8_t* a = %s + 16 * ((uint32_t)%s & 0x3FF); float s[4]; vn_store(s, vf[%d]);' % (ind, D, vi(it), is_))
            for k in range(4):
                if ldest & (8 >> k): o.append('%s  memcpy(a + %d, &s[%d], 4);' % (ind, 4 * k, k))
            o.append('%s}' % ind)
            if l == 'sqi': o += setvi(it, '%s + 1' % vi(it))
            return o, commit, br
        if l == 'ilw' or l == 'isw':
            addr = '(((uint32_t)%s + (uint32_t)%d) & 0x3FF)' % (vi(is_), imm)
            lane = next((k for k in range(4) if ldest & (8 >> k)), None)
            if lane is None: return o, commit, br
            if l == 'ilw': o.append('%s{ uint32_t x; memcpy(&x, %s + 16 * %s + %d, 4); %s }' % (ind, D, addr, 4 * lane, ' '.join(setvi(it, 'x & 0xFFFF')).strip()))
            else:
                o.append('%s{ uint32_t x = %s;' % (ind, vi(it)))
                for k in range(4):
                    if ldest & (8 >> k): o.append('%s  memcpy(%s + 16 * %s + %d, &x, 4);' % (ind, D, addr, 4 * k))
                o.append('%s}' % ind)
            return o, commit, br
        if l == 'iaddiu': o += setvi(it, '%s + %du' % (vi(is_), imm)); return o, commit, br
        if l == 'isubiu': o += setvi(it, '%s - %du' % (vi(is_), imm)); return o, commit, br
        if l == 'iaddi': o += setvi(it, '(int32_t)(int16_t)%s + (%d)' % (vi(is_), imm)); return o, commit, br
        if l == 'iadd': o += setvi(id_, '%s + %s' % (vi(is_), vi(it))); return o, commit, br
        if l == 'isub': o += setvi(id_, '%s - %s' % (vi(is_), vi(it))); return o, commit, br
        if l == 'iand': o += setvi(id_, '%s & %s' % (vi(is_), vi(it))); return o, commit, br
        if l == 'ior': o += setvi(id_, '%s | %s' % (vi(is_), vi(it))); return o, commit, br
        if l == 'move':
            if it: commit.append('%svf[%d] = vn_blend(vf[%d], vf[%d], %d);' % (ind, it, it, is_, ldest))
            return o, commit, br
        if l == 'mr32':
            o.append('%sv4f lt%d = __builtin_shufflevector(vf[%d], vf[%d], 1, 2, 3, 0);' % (ind, n, is_, is_))
            if it: commit.append('%svf[%d] = vn_blend(vf[%d], lt%d, %d);' % (ind, it, it, n, ldest))
            return o, commit, br
        if l == 'mtir': o += setvi(it, 'vn_f2bits(vf[%d][%d]) & 0xFFFF' % (is_, fsf)); return o, commit, br
        if l == 'mfir':
            o.append('%sv4f lt%d = (v4f)(v4i){ (int32_t)(int16_t)%s, (int32_t)(int16_t)%s, (int32_t)(int16_t)%s, (int32_t)(int16_t)%s };' % (ind, n, vi(is_), vi(is_), vi(is_), vi(is_)))
            if it: commit.append('%svf[%d] = vn_blend(vf[%d], lt%d, %d);' % (ind, it, it, n, ldest))
            return o, commit, br
        if l == 'mfp':
            o.append('%sv4f lt%d = vn_splat(p);' % (ind, n))
            if it: commit.append('%svf[%d] = vn_blend(vf[%d], lt%d, %d);' % (ind, it, it, n, ldest))
            return o, commit, br
        if l in ('div', 'sqrt', 'rsqrt'):
            if self.qpend: self.cyc = max(self.cyc, self.qpend[1]); o.append('%sq = %s;' % (ind, self.qpend[0])); self.qpend = None   # the unit finishes the previous one first (stall)
            if l == 'div': expr = 'vn_div(vf[%d][%d], vf[%d][%d])' % (is_, fsf, it, ftf)
            elif l == 'sqrt': expr = 'vn_sqrt(vf[%d][%d])' % (it, ftf)
            else: expr = 'vn_rsqrt(vf[%d][%d], vf[%d][%d])' % (is_, fsf, it, ftf)
            o.append('%sfloat qp%d = %s;' % (ind, n, expr))
            self.qpend = ('qp%d' % n, self.cyc + Q_LAT[l]); return o, commit, br
        if l == 'waitq':
            if self.qpend: self.cyc = max(self.cyc, self.qpend[1]); o.append('%sq = %s;' % (ind, self.qpend[0])); self.qpend = None
            return o, commit, br
        if l == 'waitp':
            if self.ppend: self.cyc = max(self.cyc, self.ppend[1]); o.append('%sp = %s;' % (ind, self.ppend[0])); self.ppend = None
            return o, commit, br
        if l == 'xgkick': o.append('%sps2_vu1_kick(m, (uint32_t)%s & 0x3FF, 0);' % (ind, vi(is_))); return o, commit, br
        if l == 'xtop': o += setvi(it, 'ps2_vif1_tops(m)'); return o, commit, br
        if l == 'xitop': o += setvi(it, 'ps2_vif1_itops(m)'); return o, commit, br
        if l == 'fcand': o += setvi(1, '(clip & 0x%06xu) != 0' % (imm & 0xFFFFFF)); return o, commit, br
        if l in ('b', 'bal') and p.var_branch:   # immediate patched per upload: read it from micro memory
            o.append('%s{ uint32_t w; memcpy(&w, I + 8 * 0x%03x, 4); int32_t imm11 = (int32_t)(w & 0x7FF); if (imm11 & 0x400) imm11 -= 0x800; tgt = (0x%03x + 1 + (uint32_t)imm11) & 0x7FF; }' % (ind, p.pc, p.pc))
            if l == 'bal': o += setvi(it, '0x%03x + 2' % p.pc)
            return o, commit, ('dyn',)
        if l == 'b': return o, commit, ('static', p.tgt)
        if l == 'bal': o += setvi(it, '0x%03x + 2' % p.pc); return o, commit, ('static', p.tgt)
        if l == 'jr': o.append('%stgt = (uint32_t)%s & 0x7FF;' % (ind, vi(is_))); return o, commit, ('dyn',)
        if l == 'jalr': o.append('%stgt = (uint32_t)%s & 0x7FF;' % (ind, vi(is_))); o += setvi(it, '0x%03x + 2' % p.pc); return o, commit, ('dyn',)
        conds = {'ibeq': '(int16_t)%s == (int16_t)%s' % (vi(it), vi(is_)), 'ibne': '(int16_t)%s != (int16_t)%s' % (vi(it), vi(is_)),
                 'ibltz': '(int16_t)%s < 0' % vi(is_), 'ibgtz': '(int16_t)%s > 0' % vi(is_), 'iblez': '(int16_t)%s <= 0' % vi(is_), 'ibgez': '(int16_t)%s >= 0' % vi(is_)}
        if l in conds: return o, commit, ('cond', conds[l], p.tgt)
        if l == 'generic':
            op = lo >> 25
            if op in (0x10, 0x11, 0x12, 0x13, 0x1C):   # FCEQ FCSET FCAND FCOR FCGET
                im = lo & 0xFFFFFF
                if op == 0x10: o += setvi(1, '(clip & 0xFFFFFFu) == 0x%06xu' % im)
                elif op == 0x11: o.append('%snclip = 0x%06xu;' % (ind, im)); o += self.flag_snapshot(ind)
                elif op == 0x12: o += setvi(1, '(clip & 0x%06xu) != 0' % im)
                elif op == 0x13: o += setvi(1, '((clip | 0x%06xu) & 0xFFFFFFu) == 0xFFFFFFu' % im)
                else: o += setvi(it, 'clip & 0xFFF')
                return o, commit, br
            if op in (0x14, 0x15, 0x16, 0x17):   # FSEQ FSSET FSAND FSOR
                im = ((lo >> 10) & 0x800) | (lo & 0x7FF)
                if op == 0x14: o += setvi(it, '(status & 0xFFF) == 0x%03x' % im)
                elif op == 0x15: o.append('%snst = (nst & 0x3F) | 0x%03x;' % (ind, im & 0xFC0)); o += self.flag_snapshot(ind)
                elif op == 0x16: o += setvi(it, 'status & 0x%03x' % im)
                else: o += setvi(it, '((status | 0x%03x) & 0xFFF) == 0xFFF' % im)
                return o, commit, br
            if op in (0x18, 0x1A, 0x1B):   # FMEQ FMAND FMOR
                if op == 0x18: o += setvi(it, '(mac & 0xFFFF) == (uint32_t)%s' % vi(is_))
                elif op == 0x1A: o += setvi(it, 'mac & (uint32_t)%s' % vi(is_))
                else: o += setvi(it, '((mac | (uint32_t)%s) & 0xFFFF) == 0xFFFF' % vi(is_))
                return o, commit, br
            if op == 0x40:
                fl = lo & 0x3F
                if fl < 0x3C: o.append(self.trap(p.pc, lo, 'VU1 lower op not compiled', ind)); return o, commit, br
                op2 = ((lo >> 4) & 0x7C) | (lo & 3)
                if op2 == 0x3E:   # ILWR
                    lane = next((k for k in range(4) if ldest & (8 >> k)), None)
                    if lane is not None: o.append('%s{ uint32_t x; memcpy(&x, %s + 16 * ((uint32_t)%s & 0x3FF) + %d, 4); %s }' % (ind, D, vi(is_), 4 * lane, ' '.join(setvi(it, 'x & 0xFFFF')).strip()))
                    return o, commit, br
                if op2 == 0x3F:   # ISWR
                    o.append('%s{ uint32_t x = %s;' % (ind, vi(it)))
                    for k in range(4):
                        if ldest & (8 >> k): o.append('%s  memcpy(%s + 16 * ((uint32_t)%s & 0x3FF) + %d, &x, 4);' % (ind, D, vi(is_), 4 * k))
                    o.append('%s}' % ind); return o, commit, br
                if op2 in (0x40, 0x41):   # RNEXT / RGET
                    if op2 == 0x40: o.append('%srr = vn_rnext(rr);' % ind)
                    o.append('%sv4f lt%d = vn_splat(vn_bits2f(rr));' % (ind, n))
                    if it: commit.append('%svf[%d] = vn_blend(vf[%d], lt%d, %d);' % (ind, it, it, n, ldest))
                    return o, commit, br
                if op2 == 0x42: o.append('%srr = 0x3F800000u | (vn_f2bits(vf[%d][%d]) & 0x7FFFFFu);' % (ind, is_, fsf)); return o, commit, br
                if op2 == 0x43: o.append('%srr = 0x3F800000u | ((rr ^ vn_f2bits(vf[%d][%d])) & 0x7FFFFFu);' % (ind, is_, fsf)); return o, commit, br
                if op2 in EFU_LAT:
                    if self.ppend: self.cyc = max(self.cyc, self.ppend[1]); o.append('%sp = %s;' % (ind, self.ppend[0])); self.ppend = None
                    src = 'vf[%d]' % is_; f1 = 'vf[%d][%d]' % (is_, fsf)
                    e = {0x70: 'vn_esq(%s)' % src, 0x71: '1.0f / vn_esq(%s)' % src, 0x72: 'sqrtf(vn_esq(%s))' % src, 0x73: '1.0f / sqrtf(vn_esq(%s))' % src,
                         0x74: 'atan2f(%s[1], %s[0]) / 6.283185307f' % (src, src), 0x75: 'atan2f(%s[2], %s[0]) / 6.283185307f' % (src, src),
                         0x76: '(%s[0] + %s[1] + %s[2] + %s[3])' % (src, src, src, src), 0x78: 'sqrtf(fabsf(%s))' % f1, 0x79: '1.0f / sqrtf(fabsf(%s))' % f1,
                         0x7A: '1.0f / %s' % f1, 0x7C: 'sinf(%s)' % f1, 0x7D: 'atanf(%s) / 6.283185307f' % f1, 0x7E: 'expf(-%s)' % f1}[op2]
                    if EFU_ZERO and op2 in (0x71, 0x73, 0x79, 0x7A):   # the reciprocal forms: zero in, zero out (exact model; the VU has no infinities)
                        z = 'vn_esq(%s)' % src if op2 in (0x71, 0x73) else f1
                        e = '(%s != 0.0f ? %s : 0.0f)' % (z, e)
                    o.append('%sfloat pp%d = vn_fix1(%s);' % (ind, n, e))
                    self.ppend = ('pp%d' % n, self.cyc + EFU_LAT[op2]); return o, commit, br
            o.append(self.trap(p.pc, lo, 'VU1 lower op not compiled', ind)); return o, commit, br
        o.append(self.trap(p.pc, lo, 'VU1 lower op %s not compiled' % l, ind)); return o, commit, br

    # ---- control flow (mirrors the pair loop: pending branch, delay slot, E bit) ----
    def goto_label(self, pc):
        pc &= 0x7FF
        if pc not in self.pairs: return None
        if pc not in self.labels: self.labels.add(pc)   # (dynamic target seen only here)
        if pc not in self.labels_done: self.todo.append(pc)
        return 'goto L_%03x;' % pc

    def exit_code(self, nextpc_expr, ind):
        return self.promote(ind, all_=True) + ['%sVN_EXIT(%s); return 0;' % (ind, nextpc_expr)]

    def dyn_switch(self, ind, ebit_after):
        if OWN:   # --own-entries: no jump-target labels inside the program (a label resets the static flag/Q timing for code that falls through it): commit, leave, re-dispatch at tgt
            if ebit_after: return ['%sps2_trap(m, NIMBUS_PS2_TRAP_VU, tgt * 8, 0, "VU1 jump in the E-bit delay (--own-entries)"); VN_EXIT(tgt); return 1;' % ind]
            return self.promote(ind, all_=True) + ['%sVN_EXIT(tgt); return 4;   /* continue at tgt: native_run re-dispatches */' % ind]
        o = ['%sswitch (tgt) {' % ind]
        for t in sorted(self.labels):
            o.append('%s  case 0x%03x: %s' % (ind, t, (self.goto_label(t) if not ebit_after else 'goto L_%03x;' % t)))
        o.append('%s  default: ps2_trap(m, NIMBUS_PS2_TRAP_VU, tgt * 8, 0, "VU1 jump outside the compiled program"); VN_EXIT(tgt); return 1;' % ind)
        o.append('%s}' % ind)
        return o

    def emit_from(self, pc, bp, btgt, ep, depth, ind):
        """pair at pc in loop state (bp, btgt, ep). btgt: int | 'tgt' (dynamic, in the C variable)."""
        o = self.out
        if btgt == 'tgt': o.append('%sptgt = tgt;' % ind); btgt = 'ptgt'
        p = self.pairs.get(pc & 0x7FF) if isinstance(pc, int) else None
        if p is None or depth > DEPTH:
            # unreachable shape / outside the program: trap loudly
            o += self.promote(ind, all_=True)
            o.append('%sps2_trap(m, NIMBUS_PS2_TRAP_VU, %s * 8, 0, "VU1 control flow outside the compiled program"); VN_EXIT(%s); return 1;' % (ind, pc if not isinstance(pc, int) else '0x%03x' % pc, pc if not isinstance(pc, int) else '0x%03x' % pc))
            return
        pc &= 0x7FF
        if bp == 0 and ep == 0 and depth > 0 and pc in self.labels:
            if CARRY: o += self.edge(pc, ind); return
            o += self.promote(ind, all_=True)
            o.append(ind + self.goto_label(pc)); return
        # the pair
        o.append('%s/* %03x: %016x  %s | %s%s */' % (ind, pc, p.raw, p.uop, p.lop, ' E' if p.ebit else ''))
        o += self.promote(ind)                      # p_sync / q_sync at the top of the pair
        up_reads, lo_reads = self.reads_of(p)
        if p.lop in ('waitq', 'waitp') or (p.lop in ('div', 'sqrt', 'rsqrt') and self.qpend):   # WAITQ/WAITP stall the pair issue: the Q/P result is visible to this pair's upper op;
            self.need(*lo_reads)                    # 2.2: so does a DIV / SQRT / RSQRT waiting for the previous one (UN5 01e: MULq|DIV five pairs after a DIV)
            ll, lcommit, br = self.lower(p, ind, None)
            o += ll
            self.need(*up_reads)
            o += self.promote(ind)
            ul, ucommit = self.upper(p, ind)
            o += ul; o += lcommit; o += ucommit
        else:
            self.need(*up_reads)                        # the upper's interlock stalls come first (model: upper() before lower())
            o += self.promote(ind)                      # a Q/P read inside the upper sees the stalled cycle
            ul, ucommit = self.upper(p, ind)
            self.need(*lo_reads)
            ll, lcommit, br = self.lower(p, ind, None)
            o += ul; o += ll; o += lcommit; o += ucommit
        wr = self.upper_vf_write(p)
        if wr: self.ready[wr] = self.cyc + 4
        self.cyc += 1
        self.idx += 1
        nxt = (pc + 1) & 0x7FF
        if ep:
            o += self.exit_code(('0x%03x' % btgt) if (bp and isinstance(btgt, int)) else (btgt if bp else '0x%03x' % nxt), ind)
            return
        if br is not None:
            if br[0] == 'cond':
                o.append('%sif (%s) {' % (ind, br[1]))
                saved = self.seg_state()
                self.emit_from(btgt if bp else nxt, 1, br[2], p.ebit, depth + 1, ind + '  ')
                self.seg_restore(saved)
                o.append('%s}' % ind)
            else:
                ntgt = 'tgt' if br[0] == 'dyn' else br[1]
                self.emit_from(btgt if bp else nxt, 1, ntgt, p.ebit, depth + 1, ind); return
        if bp and not isinstance(btgt, int):
            o += self.promote(ind, all_=True)
            if p.ebit:
                # E bit in the delay slot of a dynamic jump: one more pair at the target, then end: run it through its label? the
                # label code continues the program; mirror the loop exactly instead: trap-free approximation = jump to label
                o += self.dyn_switch(ind, True)
            else: o += self.dyn_switch(ind, False)
            return
        after = btgt if bp else nxt
        if p.ebit: self.emit_from(after, 0, 0, 1, depth + 1, ind)
        elif after in self.pairs and after not in self.labels:
            self.emit_from(after, 0, 0, 0, depth, ind)          # straight-line: the segment continues
        elif CARRY and after in self.pairs: o += self.edge(after, ind)
        else:
            o += self.promote(ind, all_=True)
            g = self.goto_label(after)
            if g: o.append(ind + g)
            else: o.append('%sps2_trap(m, NIMBUS_PS2_TRAP_VU, 0x%03x * 8, 0, "VU1 fell off the compiled program"); VN_EXIT(0x%03x); return 1;' % (ind, after, after))

    def wrap_fast(self, lines):
        """--fast: the function text with its own VN_ENTER / VN_EXIT: only the registers the program touches are loaded and only the ones it writes are stored back (the others are
        unchanged in memory: loading and storing them again is the identity); MAC / STATUS through the lazy finish of vu1_fast.h."""
        body = '\n'.join(lines)
        vf_t = sorted(set(int(x) for x in re.findall(r'vf\[(\d+)\]', body)) - {0}); vf_w = sorted(set(int(x) for x in re.findall(r'(?<![\w\]])vf\[(\d+)\] = ', body)) - {0})
        vi_t = sorted(set(int(x) for x in re.findall(r'vi\[(\d+)\]', body)) - {0}); vi_w = sorted(set(int(x) for x in re.findall(r'(?<![\w\]])vi\[(\d+)\] = ', body)) - {0})
        def has(name): return re.search(r'(?<![\w.>])%s\b' % name, body) is not None
        def wr(name): return re.search(r'(?<![\w.>])%s = ' % name, body) is not None
        ent = ['v4f vf[32], acc; uint16_t vi[16]; float q, p, ii; uint32_t rr, mac, status, clip, nclip;', 'vf[0] = (v4f){ 0.0f, 0.0f, 0.0f, 1.0f }; vi[0] = 0;']
        ent += ['vf[%d] = vn_load(&v->r.vf[%d]);' % (k, k) for k in vf_t]
        if has('acc'): ent.append('acc = vn_load(&v->r.acc);')
        ent += ['vi[%d] = v->r.vi[%d];' % (k, k) for k in vi_t]
        if has('q'): ent.append('q = vn_bits2f(v->r.q);')
        if has('p'): ent.append('p = vn_bits2f(v->r.p);')
        if has('ii'): ent.append('ii = vn_bits2f(v->r.i);')
        if has('rr'): ent.append('rr = v->r.r;')
        ent.append('mac = v->r.mac; status = v->r.status; clip = v->r.clip; nclip = clip;')
        if self.lazy: ent.append('VL_DECL()')
        ext = ['vn_store(&v->r.vf[%d], vf[%d]);' % (k, k) for k in vf_w]
        if wr('acc'): ext.append('vn_store(&v->r.acc, acc);')
        ext += ['v->r.vi[%d] = vi[%d];' % (k, k) for k in vi_w]
        if wr('q'): ext.append('v->r.q = vn_f2bits(q);')
        if wr('p'): ext.append('v->r.p = vn_f2bits(p);')
        if wr('ii'): ext.append('v->r.i = vn_f2bits(ii);')
        if wr('rr'): ext.append('v->r.r = rr;')
        if self.lazy: ext.append('VL_FINISH_%s()' % self.fast.upper())
        if wr('clip'): ext.append('v->r.clip = clip;')
        ext.append('v->pc = (uint32_t)(NEXT) & 0x7FF;')
        hdr = ['#pragma push_macro("VN_ENTER")', '#pragma push_macro("VN_EXIT")', '#undef VN_ENTER', '#undef VN_EXIT',
               '#define VN_ENTER() ' + ' \\\n  '.join(ent), '#define VN_EXIT(NEXT) do { ' + ' \\\n  '.join(ext) + ' } while (0)']
        return hdr + lines + ['#pragma pop_macro("VN_EXIT")', '#pragma pop_macro("VN_ENTER")']

    def emit(self, entries):
        o = self.out
        o.append('%sint %s(Ps2Machine* m, Vu1* v, uint32_t pc0) {' % ('static ' if self.lazy else '', self.fn))
        o.append('  uint8_t* D = m->M + 0x1100C000u; const uint8_t* I = m->M + 0x11008000u; uint32_t tgt = 0, ptgt = 0; (void)tgt; (void)ptgt; (void)I;')
        o.append('  VN_ENTER();')
        self.decls = []; decl_at = len(o)
        o.append('  switch (pc0) {')
        for e in sorted(entries): o.append('    case 0x%03x: goto L_%03x;' % (e, e))
        o.append('    default: ps2_trap(m, NIMBUS_PS2_TRAP_VU, pc0 * 8, 0, "VU1 entry outside the compiled program"); VN_EXIT(pc0); return 1;')
        o.append('  }')
        self.todo = sorted(entries)
        while True:
            if CARRY and not self.todo and self.vtodo:   # --carry: a state-specialised copy of a label's code
                L, k = self.vtodo.pop(0)
                self.reset_seg(); self.carry_start(L, k)
                o.append('L_%03x_c%d:;' % (L, k))
                self.emit_from(L, 0, 0, 0, 0, '  ')
                continue
            if not self.todo: self.todo = sorted(self.labels - self.labels_done)   # every label a dynamic jump can name gets its code, also one no static path reached
            if not self.todo and not (CARRY and self.vtodo): break
            if not self.todo: continue
            pc = self.todo.pop(0)
            if pc in self.labels_done: continue
            self.labels_done.add(pc)
            self.reset_seg()
            o.append('L_%03x:;' % pc)
            self.emit_from(pc, 0, 0, 0, 0, '  ')
        o.append('}')
        if self.decls: o[decl_at:decl_at] = ['  ' + d for d in sorted(set(self.decls))]   # --carry variables
        return self.wrap_fast(o) if self.fast else o


def merge_variants(progs, own=False):
    def patched_pair(x, y): return x.lop in ('b', 'bal') and y.lop in ('b', 'bal') and x.hi == y.hi and (x.lo & ~0x7FF) == (y.lo & ~0x7FF)
    merged = True
    while merged:
        merged = False
        for i in range(len(progs)):
            for j in range(i + 1, len(progs)):
                A, B = progs[i][0], progs[j][0]
                common = set(A) & set(B)
                if not common or set(A) != set(B): continue   # (owner 2026-11-08) different code reach = different program, its own slot: a union needs all of both in VU1 memory and can match nothing
                if own and progs[i][1] != progs[j][1]: continue   # --own-entries: another entry is another program, never a label in this one
                if all(A[pc].raw == B[pc].raw or patched_pair(A[pc], B[pc]) for pc in common):
                    for pc in common:
                        if A[pc].raw != B[pc].raw: A[pc].var_branch = True
                    for pc, p in B.items():
                        if pc not in A: A[pc] = p
                        elif p.var_branch: A[pc].var_branch = True
                    progs[i][1] |= progs[j][1]; progs[i][2] += progs[j][2]
                    del progs[j]; merged = True; break
            if merged: break
    return progs


def vu0_text(t):
    """--vu0: the generated text, VU1 -> VU0 (memory bases, 4 KB data wrap, no GS / VIF1 access, VU0 names)."""
    t = t.replace('0x1100C000u', '0x11004000u').replace('0x11008000u', '0x11000000u').replace('& 0x3FF', '& 0x0FF')
    t = re.sub(r'ps2_vu1_kick\(m, [^;]*\);', 'ps2_trap(m, NIMBUS_PS2_TRAP_VU, 0, 0, "XGKICK in a VU0 program");', t)
    t = t.replace('ps2_vif1_tops(m)', '(ps2_trap(m, NIMBUS_PS2_TRAP_VU, 0, 0, "XTOP in a VU0 program"), 0u)').replace('ps2_vif1_itops(m)', '(ps2_trap(m, NIMBUS_PS2_TRAP_VU, 0, 0, "XITOP in a VU0 program"), 0u)')
    t = t.replace('vu1n_', 'vu0n_').replace('vu1_native_common.h', 'vu0_native_common.h').replace('nimbus_vu1_native_chosen', 'nimbus_vu0_native_chosen')
    t = t.replace('nimbus_vu1_native_debug', 'nimbus_vu0_native_debug').replace('"VU1 entry outside', '"VU0 entry outside').replace('"vu1native.py ', '"vu1native.py --vu0 ')
    t = t.replace('const NimbusPs2Vu1AotTable* nimbus_ps2_vu1_aot(void) {', 'NIMBUS_PS2_VU1_AOT_EXPORT const NimbusPs2Vu1AotTable* nimbus_ps2_vu0_aot(void) {')
    return t


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dump', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--baseline', default='', help='2.0 (VU1 lane): a capture directory whose programs are the proven set. Entries that later captures add are NOT pushed into those programs (a label added to a proven program re-segments its straight-line timing and made 5,346 of 42,671 recorded runs differ from the exact model); they apply only to programs the later captures create. Without --baseline the old behaviour (every recorded entry is offered to every program that contains it) is unchanged.')
    ap.add_argument('--discover', action='append', default=[], help='capture directory (NIMBUS_PS2_VU1_AOT_DUMP): every program in it whose code is not an input yet is added and compiled')
    ap.add_argument('--fast', default='', help='BT3-only opt-in (see the top of this file): a directory whose <key>.imem files name the real programs; those programs get the fast form of games/SLUS21678/natives/vu1/vu1_fast.h and the dispatcher compares ranges of micro memory. Absent: the output is byte for byte what this tool wrote before.')
    ap.add_argument('--own-entries', action='store_true', help='2.2 opt-in (SLES55605, the hair bug again): every start is its own program, compiled from that start alone. Recorded entries are not offered to other programs that contain them, merge_variants joins only programs with the same entries, and a static start whose code equals an earlier static program becomes its own program instead of one more label. Why: each label resets the static flag/Q timing; UN5 resumes mid-program (MSCNT; 747 of 1,033 recorded runs), and its resume points as labels made FMAND read a MAC four cycles early (vu1diff 113 of 1,033 runs differ). With it, a JR / JALR leaves its program (return 4, the generated native_run re-dispatches at the target) and each listed jump target (<dump>/extra_starts.txt) is a program of its own: no jump-target labels either. Absent: output unchanged byte for byte.')
    ap.add_argument('--carry', action='store_true', help='2.2 opt-in (SLES55605, software-pipelined loops): without it, every edge into a label commits all pending Q / P / flag results and the interlock table restarts (exact only when nothing is in flight across the label). With --carry, each distinct in-flight state (pending Q / P / flag snapshots and interlocks, relative to the current cycle) arriving at a label gets its own state-specialised copy of that label\'s code, made on demand, up to CARRY_COPIES per label; past that, the edge keeps the commit form. Found with vu1diff + vu1pairtrace.py: a DIV issued 5 pairs before a loop label was committed at the label and MUL_q read the new Q three cycles early. Absent: output unchanged byte for byte.')
    ap.add_argument('--efu-zero', action='store_true', help='2.2 opt-in (SLES55605): ERSADD / ERLENG / ERSQRT / ERCPR of zero give 0 as in the exact model (ps2_vu1_model.h) instead of +inf; absent: output unchanged byte for byte')
    ap.add_argument('--vu0', action='store_true', help='2.2 opt-in (SLES55605, VU0 micro mode): the dump holds 4 KB VU0 micro images (NIMBUS_PS2_VU0_AOT_DUMP: programs.txt + <key>.imem); the programs are written as vu0n_*.c + vu0_native.c (table nimbus_ps2_vu0_aot) against VU0 memory (micro 0x11000000, data 0x11004000, 4 KB each); XGKICK / XTOP / XITOP are loud traps. Absent: the output is byte for byte what this tool wrote before.')
    ap.add_argument('--fast-header', default='', help='path of vu1_fast.h (default: games/SLUS21678/natives/vu1/vu1_fast.h of the tree this file is in); copied next to the generated files')
    a = ap.parse_args()
    global EFU_ZERO, OWN, CARRY
    EFU_ZERO = a.efu_zero
    OWN = a.own_entries
    CARRY = a.carry
    V = 'vu0' if a.vu0 else 'vu1'
    tx = vu0_text if a.vu0 else (lambda t: t)
    if a.vu0 and a.fast: sys.exit('vu1native.py: --vu0 and --fast do not combine')
    fast_keys = {os.path.basename(f)[:-5] for f in glob.glob(os.path.join(a.fast, '*.imem'))} if a.fast else set()
    if a.fast and not fast_keys: sys.exit('vu1native.py: --fast %s has no *.imem files' % a.fast)
    pfile = os.path.join(a.dump, 'programs.txt')
    extra_path = os.path.join(a.dump, 'extra_starts.txt')
    extra_starts = [int(t, 16) for t in open(extra_path).read().split()] if os.path.isfile(extra_path) else []
    def full_reach(img, st):   # the program as compiled: a dynamic jump adds the code at the extra starts
        pr = reachable(img, st); ents = {st}
        if OWN: return pr, ents   # --own-entries: jump targets are programs of their own (added below), not labels here
        if any(p.lop in ('jr', 'jalr') for p in pr.values()):
            for x in extra_starts:
                if int.from_bytes(img[8 * x:8 * x + 8], 'little'): pr = {**reachable(img, x), **pr}; ents.add(x)
        return pr, ents
    def sig(img, st): return hashlib.sha256(('%03x' % st).encode() + b''.join(b'%03x:%016x;' % (pc, q.raw) for pc, q in sorted(full_reach(img, st)[0].items()))).digest()
    if a.discover:
        have = {sig(open(os.path.join(a.dump, k + '.imem'), 'rb').read(), int(st, 16)) for k, st in (l.split() for l in open(pfile) if l.strip())}
        added = 0
        for d in a.discover:
            for k, st in sorted(set(tuple(l.split()) for l in open(os.path.join(d, 'programs.txt')) if l.strip())):
                img = open(os.path.join(d, k + '.imem'), 'rb').read(); g = sig(img, int(st, 16))
                if g in have: continue
                have.add(g); shutil.copy(os.path.join(d, k + '.imem'), a.dump)
                with open(pfile, 'a') as fh: fh.write('%s %s\n' % (k, st))
                added += 1; print('discovered program %s at %s' % (k, st), flush=True)
        print('discovery: %d new program(s) added' % added, flush=True)
    lines = [l.split() for l in open(pfile) if l.strip()]
    inputs = sorted(set((k, int(s, 16)) for k, s in lines))
    def jr_targets(img, st):   # --own-entries: the listed jump targets present in this image, for a program that jumps
        if not any(p.lop in ('jr', 'jalr') for p in reachable(img, st).values()): return []
        return [x for x in extra_starts if int.from_bytes(img[8 * x:8 * x + 8], 'little')]
    if OWN and extra_starts:
        add = set()
        for k, st in inputs:
            img = open(os.path.join(a.dump, k + '.imem'), 'rb').read()
            if a.vu0: img = img * 4
            add |= {(k, x) for x in jr_targets(img, st)}
        inputs = sorted(set(inputs) | add)
    progs = []; insha = hashlib.sha256()
    for key, start in inputs:
        imem = open(os.path.join(a.dump, key + '.imem'), 'rb').read()
        if a.vu0:
            if len(imem) != 4096: sys.exit('vu1native.py --vu0: %s.imem is not a 4 KB VU0 image' % key)
            imem = imem * 4   # VU0 micro memory wraps at 512 pairs: mirrored, the 2048-pair walk sees the same code
        insha.update(imem); insha.update(('%03x' % start).encode())
        # dynamic JR/JALR targets can't be found statically: <dump>/extra_starts.txt lists the ones the hard stop reported (hex pcs); a program with a dynamic jump gets them as labels
        pr, ents = full_reach(imem, start)
        if a.vu0 and (start >= 0x200 or any(pc >= 0x200 for pc in pr)): sys.exit('vu1native.py --vu0: program %s at %03x reaches past VU0 micro memory' % (key, start))
        progs.append([pr, ents, [key]])
    progs = merge_variants(progs, OWN)
    print('recorded inputs %d, programs %d (only runtime-patched branch variants share a slot)' % (len(inputs), len(progs)), flush=True)
    os.makedirs(a.out, exist_ok=True)
    with open(os.path.join(a.out, V + '_programs.log'), 'w') as fh:
        for pr, ents, keys in progs: fh.write('%s pairs %d entries %s inputs %s\n' % (hashlib.sha256(b''.join(b'%03x:%016x;' % (pc, q.raw) for pc, q in sorted(pr.items()))).hexdigest()[:16], len(pr), ','.join('%03x' % e for e in sorted(ents)), ','.join(keys)))
    # every block of the game's ELF (tools: <dump>/static_programs.txt = "<imem key> <hex start,hex start,...>"), one program per unique reachable set, deduplicated by SHA256
    nrec = len(progs)
    static_path = os.path.join(a.dump, 'static_programs.txt'); seen_sha = {}
    slines = [l.split() for l in (open(static_path) if os.path.isfile(static_path) else [])]
    if OWN: slines = [[f[0], t] for f in slines if len(f) == 2 for t in f[1].split(',')]
    if OWN and extra_starts:   # jump targets of static programs that jump: one more single-start line each
        more = []
        for k, t in slines:
            img = open(os.path.join(a.dump, k + '.imem'), 'rb').read()
            more += [[k, '%03x' % x] for x in jr_targets(img, int(t, 16))]
        slines += [f for f in more if f not in slines]   # --own-entries: a cover line with several starts (mkstatic.py) becomes one program per start (same pairs covered, no start as a label)
    for f in slines:
        if len(f) != 2: continue
        imem = open(os.path.join(a.dump, f[0] + '.imem'), 'rb').read(); starts = [int(t, 16) for t in f[1].split(',')]; pr = {}
        for x in starts: pr = {**reachable(imem, x), **pr}
        sha = hashlib.sha256(b''.join(b'%03x:%016x;' % (pc, q.raw) for pc, q in sorted(pr.items()))).digest()
        if OWN: sha = sha + b'%03x' % starts[0] if len(starts) == 1 else sha   # --own-entries: (code, start) is the program
        if sha in seen_sha:   # same code as an earlier static program: a single-start line (mkstatic_entries.py) is one more way in, static programs only
            if len(starts) == 1 and starts[0] not in seen_sha[sha][1]: seen_sha[sha][1].add(starts[0]); insha.update(b'%03x' % starts[0])
            continue
        insha.update(sha); seen_sha[sha] = [pr, set(starts), [f[0]]]; progs.append(seen_sha[sha])
    print('programs after static ELF inputs: %d' % len(progs), flush=True)
    out = []
    out.append('// Generated by MASTER-TOOL-MIRROR/tools/ps2recomp/vu1native.py %s from %d dumped runs: %d VU1 programs as native SIMD C, game-derived (SLUS-21842). Do not edit.' % (VERSION, len(inputs), len(progs)))
    out.append('#include "ps2_vu1_native.h"')
    out.append('#include "nimbus_ps2_vu1_aot.h"')
    if a.fast: out.append('#include "vu1_fast.h"')
    out.append('#pragma GCC diagnostic push')
    out.append('#pragma GCC diagnostic ignored "-Wunused-label"')
    out.append('#pragma GCC diagnostic ignored "-Wunused-variable"')
    out.append('#pragma GCC diagnostic ignored "-Wunused-but-set-variable"')
    out.append('/* the run works on locals; the host NimbusPs2VuRegs is loaded at entry and written back at every exit (MSCNT continues) */')
    out.append('#define VN_ENTER() v4f vf[32], acc; uint16_t vi[16]; float q, p, ii; uint32_t rr, mac, status, clip, nmac, nst, nclip; \\')
    out.append('  vf[0] = (v4f){ 0.0f, 0.0f, 0.0f, 1.0f }; for (int k = 1; k < 32; k++) vf[k] = vn_load(&v->r.vf[k]); acc = vn_load(&v->r.acc); \\')
    out.append('  vi[0] = 0; for (int k = 1; k < 16; k++) vi[k] = v->r.vi[k]; q = vn_bits2f(v->r.q); p = vn_bits2f(v->r.p); ii = vn_bits2f(v->r.i); rr = v->r.r; \\')
    out.append('  mac = v->r.mac; status = v->r.status; clip = v->r.clip; nmac = mac; nst = status; nclip = clip')
    out.append('#define VN_EXIT(NEXT) do { for (int k = 1; k < 32; k++) vn_store(&v->r.vf[k], vf[k]); vn_store(&v->r.acc, acc); for (int k = 1; k < 16; k++) v->r.vi[k] = vi[k]; \\')
    out.append('  v->r.q = vn_f2bits(q); v->r.p = vn_f2bits(p); v->r.i = vn_f2bits(ii); v->r.r = rr; v->r.mac = mac; v->r.status = status; v->r.clip = clip; v->pc = (uint32_t)(NEXT) & 0x7FF; } while (0)')
    fns = []; npairs = 0; nflag = 0; carry_fallback = 0; carried_labels = 0
    # one translation unit per program, written as soon as it is generated (compiled in parallel by the MANIFEST); the macros and includes are shared
    os.makedirs(a.out, exist_ok=True)
    for old in glob.glob(os.path.join(a.out, V + 'n_*.c')): os.unlink(old)
    with open(os.path.join(a.out, V + '_native_common.h'), 'w') as fh: fh.write(tx('\n'.join(out) + '\n'))
    if a.fast:
        fh_src = a.fast_header or os.path.join(os.environ.get('NIMBUS_SOURCE_ROOT', os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')), 'games', 'SLUS21678', 'natives', 'vu1', 'vu1_fast.h')
        if not os.path.isfile(fh_src): sys.exit('vu1native.py: --fast needs %s (use --fast-header)' % fh_src)
        shutil.copy(fh_src, os.path.join(a.out, 'vu1_fast.h'))
    out = ['#include "vu1_native_common.h"']; prog_files = []; protos = []
    # 2026-11-08: a program is offered at every entry any dumped run used that lies inside it (the dump only records the entries it happened to see:
    # entry 000 of the 529-pair character program was missing, so 000 always ran another program and hair / visors / capes came out wrong)
    base_keys = {l.split()[0] for l in open(os.path.join(a.baseline, 'programs.txt')) if l.strip()} if a.baseline else None
    is_base = lambda _k: base_keys is None or any(k in base_keys for k in _k)   # a program with a baseline input keeps the 1.9 rule; a program made only by later captures gets its own entries
    all_entries = set()
    for _p, _e, _k in progs[:nrec]:
        if is_base(_k) and not OWN: all_entries |= set(_e)   # recorded entries only: every label resets the static flag/Q timing, so a static program's thousands of coverage starts must never become labels in a proven program
    progs = [(_p, sorted(set(_e) | ({e for e in all_entries if e in _p} if (i < nrec and is_base(_k)) else set())), _k) for i, (_p, _e, _k) in enumerate(progs)]
    used_fn = set()
    for pairs, entries, keys in progs:
        h = hashlib.sha256(b''.join(b'%03x:%016x;' % (pc, p.raw & (~0x7FF if p.var_branch else ~0)) for pc, p in sorted(pairs.items()))).hexdigest()[:12]
        fn = V + 'n_%s' % h
        if fn in used_fn:   # identical code, different entries (a static program next to a proven one): both stay compiled, never one file over the other
            n = 1
            while '%s_%d' % (fn, n) in used_fn: n += 1
            fn = '%s_%d' % (fn, n)
        used_fn.add(fn)
        needflags = any((p.lop == 'generic' and (p.lo >> 25) in FLAG_READERS) or p.lop == 'fcand' for p in pairs.values() if p.lop != 'loi')
        nflag += needflags
        fast = bool(fast_keys) and any(k in fast_keys for k in keys)
        if fast and needflags and any(p.lop == 'generic' and (p.lo >> 25) in MACSTATUS_READERS for p in pairs.values() if p.lop != 'loi'): fast = False   # a MAC / STATUS reader keeps the reference form (none in BT3)
        with open(os.path.join(a.out, fn + '.c'), 'w') as fh_real:
          class _Tx:
            def write(self, t): fh_real.write(tx(t))
          fh = _Tx()
          if True:
            fh.write('#include "vu1_native_common.h"\n/* program %s: %d pairs, entries %s, flags %s%s */\n' % (h, len(pairs), ' '.join('%03x' % e for e in sorted(entries)), 'read' if needflags else 'unused', ', fast' if fast else ''))
            if not fast:
                if CARRY:
                    g = Gen(fn, pairs, needflags, entries); lines = g.emit(entries)
                    carried_labels += sum(len(v) for v in g.variants.values()); carry_fallback += g.carry_commits
                    fh.write('\n'.join(lines) + '\n')
                else:
                    g = Gen(fn, pairs, needflags, entries)
                    fh.write('\n'.join(g.emit(entries)) + '\n')
            elif not needflags:
                fh.write('\n'.join(Gen(fn, pairs, needflags, entries, fast='x').emit(entries)) + '\n')
            else:   # two lazy-flag forms behind one wrapper: O when the entry STATUS has the sticky Z and S bits (every run after the first FMAC op of the process), F otherwise
                fh.write('\n'.join(Gen(fn + '_o', pairs, needflags, entries, fast='o').emit(entries)) + '\n')
                fh.write('\n'.join(Gen(fn + '_f', pairs, needflags, entries, fast='f').emit(entries)) + '\n')
                fh.write('int %s(Ps2Machine* m, Vu1* v, uint32_t pc0) { return VL_STICKY_OK(v) ? %s_o(m, v, pc0) : %s_f(m, v, pc0); }\n' % (fn, fn, fn))
        prog_files.append(fn + '.c'); protos.append('int %s(Ps2Machine* m, Vu1* v, uint32_t pc0);' % fn)
        fns.append((fn, pairs, entries, h)); npairs += len(pairs)
    if CARRY: print('carry: %d state-specialised label copies, %d edges kept the commit form (more than %d states at one label)' % (carried_labels, carry_fallback, CARRY_COPIES), flush=True)
    out.extend(protos)
    # dispatcher: entry pc, then the words where candidates at that entry differ
    def mword(p): return p.raw & (~0x7FF if p.var_branch else ~0)
    out.append('/* debug/diagnostic view of the compiled programs (vu1diff): pcs/words per program, index of the last program chosen */')
    for i, (fn, pairs, entries, h) in enumerate(fns):
        out.append('static const uint32_t vnd_pcs_%d[] = { %s };' % (i, ', '.join('0x%03x' % pc for pc in sorted(pairs))))
        out.append('static const uint64_t vnd_raw_%d[] = { %s };' % (i, ', '.join('0x%016xull' % pairs[pc].raw for pc in sorted(pairs))))
        out.append('static const uint64_t vnd_msk_%d[] = { %s };' % (i, ', '.join('0x%016xull' % (0xFFFFFFFFFFFFF800 if pairs[pc].var_branch else 0xFFFFFFFFFFFFFFFF) for pc in sorted(pairs))))
    out.append('static uint32_t vn_coverage(const uint32_t* pcs, const uint64_t* raws, const uint64_t* msks, uint32_t n, const uint8_t* I) { uint32_t ok = 0; for (uint32_t k = 0; k < n; k++) { uint64_t w; memcpy(&w, I + 8 * pcs[k], 8); if (((w ^ raws[k]) & msks[k]) == 0) ok++; } return ok; }')
    out.append('typedef struct VnDebugProg { const char* name; uint32_t n; const uint32_t* pcs; const uint64_t* raws; } VnDebugProg;')
    out.append('static const VnDebugProg vnd_progs[] = { %s };' % ', '.join('{ "%s", %d, vnd_pcs_%d, vnd_raw_%d }' % (fn, len(pairs), i, i) for i, (fn, pairs, entries, h) in enumerate(fns)))
    out.append('int nimbus_vu1_native_chosen = -1;')
    out.append('const VnDebugProg* nimbus_vu1_native_debug(uint32_t* n) { *n = %d; return vnd_progs; }' % len(fns))
    # dispatcher: for an entry, the program that matched last time is checked against the WHOLE of VU1 memory; only if it no longer matches are the other programs at that
    # entry counted (the microcode changed). No match = return 3 = the host's hard stop. Never samples, never guesses (2026-11-08).
    by_pc = {}
    for i, (fn, pairs, entries, h) in enumerate(fns):
        for e in entries: by_pc.setdefault(e, []).append(i)
    if not a.fast:
        out.append('typedef struct VnProg { int (*fn)(Ps2Machine*, Vu1*, uint32_t); const uint32_t* pcs; const uint64_t* raws; const uint64_t* msks; uint32_t n; } VnProg;')
        out.append('static const VnProg vnp[] = { %s };' % ', '.join('{ %s, vnd_pcs_%d, vnd_raw_%d, vnd_msk_%d, %d }' % (fn, i, i, i, len(pairs)) for i, (fn, pairs, entries, h) in enumerate(fns)))
    else:
        # --fast: a program is the list of runs of consecutive pairs (compared as one block of micro memory) plus the pairs whose immediate the game patches (compared under their mask)
        rows = []
        for i, (fn, pairs, entries, h) in enumerate(fns):
            plain = sorted(pc for pc in pairs if not pairs[pc].var_branch); masked = sorted(pc for pc in pairs if pairs[pc].var_branch); runs = []
            for pc in plain:
                if runs and runs[-1][-1] + 1 == pc: runs[-1].append(pc)
                else: runs.append([pc])
            allpc = sorted(pairs)   # the words of a run are consecutive in vnd_raw_<i> (sorted by pc), so the ranges point into it: no second copy of the program words
            out.append('static const VnRange vnrg_%d[] = { %s };' % (i, ', '.join('{ 0x%03x, %d, vnd_raw_%d + %d }' % (r[0], len(r), i, allpc.index(r[0])) for r in runs) if runs else '{ 0, 0, 0 }'))
            if masked: out.append('static const VnMasked vnmk_%d[] = { %s };' % (i, ', '.join('{ 0x%03x, 0x%016xull, 0x%016xull }' % (pc, pairs[pc].raw, 0xFFFFFFFFFFFFF800) for pc in masked)))
            rows.append('{ %s, vnrg_%d, %d, %s, %d }' % (fn, i, len(runs), ('vnmk_%d' % i) if masked else '0', len(masked)))
        out.append('typedef struct VnProg { int (*fn)(Ps2Machine*, Vu1*, uint32_t); const VnRange* rng; uint32_t nr; const VnMasked* mk; uint32_t nm; } VnProg;')
        out.append('static const VnProg vnp[] = { %s };' % ', '.join(rows))
    for e in sorted(by_pc): out.append('static const uint16_t vne_%03x[] = { %s };' % (e, ', '.join(str(i) for i in by_pc[e])))
    out.append('static int vn_last[2048];')
    out.append('static int vn_pick(Ps2Machine* m, Vu1* v, const uint8_t* I, uint32_t pc, const uint16_t* c, uint32_t nc) {')
    if not a.fast:
        out.append('  int l = vn_last[pc] - 1; if (l >= 0 && vn_coverage(vnp[l].pcs, vnp[l].raws, vnp[l].msks, vnp[l].n, I) == vnp[l].n) { nimbus_vu1_native_chosen = l; return vnp[l].fn(m, v, pc); }')
        out.append('  int best = -1; for (uint32_t k = 0; k < nc; k++) { const VnProg* p = &vnp[c[k]]; if (vn_coverage(p->pcs, p->raws, p->msks, p->n, I) == p->n) { best = c[k]; break; } }')
    else:   # the same choice (the program that matched last time first, then the candidates in generation order), the test is vl_covered: every pair equal, early exit
        out.append('  int l = vn_last[pc] - 1; if (l >= 0 && vl_covered(I, vnp[l].rng, vnp[l].nr, vnp[l].mk, vnp[l].nm)) { nimbus_vu1_native_chosen = l; return vnp[l].fn(m, v, pc); }')
        out.append('  int best = -1; for (uint32_t k = 0; k < nc; k++) { const VnProg* p = &vnp[c[k]]; if (vl_covered(I, p->rng, p->nr, p->mk, p->nm)) { best = c[k]; break; } }')   # candidates are in generation order: the proven recorded programs before the static ELF ones
    out.append('  if (best < 0) return 3;   /* other code is uploaded here: the host stops loudly, never the wrong program */')
    out.append('  vn_last[pc] = best + 1; nimbus_vu1_native_chosen = best; return vnp[best].fn(m, v, pc);')
    out.append('}')
    if OWN:   # --own-entries: a JR returns 4 with v->pc = its target; the target's own program runs next (bounded)
        out.append('static int native_run1(Ps2Machine* m, Vu1* v, const uint8_t* I, uint32_t pc);')
        out.append('static int native_run(void* mv, void* vv, uint32_t pc, NimbusPs2Vu1AotBail* bail) {')
        out.append('  (void)bail; Ps2Machine* m = (Ps2Machine*)mv; Vu1* v = (Vu1*)vv; const uint8_t* I = m->M + 0x11008000u;')
        out.append('  for (int hop = 0; hop < 4096; hop++) { int r = native_run1(m, v, I, pc); if (r != 4) return r; pc = v->pc; }')
        out.append('  ps2_trap(m, NIMBUS_PS2_TRAP_VU, pc * 8, 0, "VU1 more than 4096 jumps in one run (--own-entries)"); return 1;')
        out.append('}')
        out.append('static int native_run1(Ps2Machine* m, Vu1* v, const uint8_t* I, uint32_t pc) {')
    else:
        out.append('static int native_run(void* mv, void* vv, uint32_t pc, NimbusPs2Vu1AotBail* bail) {')
        out.append('  (void)bail; Ps2Machine* m = (Ps2Machine*)mv; Vu1* v = (Vu1*)vv; const uint8_t* I = m->M + 0x11008000u;')
    out.append('  switch (pc & 0x7FF) {')
    for e in sorted(by_pc): out.append('    case 0x%03x: return vn_pick(m, v, I, 0x%03x, vne_%03x, %d);' % (e, e, e, len(by_pc[e])))
    out.append('    default: break;')
    out.append('  }')
    out.append('  return 3;')
    out.append('}')
    out.append('static uint32_t native_selfcheck(void) { return 0; }')
    out.append('static const NimbusPs2Vu1AotTable k_table = { 2, %d, %d, 0, NIMBUS_PS2_VU1_MODEL_ID, "vu1native.py %s%s %s", native_run, native_selfcheck };'
               % (len(progs), npairs, VERSION, 'f' if a.fast else '', insha.hexdigest()[:16]))
    out.append('const NimbusPs2Vu1AotTable* nimbus_ps2_vu1_aot(void) { return &k_table; }')
    out.append('#pragma GCC diagnostic pop')
    os.makedirs(a.out, exist_ok=True)
    with open(os.path.join(a.out, V + '_native.c'), 'w') as fh: fh.write(tx('\n'.join(out) + '\n'))
    man = os.path.join(a.out, 'MANIFEST.txt')
    names = [l.strip() for l in open(man)] if os.path.exists(man) else []
    if a.vu0: names = [n for n in names if n != 'vu0_native.c' and not n.startswith('vu0n_')] + ['vu0_native.c'] + prog_files
    else: names = [n for n in names if n not in ('vu1_aot.c', 'vu1_native.c') and not n.startswith('vu1n_')] + ['vu1_native.c'] + prog_files
    with open(man, 'w') as fh: fh.write('\n'.join(names) + '\n')
    print('vu1native.py: %d dumped runs -> %d programs, %d pairs (%d programs read flags) -> %s' % (len(inputs), len(progs), npairs, nflag, os.path.join(a.out, V + '_native.c')))
    for fn, pairs, entries, h in sorted(fns, key=lambda t: -len(t[1])):
        nv = sum(1 for p in pairs.values() if p.var_branch)
        print('  %s %4d pairs (%d patched branches) entries %s' % (h, len(pairs), nv, ' '.join('%03x' % e for e in sorted(entries))))


if __name__ == '__main__':
    main()
