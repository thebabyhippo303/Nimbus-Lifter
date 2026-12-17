#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""ps2recomp lifter (Nimbus 1.8, lane CORE): R5900 ELF -> C11 TUs against runtime/nimbus-cpu-ps2/include.

Pipeline: ELF segments + executable sections -> seeds (entry, SEEDS.tsv, every jal target in the text, lui/addiu
code-address constants) -> per-function delay-slot-aware CFG walk (functions end at other function entries = tail calls;
jr jump tables proved by the sltiu/sll/lui/addu/lw pattern) -> C emission (goto labels, explicit fallthrough, budget
decrement per block, budget checks at calls AND loop back-edges, constant-base MMIO rewritten to nimbus_ps2_io_*,
unproven bases range-checked) -> N TUs + dispatch table, MANIFEST.txt, SOURCE.sha256, LIFT-REPORT.json.

Deterministic: every set is sorted before it reaches output; run with PYTHONHASHSEED=0 (the driver re-execs itself if
it is not set). Two runs on the same inputs are byte-identical (checked by tests/test_determinism.sh).
Fail-fast: unknown words in reached code, a branch in a delay slot, or an unsupported mnemonic become loud runtime traps
and are counted in LIFT-REPORT.json; --strict turns any of them into a build failure.
"""
import argparse
import hashlib
import json
import os
import struct
import sys

if os.environ.get("PYTHONHASHSEED") != "0":
    os.environ["PYTHONHASHSEED"] = "0"
    os.execv(sys.executable, [sys.executable] + sys.argv)

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import r5900  # noqa: E402

ENTRY_FUNCTION, ENTRY_AFTER_CALL, ENTRY_BUDGET, ENTRY_JUMP_TABLE, ENTRY_CALLBACK = 1, 2, 4, 8, 16
# NPS2 hooks (lane NET): the instruction after a syscall is a resume point (a thread parked in a blocking syscall restarts from ctx.pc)
ENTRY_AFTER_SYSCALL = 32
LIFTER_VERSION = "ps2-native-r1"
# No game-specific addresses in the standalone lifter. Legacy callbacks
# import their own pinned layout only when one of those switches is set.
BT3_VIEW_ENTRIES = BT3_VIEW_PRE = BT3_VIEW_POST = BT3_HOOK_ENTRIES = ()
BT3_HOOK_TAILS = {}


COST_EXTRA = {"mult": 1, "multu": 1, "mult1": 1, "multu1": 1, "div": 36, "divu": 36, "div1": 36, "divu1": 36,
              "div.s": 6, "sqrt.s": 6, "rsqrt.s": 12, "vdiv": 6, "vsqrt": 6, "vrsqrt": 12}


def U(v):
    return "0x%08xu" % (v & 0xFFFFFFFF)


# ---------------------------------------------------------------- image
class Image(object):
    def __init__(self, path):
        self.data = open(path, "rb").read()
        d = self.data
        if d[:4] != b"\x7fELF" or d[4] != 1 or d[5] != 1:
            raise SystemExit("lift.py: %s is not a 32-bit little-endian ELF" % path)
        self.sha256 = hashlib.sha256(d).hexdigest()
        self.entry = struct.unpack_from("<I", d, 0x18)[0]
        phoff, shoff = struct.unpack_from("<II", d, 0x1C)
        phnum = struct.unpack_from("<H", d, 0x2C)[0]
        shentsize, shnum, shstrndx = struct.unpack_from("<HHH", d, 0x2E)
        self.segs = []
        for i in range(phnum):
            p = struct.unpack_from("<8I", d, phoff + 32 * i)
            if p[0] == 1 and p[4]:
                self.segs.append((p[2], p[1], p[4], p[5]))  # vaddr, off, filesz, memsz
        self.code = []
        secs = []
        for i in range(shnum):
            s = struct.unpack_from("<10I", d, shoff + shentsize * i)
            secs.append(s)
        if secs and shstrndx < len(secs):
            stro = secs[shstrndx][4]
            for s in secs:
                nm = d[stro + s[0]: d.index(b"\0", stro + s[0])].decode("latin-1")
                if s[1] == 1 and (s[2] & 4) and s[5]:     # PROGBITS + SHF_EXECINSTR
                    self.code.append((s[3], s[3] + s[5], nm))
        self.code.sort()
        if not self.code:
            raise SystemExit("lift.py: no executable section headers")

        self.ov = None

    def add_overlay(self, path, base, code_end, extra=()):
        """--overlay (2.1, lane CORE; follows the PSP port's overlay modules, MASTER-TOOL-MIRROR/tools/psprecomp/lift.py + ADR-4): a raw image the
        game loads at a fixed address. Its bytes join the image (word()), its code range joins the code ranges."""
        d = open(path, "rb").read()
        if base & 3 or code_end & 3 or not base < code_end <= base + len(d):
            raise SystemExit("lift.py: --overlay %s: bad base/code end" % path)
        for va, off, fs, ms in self.segs:
            if va < base + len(d) and base < va + ms:
                raise SystemExit("lift.py: --overlay %s overlaps a segment of the main program" % path)
        code = d[:code_end - base]
        h = 0xCBF29CE484222325
        for b in code:
            h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
        self.ov = {"name": os.path.basename(path), "sha256": hashlib.sha256(d).hexdigest(), "base": base, "size": len(d),
                   "lo": base, "hi": code_end, "fnv1a64": h, "code_sha256": hashlib.sha256(code).hexdigest()}
        # 2.2 (--overlay-set FILE:BASE:CODE_END:LO-HI[,LO-HI]): Metrowerks places an overlay's static initialisers after its data (the main
        # program's island 0x5E3A00 is the same thing); they are overlay code too. The identity hash stays over [base, code_end).
        for xl, xh in extra:
            if xl & 3 or xh & 3 or not code_end <= xl < xh <= base + len(d):
                raise SystemExit("lift.py: --overlay-set %s: bad extra code range %08x-%08x" % (path, xl, xh))
        if extra:
            self.ov["extra"] = [tuple(x) for x in extra]
            self.ov["hi_ext"] = max(xh for _, xh in extra)
        self.segs.append((base, len(self.data), len(d), len(d)))
        self.data += d
        self.code.append((base, code_end, "overlay"))
        for xl, xh in extra:
            self.code.append((xl, xh, "overlay"))
        self.code.sort()

    def in_ov(self, a):
        if self.ov is None:
            return False
        return self.ov["lo"] <= a < self.ov["hi"] or any(xl <= a < xh for xl, xh in self.ov.get("extra", ()))

    def in_code(self, a):
        for lo, hi, _ in self.code:
            if lo <= a < hi:
                return True
        return False

    def word(self, a):
        for va, off, fs, ms in self.segs:
            if va <= a and a + 4 <= va + fs:
                return struct.unpack_from("<I", self.data, off + a - va)[0]
        return None


# ---------------------------------------------------------------- discovery
ALWAYS_IF_RS0 = {"bgez", "bgezl", "bgezal", "bgezall", "blez", "blezl"}
NEVER_IF_RS0 = {"bltz", "bltzl", "bltzal", "bltzall", "bgtz", "bgtzl"}


def branch_always(i):
    if i.mnemonic in ("beq", "beql") and i.rs == i.rt:
        return True
    return i.mnemonic in ALWAYS_IF_RS0 and i.rs == 0


def branch_never(i):
    if i.mnemonic in ("bne", "bnel") and i.rs == i.rt:
        return True
    return i.mnemonic in NEVER_IF_RS0 and i.rs == 0


class Func(object):
    def __init__(self, entry):
        self.entry = entry
        self.insns = set()      # executed as normal instructions
        self.leaders = {entry}
        self.extra = set()      # extra dispatch entries inside this function
        self.jumptables = {}    # jr pc -> (table, targets)
        self.backedges = set()
        self.problems = []


class Discovery(object):
    def __init__(self, img, log):
        self.img = img
        self.log = log
        self.cache = {}
        self.funcs = {}
        self.entries = set()
        self.weak_extra = set()
        self.counts = {}
        self.fext = []          # --funcs: sorted (start, end) of the functions whose starts and sizes are known
        self.fstarts = []
        self.interior = {}      # --funcs: known function start -> gap / weak seeds inside its extent (extra entries, not functions)

    def set_funcs(self, rows):
        self.fext = sorted(set((s, s + n) for s, n in rows if n > 0))
        self.fstarts = [s for s, _ in self.fext]

    def extent_of(self, a):
        """the known function whose extent holds a, as (start, end), or None"""
        if not self.fext:
            return None
        import bisect
        k = bisect.bisect_right(self.fstarts, a) - 1
        if k >= 0 and self.fext[k][0] <= a < self.fext[k][1]:
            return self.fext[k]
        return None

    def insn(self, a):
        i = self.cache.get(a)
        if i is None:
            if not self.img.in_code(a):
                return None
            w = self.img.word(a)
            if w is None:
                return None
            i = r5900.decode(w, a)
            self.cache[a] = i
        return i

    # jump tables: lw rX, lo(rB); rB = addu(base_const, sll(index, 2)); bound from sltiu index, N
    def _def(self, reg, a, lo):
        k = a - 4
        while k >= lo:
            i = self.insn(k)
            if i is None or i.kind == "unknown":
                return None
            if reg in r5900.gpr_writes(i):
                return i
            k -= 4
        return None

    def _const(self, d, lo, depth):
        if d is None or depth <= 0:
            return None
        if d.mnemonic == "lui":
            return (d.imm << 16) & 0xFFFFFFFF
        if d.mnemonic in ("addiu", "ori", "daddiu") and d.rs:
            v = self._const(self._def(d.rs, d.pc, lo), lo, depth - 1)
            if v is None:
                return None
            return (v + d.imm) & 0xFFFFFFFF if d.mnemonic != "ori" else v | (d.imm & 0xFFFF)
        return None

    def analyze_jr(self, ins, window=40):
        a = ins.pc
        lo = a - 4 * window
        d = self._def(ins.rs, a, lo)
        if d is None or d.mnemonic != "lw":
            return None
        add = self._def(d.rs, d.pc, lo)
        if add is None or add.mnemonic not in ("addu", "daddu"):
            return None
        base = index = shift_pc = None
        for r in (add.rs, add.rt):
            dd = self._def(r, add.pc, lo)
            if dd is None:
                continue
            if dd.mnemonic == "sll" and dd.sa == 2:
                index, shift_pc = dd.rt, dd.pc
            else:
                v = self._const(dd, lo, 3)
                if v is not None:
                    base = v
        if base is None or (index is None and not self.fext):
            return None
        table = (base + d.imm) & 0xFFFFFFFF
        if index is None:
            return self._jr_by_extent(a, table)   # --funcs: index scaled earlier (no sll next to the load)
        bound = None
        k = shift_pc - 4
        while k >= lo:
            i = self.insn(k)
            if i is None:
                break
            if i.mnemonic == "sltiu" and i.rs == index:
                bound = i.imm & 0xFFFF
                break
            if index in r5900.gpr_writes(i):
                break
            k -= 4
        if bound is None:
            return self._jr_by_extent(a, table)
        targets = []
        for n in range(bound):
            w = self.img.word(table + 4 * n)
            if w is None or not self.img.in_code(w) or (w & 3):
                return self._jr_by_extent(a, table)   # the sltiu found was not this switch's bound
            targets.append(w)
        return (table, targets)

    def _jr_by_extent(self, a, table):
        """--funcs only: a jr table with no usable bound check next to the load. The table is the run of words that point into
        the owning function's own extent (a switch never leaves its function); it must lie outside code and hold two cases or more."""
        ext = self.extent_of(a)
        if ext is None or self.img.in_code(table) or (table & 3):
            return None
        targets = []
        while len(targets) < 4096:
            w = self.img.word(table + 4 * len(targets))
            if w is None or (w & 3) or not (ext[0] <= w < ext[1]) or not self.img.in_code(w):
                break
            targets.append(w)
        if len(targets) < 2:
            return None
        return (table, targets)

    def walk(self, entry):
        f = Func(entry)
        work = [entry]
        img = self.img
        for x in sorted(self.interior.get(entry, ())):
            f.extra.add(x)
            f.leaders.add(x)
            work.append(x)
        while work:
            a = work.pop()
            while True:
                if a in f.insns:
                    break
                if a != entry and a in self.entries:
                    break   # fallthrough into another function: tail call, emitted at the predecessor
                i = self.insn(a)
                if i is None:
                    f.problems.append((a, "out-of-code"))
                    break
                f.insns.add(a)
                if i.kind == "unknown":
                    f.problems.append((a, "unknown"))
                    break
                if not r5900.is_control(i):
                    a += 4
                    continue
                s = self.insn(a + 4)
                if s is None or s.kind == "unknown":
                    f.problems.append((a + 4, "slot-unknown"))
                    break
                if s.delay_slot:
                    f.problems.append((a, "ds-branch"))
                    break
                mn = i.mnemonic
                nxt = a + 8

                def edge(t):
                    if t != entry and t in self.entries:
                        return
                    if not img.in_code(t):
                        f.problems.append((a, "branch-out 0x%08x" % t))
                        return
                    if t <= a:
                        f.backedges.add(t)
                    if t not in f.leaders:
                        f.leaders.add(t)
                    if t not in f.insns:
                        work.append(t)

                if i.kind == "branch":
                    if mn in r5900.LINK_BRANCHES:
                        f.leaders.add(nxt)
                        work.append(nxt)
                        break
                    if not branch_never(i):
                        edge(i.target)
                    if not branch_always(i):
                        edge(nxt)
                    break
                if mn == "j":
                    edge(i.target)
                    break
                if mn in ("jal", "jalr"):
                    f.leaders.add(nxt)
                    work.append(nxt)
                    break
                if mn == "jr":
                    if i.rs != 31:
                        jt = self.analyze_jr(i)
                        if jt:
                            f.jumptables[a] = jt
                            for t in jt[1]:
                                edge(t)
                    break
                f.problems.append((a, "unhandled-control %s" % mn))
                break
        return f

    def _to_interior(self, cand):
        """--funcs: of the candidate seeds, those strictly inside a known function's extent become that function's interior
        entries; the rest are returned (new functions, as without --funcs)."""
        rest = set()
        for v in sorted(cand):
            ext = self.extent_of(v)
            if ext is not None and v != ext[0] and ext[0] in self.entries:
                self.interior.setdefault(ext[0], set()).add(v)
            else:
                rest.add(v)
        return rest

    def _jt_extent(self, f, pc):
        i = self.insn(pc)
        save = self.fext
        self.fext = []
        try:
            return self.analyze_jr(i) is None
        finally:
            self.fext = save

    def run(self, seeds):
        """Fixed-point discovery (CORE 1.8 run 2): jal targets, weak lui+addiu/ori code constants and gap seeds are repeated
        until nothing new appears. Run 1 did each weak/gap pass once (gap: 8 rounds), which missed chains of state functions
        that are only named by lui/addiu inside other pointer-only functions (IW 0x002b01e0: NO_ENTRY at Load Game)."""
        img = self.img
        pending = sorted(set(a for a in seeds if img.in_code(a) and not a & 3))
        self.entries = set(pending)
        # every jal target in the text (linear sweep; text is code-only for Metrowerks PS2 ELFs)
        for lo, hi, _ in img.code:
            for a in range(lo, hi, 4):
                w = img.word(a)
                if w is not None and (w >> 26) == 3:
                    t = ((a + 4) & 0xF0000000) | ((w & 0x03FFFFFF) << 2)
                    if img.in_code(t):
                        self.entries.add(t)
        def walk_all():
            # a walk stops at other entries, so every round re-walks everything (no cache)
            self.funcs = {}
            for e in sorted(self.entries):
                self.funcs[e] = self.walk(e)

        rounds = 0
        weak_new_total, gap_total = set(), 0
        weak_extra = set()
        for outer in range(256):
            before = len(self.entries) + sum(len(v) for v in self.interior.values())
            # jal / branch-and-link discovery to a fixed point
            changed = True
            while changed:
                rounds += 1
                changed = False
                walk_all()
                new = set()
                for e in sorted(self.funcs):
                    f = self.funcs[e]
                    for a in sorted(f.insns):
                        i = self.insn(a)
                        if i is None:
                            continue
                        if (i.mnemonic == "jal" or i.mnemonic in r5900.LINK_BRANCHES) and img.in_code(i.target):
                            if i.target not in self.entries:
                                new.add(i.target)
                if new:
                    self.entries |= new
                    changed = True
            # weak: lui+addiu/ori code-address constants in walked code (function pointers: threads, handlers, callbacks)
            owner = {}
            for e in sorted(self.funcs):
                for a in self.funcs[e].insns:
                    owner.setdefault(a, e)
            weak_new = set()
            for e in sorted(self.funcs):
                f = self.funcs[e]
                for a in sorted(f.insns):
                    i = self.insn(a)
                    if i.mnemonic in ("addiu", "ori") and i.rs:
                        v = self._const(i, a - 64, 3)
                        if v is not None and img.in_code(v) and not v & 3 and v not in self.entries:
                            if v in owner:
                                weak_extra.add(v)
                            else:
                                weak_new.add(v)
            if self.fext:
                weak_new = self._to_interior(weak_new)
            if weak_new:
                self.entries |= weak_new
                weak_new_total |= weak_new
                walk_all()
            elif self.fext:
                walk_all()
            # gap seeds: code that no function reaches but that starts right after an unconditional transfer (+ its slot and
            # nop padding) is a function reached only through computed pointers (seen at run time as NO_ENTRY otherwise)
            covered = set()
            for e in self.funcs:
                f = self.funcs[e]
                covered |= f.insns
                covered |= set(a + 4 for a in f.insns if r5900.is_control(self.insn(a)))
            gaps = set()
            for lo, hi, _ in img.code:
                a = lo
                while a < hi:
                    if a in covered or a in self.entries:
                        a += 4
                        continue
                    i = self.insn(a)
                    if i is None or i.kind == "unknown" or i.mnemonic == "nop":
                        a += 4
                        continue
                    k = a - 4
                    while k >= lo and self.insn(k) is not None and self.insn(k).mnemonic == "nop" and k not in covered:
                        k -= 4
                    p = self.insn(k - 4) if k - 4 >= lo else None
                    if p is not None and (k in covered or k - 4 in covered) and (
                            (p.mnemonic == "jr") or p.mnemonic == "j" or (p.kind == "branch" and branch_always(p))):
                        gaps.add(a)
                    a += 4
            if self.fext:
                gaps = self._to_interior(gaps)
            if gaps:
                gap_total += len(gaps)
                self.entries |= gaps
            if len(self.entries) + sum(len(v) for v in self.interior.values()) == before:
                break
        else:
            raise SystemExit("lift.py: discovery did not reach a fixed point in 256 rounds")
        walk_all()
        owner = {}
        for e in sorted(self.funcs):
            for a in self.funcs[e].insns:
                owner.setdefault(a, e)
        for v in sorted(weak_extra):
            if v in self.entries:
                continue
            e = owner.get(v)
            if e is not None:
                self.funcs[e].extra.add(v)
                self.funcs[e].leaders.add(v)
        if self.fext:
            self.counts["interior_entries"] = sum(len(v) for v in self.interior.values())
            self.counts["jumptables_by_extent"] = len([1 for f in self.funcs.values() for pc in f.jumptables if self._jt_extent(f, pc)])
        self.counts["discovery_rounds"] = rounds
        self.counts["discovery_outer_rounds"] = outer + 1
        self.counts["gap_function_seeds"] = gap_total
        self.counts["weak_function_seeds"] = len(weak_new_total)
        self.counts["weak_extra_entries"] = len(weak_extra)
        self.counts["functions"] = len(self.funcs)


# ---------------------------------------------------------------- emission
PREAMBLE = r'''// Generated by MASTER-TOOL-MIRROR/tools/ps2recomp/lift.py (Nimbus 1.8, %(ver)s). Game-derived: never commit. Do not edit.
#include <stdint.h>
#include <string.h>
#include "nimbus_ps2_ctx.h"
#include "nimbus_ps2_lift.h"
#include "nimbus_ps2_math.h"
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "generated PS2 code assumes a little-endian host"
#endif
#define FN(n) void n(NimbusPs2Ctx* restrict c)
#define TAIL(fn) __attribute__((musttail)) return fn(c)
#define ADDR(a) (M + ((uint32_t)(a) & 0x7FFFFFFFu))
#define ADDRQ(a) (M + ((uint32_t)(a) & 0x7FFFFFF0u))
/* Unwind protocol: the runtime stops/redirects a thread by changing c->pc (NIMBUS_PS2_PC_HALT on stop); every resume
 * point compares c->pc with the address it expects and returns on a mismatch, unwinding to the thread's dispatch loop. */
#define TRAPX(k, at, w) do { c->pc = (at); nimbus_ps2_trap(c, (k), (at), (w)); return; } while (0)
#define CHECK(R) do { if (__builtin_expect(c->budget <= 0, 0)) { c->pc = (R); nimbus_ps2_budget_expired(c); if (c->pc != (R)) return; } } while (0)
#define BACK(R) CHECK(R)
#define CALLED(A) do { if (__builtin_expect(c->pc != (A), 0)) return; } while (0)
#define G32(n) (c->r[n].u32[0])
#define GS32(n) (c->r[n].s32[0])
#define G64(n) (c->r[n].u64[0])
#define GS64(n) (c->r[n].s64[0])
#define S32(n, v) (c->r[n].s64[0] = (int64_t)(int32_t)(uint32_t)(v))
#define S64(n, v) (c->r[n].u64[0] = (uint64_t)(v))
#define FCC 0x00800000u
static inline uint32_t LD32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static inline uint64_t LD64(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v; }
static inline uint16_t LD16(const uint8_t* p) { uint16_t v; memcpy(&v, p, 2); return v; }
static inline void ST32(uint8_t* p, uint32_t v) { memcpy(p, &v, 4); }
static inline void ST64(uint8_t* p, uint64_t v) { memcpy(p, &v, 8); }
static inline void ST16(uint8_t* p, uint16_t v) { memcpy(p, &v, 2); }
#define IO(a) __builtin_expect(NIMBUS_PS2_IS_IO(a), 0)
//EE-ONLY-BEGIN
/* CORE run 4 (FPS lever): COP2 macro ops with a compile-time word fold to the one op (same body as the runtime's nimbus_ps2_vu0).
 * -DNIMBUS_PS2_VU0_CALL = old path (out-of-line call that decodes the word at run time). */
#if defined(NIMBUS_PS2_VU0_CALL)
#define VU0I(c, w, p) nimbus_ps2_vu0(c, w, p)
#else
#include "nimbus_ps2_vu0_impl.h"
#define VU0I(c, w, p) nimbus_ps2_vu0_body(c, w, p)
#endif
#if defined(NIMBUS_PS2_MMI_CALL)
#define MMII(c, w, p) nimbus_ps2_mmi(c, w, p)
#else
#include "nimbus_ps2_mmi_impl.h"
#define MMII(c, w, p) nimbus_ps2_mmi_body(c, w, p)
#endif
//EE-ONLY-END
/* checked accessors: the base register is not proven RAM, so EE I/O / GS / VU / BIOS addresses go to the HLE */
static inline uint32_t R8(NimbusPs2Ctx* c, uint32_t a) { return IO(a) ? nimbus_ps2_io_r8(c, a) : *(c->mem + (a & 0x7FFFFFFFu)); }
static inline uint32_t R16(NimbusPs2Ctx* c, uint32_t a) { return IO(a) ? nimbus_ps2_io_r16(c, a) : LD16(c->mem + (a & 0x7FFFFFFFu)); }
static inline uint32_t R32(NimbusPs2Ctx* c, uint32_t a) { return IO(a) ? nimbus_ps2_io_r32(c, a) : LD32(c->mem + (a & 0x7FFFFFFFu)); }
static inline uint64_t R64(NimbusPs2Ctx* c, uint32_t a) { return IO(a) ? nimbus_ps2_io_r64(c, a) : LD64(c->mem + (a & 0x7FFFFFFFu)); }
static inline void R128(NimbusPs2Ctx* c, uint32_t a, NimbusPs2Reg128* o) { a &= ~15u; if (IO(a)) nimbus_ps2_io_r128(c, a, o); else memcpy(o, c->mem + (a & 0x7FFFFFFFu), 16); }
static inline void W8(NimbusPs2Ctx* c, uint32_t a, uint32_t v) { if (IO(a)) nimbus_ps2_io_w8(c, a, v); else *(c->mem + (a & 0x7FFFFFFFu)) = (uint8_t)v; }
static inline void W16(NimbusPs2Ctx* c, uint32_t a, uint32_t v) { if (IO(a)) nimbus_ps2_io_w16(c, a, v); else ST16(c->mem + (a & 0x7FFFFFFFu), (uint16_t)v); }
static inline void W32(NimbusPs2Ctx* c, uint32_t a, uint32_t v) { if (IO(a)) nimbus_ps2_io_w32(c, a, v); else ST32(c->mem + (a & 0x7FFFFFFFu), v); }
static inline void W64(NimbusPs2Ctx* c, uint32_t a, uint64_t v) { if (IO(a)) nimbus_ps2_io_w64(c, a, v); else ST64(c->mem + (a & 0x7FFFFFFFu), v); }
static inline void W128(NimbusPs2Ctx* c, uint32_t a, const NimbusPs2Reg128* v) { a &= ~15u; if (IO(a)) nimbus_ps2_io_w128(c, a, v); else memcpy(c->mem + (a & 0x7FFFFFFFu), v, 16); }
/* unaligned word/dword pieces (lwl/lwr/swl/swr/ldl/ldr/sdl/sdr): RAM only (an I/O address traps in the accessor) */
static inline uint32_t P_LWL(NimbusPs2Ctx* c, uint32_t a, uint32_t rt) { uint32_t w = R32(c, a & ~3u); unsigned s = 8u * (3u - (a & 3u)); return s ? ((w << s) | (rt & ((1u << s) - 1u))) : w; }
static inline uint32_t P_LWR(NimbusPs2Ctx* c, uint32_t a, uint32_t rt) { uint32_t w = R32(c, a & ~3u); unsigned s = 8u * (a & 3u); return s ? ((w >> s) | (rt & ~(0xFFFFFFFFu >> s))) : w; }
static inline void P_SWL(NimbusPs2Ctx* c, uint32_t a, uint32_t rt) { uint32_t w = R32(c, a & ~3u); unsigned s = 8u * (3u - (a & 3u)); W32(c, a & ~3u, s ? ((w & ~(0xFFFFFFFFu >> s)) | (rt >> s)) : rt); }
static inline void P_SWR(NimbusPs2Ctx* c, uint32_t a, uint32_t rt) { uint32_t w = R32(c, a & ~3u); unsigned s = 8u * (a & 3u); W32(c, a & ~3u, s ? ((w & ((1u << s) - 1u)) | (rt << s)) : rt); }
static inline uint64_t P_LDL(NimbusPs2Ctx* c, uint32_t a, uint64_t rt) { uint64_t w = R64(c, a & ~7u); unsigned s = 8u * (7u - (a & 7u)); return s ? ((w << s) | (rt & ((1ull << s) - 1ull))) : w; }
static inline uint64_t P_LDR(NimbusPs2Ctx* c, uint32_t a, uint64_t rt) { uint64_t w = R64(c, a & ~7u); unsigned s = 8u * (a & 7u); return s ? ((w >> s) | (rt & ~(~0ull >> s))) : w; }
static inline void P_SDL(NimbusPs2Ctx* c, uint32_t a, uint64_t rt) { uint64_t w = R64(c, a & ~7u); unsigned s = 8u * (7u - (a & 7u)); W64(c, a & ~7u, s ? ((w & ~(~0ull >> s)) | (rt >> s)) : rt); }
static inline void P_SDR(NimbusPs2Ctx* c, uint32_t a, uint64_t rt) { uint64_t w = R64(c, a & ~7u); unsigned s = 8u * (a & 7u); W64(c, a & ~7u, s ? ((w & ((1ull << s) - 1ull)) | (rt << s)) : rt); }
static inline void P_DIV(NimbusPs2Ctx* c, uint32_t a, uint32_t b) {
  int32_t x = (int32_t)a, y = (int32_t)b, lo, hi;
  if (y == 0) { lo = x < 0 ? 1 : -1; hi = x; } else if (x == INT32_MIN && y == -1) { lo = x; hi = 0; } else { lo = x / y; hi = x % y; }
  c->lo.s64[0] = lo; c->hi.s64[0] = hi; }
static inline void P_DIVU(NimbusPs2Ctx* c, uint32_t a, uint32_t b) {
  if (b == 0) { c->lo.s64[0] = -1; c->hi.s64[0] = (int32_t)a; return; }
  c->lo.s64[0] = (int32_t)(a / b); c->hi.s64[0] = (int32_t)(a % b); }
static inline void P_MULT(NimbusPs2Ctx* c, uint64_t p) { c->lo.s64[0] = (int32_t)(uint32_t)p; c->hi.s64[0] = (int32_t)(uint32_t)(p >> 32); }
uint32_t nimbus_ps2_cpcond0(NimbusPs2Ctx* c);
uint32_t nimbus_ps2_eret(NimbusPs2Ctx* c, uint32_t pc);
'''


class Emitter(object):
    def __init__(self, img, disc, prefix="fn"):
        self.img = img
        self.d = disc
        self.prefix = prefix
        self.bt3_hooks = False
        self.bt3_view = False
        self.counts = {"instructions": 0, "blocks": 0, "direct_calls": 0, "dispatch_calls": 0, "tail_calls": 0,
                       "jumptables": 0, "backedge_checks": 0, "call_checks": 0, "io_static": 0, "io_checked": 0,
                       "ram_direct": 0, "trap_unsupported": 0, "trap_ds_branch": 0, "trap_unknown": 0,
                       "break_sites": 0, "syscall_sites": 0}
        self.entries = {}   # addr -> (kind bits, fn name)
        self.trap_records = []
        self.trace = False        # --hand (2.1, NATIVE lane): emit the instrumented twin fx_X (memory-touch and block hooks); off = unchanged text
        self.blocks_out = None    # --hand: a list collects (label, cost, successors) per emitted block; emission is unchanged
        self.call_sym = None      # --hand: {callee address: symbol} for direct calls of an instrumented twin (traced callee copies fz_Y)
        self.trace_charge = False # --hand: trace a callee copy: its blocks report their charge (HYK) instead of a block index (HYB)

    def sym(self, e):
        return "%s_%08x" % (self.prefix, e)

    def add_entry(self, fx, a, kind):
        fx.ents[a] = fx.ents.get(a, 0) | kind

    # ---- constant tracking inside a block (for MMIO rewriting) ----
    def const_step(self, consts, i):
        mn = i.mnemonic
        w = r5900.gpr_writes(i)
        val = None
        if mn == "lui":
            val = (i.imm << 16) & 0xFFFFFFFF
        elif mn in ("addiu", "daddiu") and (i.rs in consts or i.rs == 0):
            val = ((consts.get(i.rs, 0)) + i.imm) & 0xFFFFFFFF
        elif mn == "ori" and (i.rs in consts or i.rs == 0):
            val = consts.get(i.rs, 0) | (i.imm & 0xFFFF)
        ram = consts.get("ram")
        src = None
        if RAM_PROV and mn in ("daddu", "addu", "or") and i.rd != 0:
            # CORE run 5 (doc 8 #9): exact register copy (move rd, rs) of a RAM-proven base keeps the proof
            if i.rt == 0 and (i.rs in (28, 29) or (ram and i.rs in ram)): src = i.rs
            elif i.rs == 0 and (i.rt in (28, 29) or (ram and i.rt in ram)): src = i.rt
        for r in w:
            consts.pop(r, None)
            if ram: ram.discard(r)
        if val is not None and w:
            consts[list(w)[0]] = val
        if src is not None:
            consts.setdefault("ram", set()).add(i.rd)

    def ea_kind(self, consts, i):
        """('const', addr) | ('ram', None) | ('check', None)"""
        if i.rs in consts or i.rs == 0:
            return ("const", (consts.get(i.rs, 0) + i.imm) & 0xFFFFFFFF)
        if i.rs in (28, 29):
            return ("ram", None)
        if RAM_PROV and i.rs in consts.get("ram", ()):
            self.counts["ram_prov"] = self.counts.get("ram_prov", 0) + 1
            return ("ram", None)
        return ("check", None)

    def mem(self, consts, i):
        r = self._mem(consts, i)
        if self.trace and r is not None and not r.startswith("/*"):
            r = self.trace_mem(consts, i) + " " + r   # --hand: the access is announced before it happens (registers as before it)
        return r

    def trace_mem(self, consts, i):
        """--hand (2.1, NATIVE lane): the memory-touch hook of the instrumented twin fx_X: HYT(c, address, bytes, kind 0 load / 1 store /
        2 read-modify-write) with the address the access below uses (the aligned word / dword / quadword for lwl..sdr and lq / sq)."""
        mn = i.mnemonic
        ea = U((consts.get(i.rs, 0) + i.imm) & 0xFFFFFFFF) if (i.rs in consts or i.rs == 0) else "(G32(%d) + %s)" % (i.rs, U(i.imm))
        plain = {"lb": (1, 0), "lbu": (1, 0), "lh": (2, 0), "lhu": (2, 0), "lw": (4, 0), "lwu": (4, 0), "ld": (8, 0), "lwc1": (4, 0),
                 "sb": (1, 1), "sh": (2, 1), "sw": (4, 1), "sd": (8, 1), "swc1": (4, 1)}
        if mn in plain:
            return "HYT(c, %s, %du, %d);" % (ea, plain[mn][0], plain[mn][1])
        masked = {"lq": (15, 16, 0), "lqc2": (15, 16, 0), "sq": (15, 16, 1), "sqc2": (15, 16, 1), "lwl": (3, 4, 0), "lwr": (3, 4, 0),
                  "swl": (3, 4, 2), "swr": (3, 4, 2), "ldl": (7, 8, 0), "ldr": (7, 8, 0), "sdl": (7, 8, 2), "sdr": (7, 8, 2)}
        if mn in masked:
            m, n, k = masked[mn]
            return "HYT(c, (%s) & ~%du, %du, %d);" % (ea, m, n, k)
        return "HYT_UNKNOWN(c, %s);" % U(i.pc)

    def _mem(self, consts, i):
        mn, s, t = i.mnemonic, i.rs, i.rt
        ea = "(G32(%d) + %s)" % (s, U(i.imm))
        kind, cval = self.ea_kind(consts, i)
        io = kind == "const" and r5900_is_io(cval)
        if kind == "const":
            ea = U(cval)
            if io:
                self.counts["io_static"] += 1
            else:
                self.counts["ram_direct"] += 1
        elif kind == "ram":
            self.counts["ram_direct"] += 1
        else:
            self.counts["io_checked"] += 1
        direct = kind == "ram" or (kind == "const" and not io)
        sized = {"lb": 8, "lbu": 8, "lh": 16, "lhu": 16, "lw": 32, "lwu": 32, "ld": 64,
                 "sb": 8, "sh": 16, "sw": 32, "sd": 64, "lwc1": 32, "swc1": 32}
        if mn in ("lb", "lbu", "lh", "lhu", "lw", "lwu", "ld", "lwc1"):
            n = sized[mn]
            if direct:
                rd = {8: "(uint32_t)*ADDR(%s)", 16: "(uint32_t)LD16(ADDR(%s))", 32: "LD32(ADDR(%s))", 64: "LD64(ADDR(%s))"}[n] % ea
            elif io:
                rd = "nimbus_ps2_io_r%d(c, %s)" % (n, ea)
            else:
                rd = "R%d(c, %s)" % (n, ea)
            if mn == "lwc1":
                return "c->f[%d] = %s;" % (t, rd)
            if t == 0:
                return "(void)(%s);" % rd if not direct else "/* %s $zero */" % mn
            if mn == "lb":
                return "S32(%d, (int32_t)(int8_t)%s);" % (t, rd)
            if mn == "lh":
                return "S32(%d, (int32_t)(int16_t)%s);" % (t, rd)
            if mn == "lw":
                return "S32(%d, %s);" % (t, rd)
            return "S64(%d, (uint64_t)%s);" % (t, rd)
        if mn in ("sb", "sh", "sw", "sd", "swc1"):
            n = sized[mn]
            v = "c->f[%d]" % t if mn == "swc1" else ("G64(%d)" % t if n == 64 else "G32(%d)" % t)
            if direct:
                return {8: "*ADDR(%s) = (uint8_t)%s;", 16: "ST16(ADDR(%s), (uint16_t)%s);", 32: "ST32(ADDR(%s), %s);",
                        64: "ST64(ADDR(%s), %s);"}[n] % (ea, v)
            if io:
                return "nimbus_ps2_io_w%d(c, %s, %s);" % (n, ea, v)
            return "W%d(c, %s, %s);" % (n, ea, v)
        if mn in ("lq", "lqc2"):
            dst = ("c->r[%d]" % t) if mn == "lq" else ("c->vu0.vf[%d]" % t)
            if t == 0:
                return "{ NimbusPs2Reg128 q_; R128(c, %s, &q_); (void)q_; }" % ea if not direct else "/* %s to 0 */" % mn
            if direct:
                return "memcpy(&%s, ADDRQ(%s), 16);" % (dst, ea)
            if io:
                return "nimbus_ps2_io_r128(c, %s & ~15u, &%s);" % (ea, dst)
            return "R128(c, %s, &%s);" % (ea, dst)
        if mn in ("sq", "sqc2"):
            src = ("c->r[%d]" % t) if mn == "sq" else ("c->vu0.vf[%d]" % t)
            if direct:
                return "memcpy(ADDRQ(%s), &%s, 16);" % (ea, src)
            if io:
                return "nimbus_ps2_io_w128(c, %s & ~15u, &%s);" % (ea, src)
            return "W128(c, %s, &%s);" % (ea, src)
        if mn in ("lwl", "lwr"):
            return ("S32(%d, P_%s(c, %s, G32(%d)));" % (t, mn.upper(), ea, t)) if t else "/* %s $0 */" % mn
        if mn in ("swl", "swr"):
            return "P_%s(c, %s, G32(%d));" % (mn.upper(), ea, t)
        if mn in ("ldl", "ldr"):
            return ("S64(%d, P_%s(c, %s, G64(%d)));" % (t, mn.upper(), ea, t)) if t else "/* %s $0 */" % mn
        if mn in ("sdl", "sdr"):
            return "P_%s(c, %s, G64(%d));" % (mn.upper(), ea, t)
        return None

    def unsupported(self, i, why):
        self.counts["trap_unsupported"] += 1
        self.trap_records.append({"address": "%08x" % i.pc, "word": "%08x" % i.word, "mnemonic": i.mnemonic, "reason": why})
        return "TRAPX(NIMBUS_PS2_TRAP_UNSUPPORTED, %s, %s); /* %s */" % (U(i.pc), U(i.word), why)

    def insn(self, consts, i):
        mn, k = i.mnemonic, i.kind
        s, t, d, sa, imm = i.rs, i.rt, i.rd, i.sa, i.imm
        P, W = U(i.pc), U(i.word)
        out = self._insn(consts, i, mn, k, s, t, d, sa, imm, P, W)
        self.const_step(consts, i)
        return out

    def _insn(self, consts, i, mn, k, s, t, d, sa, imm, P, W):
        if k == "nop" or mn in ("nop", "sync", "pref", "cache"):
            return "/* %s */" % mn
        if k == "unknown":
            self.counts["trap_unknown"] += 1
            return self.unsupported(i, "unknown word")
        if mn == "syscall":
            self.counts["syscall_sites"] += 1
            return "c->pc = %s; if (nimbus_ps2_syscall(c, %s) != NIMBUS_PS2_RUN || c->pc != %s) return;" % (U(i.pc + 4), P, U(i.pc + 4))
        if mn == "break":
            self.counts["break_sites"] += 1
            return "TRAPX(NIMBUS_PS2_TRAP_BREAK, %s, %s);" % (P, W)
        if mn in ("teq", "tne", "tge", "tgeu", "tlt", "tltu"):
            cond = {"teq": "G64(%d) == G64(%d)", "tne": "G64(%d) != G64(%d)", "tge": "GS64(%d) >= GS64(%d)",
                    "tgeu": "G64(%d) >= G64(%d)", "tlt": "GS64(%d) < GS64(%d)", "tltu": "G64(%d) < G64(%d)"}[mn] % (s, t)
            return "if (%s) TRAPX(NIMBUS_PS2_TRAP_CONDITIONAL, %s, %s);" % (cond, P, W)
        if mn in ("teqi", "tnei", "tgei", "tgeiu", "tlti", "tltiu"):
            v = "(int64_t)%d" % imm
            cond = {"teqi": "GS64(%d) == %s", "tnei": "GS64(%d) != %s", "tgei": "GS64(%d) >= %s",
                    "tgeiu": "G64(%d) >= (uint64_t)%s", "tlti": "GS64(%d) < %s", "tltiu": "G64(%d) < (uint64_t)%s"}[mn] % (s, v)
            return "if (%s) TRAPX(NIMBUS_PS2_TRAP_CONDITIONAL, %s, %s);" % (cond, P, W)
        if k == "cop0":
            if COP0_FAST and not IOP_MODE:   # CORE run 5 (doc 8 #8): specialised entries for the hot EIntr/DIntr pair (no decode switch)
                if mn == "mfc0" and d == 12:
                    return ("S32(%d, nimbus_ps2_mfc0_status(c));" % t) if t else "(void)nimbus_ps2_mfc0_status(c);"
                if mn == "ei":
                    return "nimbus_ps2_cop0_ei(c); /* ei */"
                if mn == "di":
                    return "nimbus_ps2_cop0_di(c); /* di */"
            if mn == "mfc0":
                return ("S32(%d, nimbus_ps2_mfc0(c, %d, %s));" % (t, d, P)) if t else "(void)nimbus_ps2_mfc0(c, %d, %s);" % (d, P)
            if mn == "mtc0":
                return "nimbus_ps2_mtc0(c, %d, G32(%d), %s);" % (d, t, P)
            if mn == "eret":
                return "c->pc = nimbus_ps2_eret(c, %s); TAIL(nimbus_ps2_game_dispatch); /* eret */" % P
            return "nimbus_ps2_cop0_op(c, %s, %s); /* %s */" % (W, P, mn)
        if k in ("mem", "mem128") or mn in ("lwc1", "swc1", "lqc2", "sqc2"):
            if mn == "qmfc2":
                return ("c->r[%d] = c->vu0.vf[%d];" % (t, d)) if t else "/* qmfc2 $0 */"
            if mn == "qmtc2":
                return ("c->vu0.vf[%d] = c->r[%d];" % (d, t)) if d else "/* qmtc2 vf0 */"
            r = self.mem(consts, i)
            if r is not None:
                return r
            return self.unsupported(i, "memory op %s" % mn)

        def w32(reg, expr):
            return "S32(%d, %s);" % (reg, expr) if reg else "/* %s to $0 */" % mn

        def w64(reg, expr):
            return "S64(%d, %s);" % (reg, expr) if reg else "/* %s to $0 */" % mn

        if mn == "addu":
            return w32(d, "G32(%d) + G32(%d)" % (s, t))
        if mn == "addiu":
            return w32(t, "G32(%d) + %s" % (s, U(imm)))
        if mn == "subu":
            return w32(d, "G32(%d) - G32(%d)" % (s, t))
        if mn in ("add", "addi", "sub"):
            b = "GS32(%d)" % t if mn != "addi" else "(int32_t)%d" % imm
            dst = t if mn == "addi" else d
            op = "__builtin_sub_overflow" if mn == "sub" else "__builtin_add_overflow"
            return ("{ int32_t o_; if (%s(GS32(%d), %s, &o_)) TRAPX(NIMBUS_PS2_TRAP_OVERFLOW, %s, %s); %s }"
                    % (op, s, b, P, W, w32(dst, "(uint32_t)o_")))
        if mn in ("dadd", "daddi", "dsub"):
            b = "GS64(%d)" % t if mn != "daddi" else "(int64_t)%d" % imm
            dst = t if mn == "daddi" else d
            op = "__builtin_sub_overflow" if mn == "dsub" else "__builtin_add_overflow"
            return ("{ int64_t o_; if (%s(GS64(%d), %s, &o_)) TRAPX(NIMBUS_PS2_TRAP_OVERFLOW, %s, %s); %s }"
                    % (op, s, b, P, W, w64(dst, "(uint64_t)o_")))
        if mn == "daddu":
            return w64(d, "G64(%d) + G64(%d)" % (s, t))
        if mn == "daddiu":
            return w64(t, "G64(%d) + (uint64_t)(int64_t)%d" % (s, imm))
        if mn == "dsubu":
            return w64(d, "G64(%d) - G64(%d)" % (s, t))
        if mn in ("and", "or", "xor"):
            return w64(d, "G64(%d) %s G64(%d)" % (s, {"and": "&", "or": "|", "xor": "^"}[mn], t))
        if mn == "nor":
            return w64(d, "~(G64(%d) | G64(%d))" % (s, t))
        if mn in ("andi", "ori", "xori"):
            return w64(t, "G64(%d) %s 0x%xull" % (s, {"andi": "&", "ori": "|", "xori": "^"}[mn], imm & 0xFFFF))
        if mn == "lui":
            return w32(t, U(imm << 16))
        if mn == "slt":
            return w64(d, "(uint64_t)(GS64(%d) < GS64(%d))" % (s, t))
        if mn == "sltu":
            return w64(d, "(uint64_t)(G64(%d) < G64(%d))" % (s, t))
        if mn == "slti":
            return w64(t, "(uint64_t)(GS64(%d) < (int64_t)%d)" % (s, imm))
        if mn == "sltiu":
            return w64(t, "(uint64_t)(G64(%d) < (uint64_t)(int64_t)%d)" % (s, imm))
        if mn == "sll":
            return w32(d, "G32(%d) << %d" % (t, sa))
        if mn == "srl":
            return w32(d, "G32(%d) >> %d" % (t, sa))
        if mn == "sra":
            return w32(d, "(uint32_t)(GS32(%d) >> %d)" % (t, sa))
        if mn == "sllv":
            return w32(d, "G32(%d) << (G32(%d) & 31u)" % (t, s))
        if mn == "srlv":
            return w32(d, "G32(%d) >> (G32(%d) & 31u)" % (t, s))
        if mn == "srav":
            return w32(d, "(uint32_t)(GS32(%d) >> (G32(%d) & 31u))" % (t, s))
        if mn == "dsll":
            return w64(d, "G64(%d) << %d" % (t, sa))
        if mn == "dsrl":
            return w64(d, "G64(%d) >> %d" % (t, sa))
        if mn == "dsra":
            return w64(d, "(uint64_t)(GS64(%d) >> %d)" % (t, sa))
        if mn == "dsll32":
            return w64(d, "G64(%d) << %d" % (t, sa + 32))
        if mn == "dsrl32":
            return w64(d, "G64(%d) >> %d" % (t, sa + 32))
        if mn == "dsra32":
            return w64(d, "(uint64_t)(GS64(%d) >> %d)" % (t, sa + 32))
        if mn == "dsllv":
            return w64(d, "G64(%d) << (G32(%d) & 63u)" % (t, s))
        if mn == "dsrlv":
            return w64(d, "G64(%d) >> (G32(%d) & 63u)" % (t, s))
        if mn == "dsrav":
            return w64(d, "(uint64_t)(GS64(%d) >> (G32(%d) & 63u))" % (t, s))
        if mn == "movz":
            return ("if (G64(%d) == 0) S64(%d, G64(%d));" % (t, d, s)) if d else "/* movz $0 */"
        if mn == "movn":
            return ("if (G64(%d) != 0) S64(%d, G64(%d));" % (t, d, s)) if d else "/* movn $0 */"
        if mn == "mfhi":
            return w64(d, "c->hi.u64[0]")
        if mn == "mflo":
            return w64(d, "c->lo.u64[0]")
        if mn == "mthi":
            return "c->hi.u64[0] = G64(%d);" % s
        if mn == "mtlo":
            return "c->lo.u64[0] = G64(%d);" % s
        if mn == "mfsa":
            return w64(d, "(uint64_t)c->sa")
        if mn == "mtsa":
            return "c->sa = G32(%d) & 0x7Fu;" % s
        if mn == "mtsab":
            return "c->sa = ((G32(%d) ^ 0x%xu) & 15u) * 8u;" % (s, imm & 0xFFFF)
        if mn == "mtsah":
            return "c->sa = ((G32(%d) ^ 0x%xu) & 7u) * 16u;" % (s, imm & 0xFFFF)
        if mn == "mult":
            return "{ uint64_t p_ = (uint64_t)((int64_t)GS32(%d) * (int64_t)GS32(%d)); P_MULT(c, p_); %s }" % (
                s, t, ("S32(%d, (uint32_t)p_);" % d) if d else "")
        if mn == "multu":
            return "{ uint64_t p_ = (uint64_t)G32(%d) * (uint64_t)G32(%d); P_MULT(c, p_); %s }" % (
                s, t, ("S32(%d, (uint32_t)p_);" % d) if d else "")
        if mn == "div":
            return "P_DIV(c, G32(%d), G32(%d));" % (s, t)
        if mn == "divu":
            return "P_DIVU(c, G32(%d), G32(%d));" % (s, t)
        if k == "mmi":
            if mn == "pcpyld" and d:
                return "{ uint64_t a_ = G64(%d), b_ = G64(%d); c->r[%d].u64[0] = b_; c->r[%d].u64[1] = a_; }" % (s, t, d, d)
            if mn == "pcpyud" and d:
                return "{ uint64_t a_ = c->r[%d].u64[1], b_ = c->r[%d].u64[1]; c->r[%d].u64[0] = a_; c->r[%d].u64[1] = b_; }" % (s, t, d, d)
            if mn in ("por", "pand", "pxor") and d:
                op = {"por": "|", "pand": "&", "pxor": "^"}[mn]
                return "{ uint64_t a_ = c->r[%d].u64[0] %s c->r[%d].u64[0], b_ = c->r[%d].u64[1] %s c->r[%d].u64[1]; c->r[%d].u64[0] = a_; c->r[%d].u64[1] = b_; }" % (
                    s, op, t, s, op, t, d, d)
            if mn == "pnor" and d:
                return "{ uint64_t a_ = ~(c->r[%d].u64[0] | c->r[%d].u64[0]), b_ = ~(c->r[%d].u64[1] | c->r[%d].u64[1]); c->r[%d].u64[0] = a_; c->r[%d].u64[1] = b_; }" % (
                    s, t, s, t, d, d)
            if mn == "mfhi1":
                return w64(d, "c->hi.u64[1]")
            if mn == "mflo1":
                return w64(d, "c->lo.u64[1]")
            if mn == "mthi1":
                return "c->hi.u64[1] = G64(%d);" % s
            if mn == "mtlo1":
                return "c->lo.u64[1] = G64(%d);" % s
            return ("nimbus_ps2_mmi(c, %s, %s); /* %s */" if VU0_CALL else "MMII(c, %s, %s); /* %s */") % (W, P, i.text)
        if k == "fpu":
            fs, ft, fd = s, t, d
            F = lambda n: "c->f[%d]" % n  # noqa: E731
            if mn == "mfc1":
                return w32(t, "c->f[%d]" % d)
            if mn == "mtc1":
                return "c->f[%d] = G32(%d);" % (d, t)
            if mn == "cfc1":
                return w32(t, "(%d == 31 ? c->fcsr : %d == 0 ? 0x2E30u : 0u)" % (d, d))
            if mn == "ctc1":
                return ("c->fcsr = G32(%d);" % t) if d == 31 else "/* ctc1 fcr%d ignored (read-only) */" % d
            two = {"add.s": "ps2f_add", "sub.s": "ps2f_sub", "mul.s": "ps2f_mul", "div.s": "ps2f_div",
                   "max.s": "ps2f_max", "min.s": "ps2f_min", "rsqrt.s": "ps2f_rsqrt"}
            if mn in two:
                return "%s = %s(%s, %s);" % (F(fd), two[mn], F(fs), F(ft))
            if mn == "sqrt.s":
                return "%s = ps2f_sqrt(%s);" % (F(fd), F(ft))
            if mn == "abs.s":
                return "%s = %s & 0x7FFFFFFFu;" % (F(fd), F(fs))
            if mn == "neg.s":
                return "%s = %s ^ 0x80000000u;" % (F(fd), F(fs))
            if mn == "mov.s":
                return "%s = %s;" % (F(fd), F(fs))
            if mn == "adda.s":
                return "c->facc = ps2f_add(%s, %s);" % (F(fs), F(ft))
            if mn == "suba.s":
                return "c->facc = ps2f_sub(%s, %s);" % (F(fs), F(ft))
            if mn == "mula.s":
                return "c->facc = ps2f_mul(%s, %s);" % (F(fs), F(ft))
            if mn == "madd.s":
                return "%s = ps2f_madd(c->facc, %s, %s);" % (F(fd), F(fs), F(ft))
            if mn == "msub.s":
                return "%s = ps2f_msub(c->facc, %s, %s);" % (F(fd), F(fs), F(ft))
            if mn == "madda.s":
                return "c->facc = ps2f_madd(c->facc, %s, %s);" % (F(fs), F(ft))
            if mn == "msuba.s":
                return "c->facc = ps2f_msub(c->facc, %s, %s);" % (F(fs), F(ft))
            if mn == "cvt.s.w":
                return "%s = ps2f_cvts(%s);" % (F(fd), F(fs))
            if mn == "cvt.w.s":
                return "%s = ps2f_cvtw(%s);" % (F(fd), F(fs))
            if mn in ("c.f.s", "c.eq.s", "c.lt.s", "c.le.s"):
                cond = {"c.f.s": "0", "c.eq.s": "ps2f_eq(%s, %s)" % (F(fs), F(ft)),
                        "c.lt.s": "ps2f_lt(%s, %s)" % (F(fs), F(ft)), "c.le.s": "ps2f_le(%s, %s)" % (F(fs), F(ft))}[mn]
                return "c->fcsr = (%s) ? (c->fcsr | FCC) : (c->fcsr & ~FCC);" % cond
            return self.unsupported(i, "fpu %s" % mn)
        if k == "vu0":
            if mn == "cfc2":
                return ("S32(%d, nimbus_ps2_cfc2(c, %d, %s));" % (t, d, P)) if t else "(void)nimbus_ps2_cfc2(c, %d, %s);" % (d, P)
            if mn == "ctc2":
                return "nimbus_ps2_ctc2(c, %d, G32(%d), %s);" % (d, t, P)
            op = ("nimbus_ps2_vu0(c, %s, %s); /* %s */" if VU0_CALL else "VU0I(c, %s, %s); /* %s */") % (W, P, i.text)
            w = i.word
            if self.trace and (w >> 25) & 1 and (w & 0x3F) >= 0x3C and ((((w >> 4) & 0x7C) | (w & 3)) in (0x34, 0x35, 0x36, 0x37, 0x3E, 0x3F)):
                op = "HYT_VU0MEM(c); " + op   # --hand trace: vlqi / vsqi / vlqd / vsqd / vilwr / viswr use VU0 data memory
            return op
        return self.unsupported(i, "no translation for %s" % mn)

    def cond(self, i):
        mn = i.mnemonic
        base = {"beql": "beq", "bnel": "bne", "blezl": "blez", "bgtzl": "bgtz", "bltzl": "bltz", "bgezl": "bgez",
                "bltzall": "bltzal", "bgezall": "bgezal", "bc1fl": "bc1f", "bc1tl": "bc1t", "bc0fl": "bc0f",
                "bc0tl": "bc0t", "bc2fl": "bc2f", "bc2tl": "bc2t"}.get(mn, mn)
        s, t = i.rs, i.rt
        return {"beq": "G64(%d) == G64(%d)" % (s, t), "bne": "G64(%d) != G64(%d)" % (s, t),
                "blez": "GS64(%d) <= 0" % s, "bgtz": "GS64(%d) > 0" % s,
                "bltz": "GS64(%d) < 0" % s, "bltzal": "GS64(%d) < 0" % s,
                "bgez": "GS64(%d) >= 0" % s, "bgezal": "GS64(%d) >= 0" % s,
                "bc1f": "!(c->fcsr & FCC)", "bc1t": "(c->fcsr & FCC) != 0",
                "bc0f": "!nimbus_ps2_cpcond0(c)", "bc0t": "nimbus_ps2_cpcond0(c)",
                "bc2f": "1 /* VU0 idle: macro/micro runs synchronously */", "bc2t": "0"}[base]

    # ---- control ----
    def goto(self, fx, src, t):
        if t in fx.labels:
            if t <= src:
                self.counts["backedge_checks"] += 1
                self.add_entry(fx, t, ENTRY_BUDGET)
                if (t, src) in SPIN_SKIP:   # 2.4 --spin-skip: a reviewed pure poll loop (loads, ALU, branches only; nothing it reads changes between
                    # scheduling points): its next iterations are identical until the budget runs out, so they are charged at once, leaving the
                    # remainder the loop would leave. The budget check, the scheduler and every value stay exactly as without the option.
                    for b in range(t, src + 8, 4):
                        ii = self.d.insn(b)
                        if ii.mnemonic not in SPIN_PURE:
                            raise SystemExit("lift.py: --spin-skip %08x:%08x: %08x %s is not a pure poll instruction" % (t, src, b, ii.mnemonic))
                    k = sum(c_ for b_, c_ in fx.block_cost.items() if t <= b_ <= src)
                    if k <= 0:
                        raise SystemExit("lift.py: --spin-skip %08x:%08x: no block cost between head and branch" % (t, src))
                    SPIN_SKIP[(t, src)] = True
                    self.counts["spin_skip_sites"] = self.counts.get("spin_skip_sites", 0) + 1
                    return ("if (c->budget > %d) { const int64_t n_ = (c->budget - 1) / %d; c->budget -= n_ * %d; }   /* --spin-skip */ "
                            "BACK(%s); goto L_%08x;" % (k, k, k, U(t), t))
                return "BACK(%s); goto L_%08x;" % (U(t), t)
            return "goto L_%08x;" % t
        return self.tail(fx, t)

    def direct(self, fx, t):
        """a transfer to function t may be a direct C call unless it goes from the main program into the overlay: that one
        always goes through the dispatcher, which enters overlay code only while the overlay guard holds (--overlay)"""
        if t not in self.d.funcs:
            return False
        if self.img.in_ov(t) and not self.img.in_ov(fx.f.entry):
            self.counts["overlay_dispatch"] = self.counts.get("overlay_dispatch", 0) + 1
            return False
        return True

    def tail(self, fx, t):
        self.counts["tail_calls"] += 1
        if self.direct(fx, t):
            return "c->pc = %s; TAIL(%s);" % (U(t), self.sym(t))
        return "c->pc = %s; TAIL(nimbus_ps2_game_dispatch);" % U(t)

    def call(self, fx, t, ret):
        self.add_entry(fx, ret, ENTRY_AFTER_CALL)
        self.counts["call_checks"] += 1
        if self.direct(fx, t):
            self.counts["direct_calls"] += 1
            name = self.call_sym.get(t, self.sym(t)) if self.call_sym else self.sym(t)   # --hand: traced callee copy in fx_X
            return "CHECK(%s); c->pc = %s; %s(c); CALLED(%s);" % (U(t), U(t), name, U(ret))
        self.counts["dispatch_calls"] += 1
        return "CHECK(%s); c->pc = %s; nimbus_ps2_game_dispatch(c); CALLED(%s);" % (U(t), U(t), U(ret))

    def after(self, fx, ret):
        if ret in fx.labels:
            return "goto L_%08x;" % ret
        return self.tail(fx, ret)

    def control(self, fx, br, sl, consts):
        P, RET = br.pc, br.pc + 8
        mn = br.mnemonic
        if sl.delay_slot:
            self.counts["trap_ds_branch"] += 1
            return ["TRAPX(NIMBUS_PS2_TRAP_DS_BRANCH, %s, %s);" % (U(P), U(br.word))]
        out = []
        if mn == "jalr":
            jt_src = "G32(%d)" % br.rs
        elif mn == "jr":
            jt_src = "G32(%d)" % br.rs
        link = ""
        if mn in r5900.LINK_BRANCHES or mn == "jal":
            link = "S64(31, %s);" % U(RET)
        slot_c = self.insn(consts, sl)
        if br.kind == "branch":
            t = br.target
            if mn in r5900.LINK_BRANCHES:
                self.add_entry(fx, RET, ENTRY_AFTER_CALL)
                if branch_never(br):
                    out.append("%s %s" % (link, "" if br.likely else slot_c))
                elif branch_always(br):
                    out.append("%s %s %s" % (link, slot_c, self.call(fx, t, RET)))
                elif br.likely:
                    out.append("{ const int bc_ = %s; %s if (bc_) { %s %s } }" % (self.cond(br), link, slot_c, self.call(fx, t, RET)))
                else:
                    out.append("{ const int bc_ = %s; %s %s if (bc_) { %s } }" % (self.cond(br), link, slot_c, self.call(fx, t, RET)))
                out.append(self.after(fx, RET))
                return out
            if branch_never(br):
                if not br.likely:
                    out.append(slot_c)
                out.append(self.after(fx, RET))
                return out
            if branch_always(br):
                out.append(slot_c)
                out.append(self.goto(fx, P, t))
                return out
            if br.likely:
                out.append("if (%s) { %s %s }" % (self.cond(br), slot_c, self.goto(fx, P, t)))
            else:
                out.append("{ const int bc_ = %s; %s if (bc_) { %s } }" % (self.cond(br), slot_c, self.goto(fx, P, t)))
            out.append(self.after(fx, RET))
            return out
        if mn == "j":
            out.append(slot_c)
            boundary = self.bt3_hooks and BT3_HOOK_TAILS.get(fx.f.entry) == (P, br.target)
            if boundary:
                out.append("c->pc = %s; nimbus_ps2_bt3_post(c, %s); if (c->pc != %s) return;" % (U(br.target), U(fx.f.entry), U(br.target)))
            out.append(("/* bt3-after-body-tail */ " if boundary else "") + self.goto(fx, P, br.target))
            return out
        if mn == "jal":
            out.append("%s %s" % (link, slot_c))
            out.append(self.call(fx, br.target, RET))
            out.append(self.after(fx, RET))
            return out
        if mn == "jalr":
            self.add_entry(fx, RET, ENTRY_AFTER_CALL)
            self.counts["dispatch_calls"] += 1
            self.counts["call_checks"] += 1
            rd = br.rd
            lk = ("S64(%d, %s);" % (rd, U(RET))) if rd else ""
            out.append("{ const uint32_t t_ = %s; %s %s CHECK(t_); c->pc = t_; nimbus_ps2_game_dispatch(c); CALLED(%s); }"
                       % (jt_src, lk, slot_c, U(RET)))
            out.append(self.after(fx, RET))
            return out
        if mn == "jr":
            if br.rs == 31:
                hook = " nimbus_ps2_bt3_post(c, %s);" % U(fx.f.entry) if self.bt3_hooks and fx.f.entry in BT3_HOOK_ENTRIES else ""
                if self.bt3_view and fx.f.entry in BT3_VIEW_POST: hook += " nimbus_ps2_bt3_view(c, %s);" % U(fx.f.entry)
                out.append("{ const uint32_t t_ = %s; %s c->pc = t_;%s return; }" % (jt_src, slot_c, hook))
                return out
            jt = fx.f.jumptables.get(P)
            if jt:
                self.counts["jumptables"] += 1
                cases = []
                for tt in sorted(set(jt[1])):
                    if tt in fx.labels:
                        self.add_entry(fx, tt, ENTRY_JUMP_TABLE)
                        cases.append("case %s: goto L_%08x;" % (U(tt), tt))
                out.append("{ const uint32_t t_ = %s; %s switch (t_) { %s default: break; } c->pc = t_; TAIL(nimbus_ps2_game_dispatch); } /* jump table %08x */"
                           % (jt_src, slot_c, " ".join(cases), jt[0]))
                return out
            out.append("{ const uint32_t t_ = %s; %s c->pc = t_; TAIL(nimbus_ps2_game_dispatch); }" % (jt_src, slot_c))
            return out
        return [self.unsupported(br, "control %s" % mn)]

    def emit_function(self, f):
        class FX(object):
            pass
        fx = FX()
        fx.f = f
        fx.ents = {}
        fx.labels = set(f.leaders) & f.insns
        fx.sys_resume = {}
        fx.hy_blocks = []
        fx.block_cost = {}
        self.add_entry(fx, f.entry, ENTRY_FUNCTION)
        for a in f.extra:
            self.add_entry(fx, a, ENTRY_CALLBACK)
        addrs = sorted(f.insns)
        body = []
        idx = 0
        n = len(addrs)
        aset = f.insns
        # boundaries: labels, and the instruction after a control+slot pair
        while idx < n:
            a = addrs[idx]
            i = self.d.insn(a)
            # block: from a to the next boundary
            run = []
            k = idx
            while k < n:
                b = addrs[k]
                if k > idx and (b in fx.labels or b != addrs[k - 1] + 4):
                    break
                ii = self.d.insn(b)
                run.append(ii)
                k += 1
                if r5900.is_control(ii):
                    break
            ctrl = r5900.is_control(run[-1])
            cost = sum(1 + COST_EXTRA.get(x.mnemonic, 0) for x in run) + (1 if ctrl else 0)
            fx.block_cost[a] = cost
            body.append("L_%08x: c->budget -= %d;%s" % (a, cost, (" NPROF_CYC(%d, %d);" % (self.prof_index[f.entry], cost)) if PROF else ""))
            if self.blocks_out is not None or self.trace:   # --hand only
                if self.trace:
                    body[-1] += (" HYK(c, %du);" % cost) if self.trace_charge else (" HYB(c, %du);" % len(fx.hy_blocks))
                fx.hy_blocks.append(self.block_fact(a, cost, run, ctrl))
            self.counts["blocks"] += 1
            consts = {}
            seq = run[:-1] if ctrl else run
            for jj, ii in enumerate(seq):
                prev = seq[jj - 1] if jj else None
                if (FLUSHCACHE_FAST and ii.mnemonic == "syscall" and prev is not None and prev.mnemonic == "addiu" and prev.rt == 3
                        and prev.rs == 0 and (prev.imm & 0xFFFF) == 0x64):
                    # CORE run 4 (FPS lever): 'li $v1,0x64; syscall' = FlushCache: never blocks, yields or moves pc; the runtime's
                    # answer is v0 = 0 (ps2_kernel.c case 0x64). Emitted inline without the after-syscall resume label/unwind check.
                    if ICACHE_HOOK:
                        # --icache-hook (2.1): FlushCache(2) = instruction cache: the game has just (re)loaded code; the runtime
                        # re-checks the overlay guard there. Any other mode costs one compare. No cycle charge, no yield.
                        body.append("  if (G32(4) == 2u) nimbus_ps2_icache_flush(c);")
                        self.counts["icache_hooks"] = self.counts.get("icache_hooks", 0) + 1
                    body.append("  S64(2, 0); /* syscall FlushCache (inline) */")
                    self.counts["instructions"] += 1
                    self.counts["flushcache_inline"] = self.counts.get("flushcache_inline", 0) + 1
                    continue
                if (SYSCALL_INLINE and ii.mnemonic == "syscall" and prev is not None and prev.mnemonic == "addiu" and prev.rt == 3
                        and prev.rs == 0 and (((prev.imm & 0xFFFF) ^ 0x8000) - 0x8000) in SYSCALL_WHITELIST):
                    # CORE run 5 (doc 8 #7): whitelisted non-blocking syscall (pure HLE body: no schedule, no unwind, no pc move):
                    # same runtime call, same V0 and statistics, cost already charged by the block; no resume label / pc re-check.
                    self.counts["syscall_sites"] += 1
                    self.counts["syscall_inline"] = self.counts.get("syscall_inline", 0) + 1
                    body.append("  c->pc = %s; if (nimbus_ps2_syscall(c, %s) != NIMBUS_PS2_RUN) return; /* syscall %d (inline, whitelisted) */"
                                % (U(ii.pc + 4), U(ii.pc), ((prev.imm & 0xFFFF) ^ 0x8000) - 0x8000))
                    self.const_step(consts, ii)
                    self.counts["instructions"] += 1
                    continue
                body.append("  " + self.insn(consts, ii))
                self.counts["instructions"] += 1
                if ii.mnemonic == "syscall":
                    # NPS2 hooks (lane NET): resume point after the syscall. Not charging: the block's cost was charged before the
                    # syscall exactly as on the native path, so budget accounting (and every digest) is unchanged.
                    ra = ii.pc + 4
                    if ra not in fx.labels:
                        body.append("  S_%08x: ;" % ra)
                        fx.sys_resume[ra] = "S_%08x" % ra
                    else:
                        fx.sys_resume[ra] = "L_%08x" % ra
                    self.counts["syscall_resume_entries"] = self.counts.get("syscall_resume_entries", 0) + 1
            if ctrl:
                br = run[-1]
                sl = self.d.insn(br.pc + 4)
                self.counts["instructions"] += 2
                if sl is None or sl.kind == "unknown":
                    body.append("  " + self.unsupported(br, "delay slot unreadable"))
                else:
                    body.extend("  " + x for x in self.control(fx, br, sl, consts))
            else:
                last = run[-1]
                if last.kind == "unknown":
                    pass  # trap already emitted
                elif last.mnemonic == "break":
                    pass
                else:
                    nx = last.pc + 4
                    if nx in aset:
                        if k >= n or addrs[k] != nx:
                            body.append("  goto L_%08x;" % nx)
                    else:
                        body.append("  " + self.tail(fx, nx))
            idx = k
        name = self.sym(f.entry)
        head = ["FN(%s) {" % name, "  uint8_t* const restrict M = c->mem; (void)M;"]
        if self.bt3_view and f.entry in BT3_VIEW_PRE:
            head.append("  if (c->pc == %s && nimbus_ps2_bt3_view_pre(c, %s)) return;   /* bt3-view-entry */" % (U(f.entry), U(f.entry)))
        extra = sorted(a for a in fx.ents if a != f.entry and a in fx.labels)
        for a in fx.sys_resume:
            if a != f.entry and a not in extra:
                extra.append(a)
                self.add_entry(fx, a, ENTRY_AFTER_SYSCALL)
        extra.sort()
        if extra:
            head.append("  if (c->pc != %s) switch (c->pc) { %s default: break; }" % (
                U(f.entry), " ".join("case %s: goto %s;" % (U(a), fx.sys_resume[a] if a in fx.sys_resume and a not in fx.labels else "L_%08x" % a) for a in extra)))
        if PROF:   # --prof: a call = an entry at the function's own address (resume entries above do not count)
            head.append("  NPROF_CALL(%d);" % self.prof_index[f.entry])
        if not addrs or addrs[0] != f.entry:
            head.append("  goto L_%08x;" % f.entry)
        for a, kd in fx.ents.items():
            if a in fx.labels or a in fx.sys_resume:
                self.entries.setdefault(a, []).append((kd, f.entry))
        if self.blocks_out is not None:
            self.blocks_out.extend(fx.hy_blocks)
        return head + body + ["}"]

    def block_fact(self, a, cost, run, ctrl):
        """--hand: one emitted block: its label, its charge and where it goes (addresses; 'ret' = jr $ra), with the back-edges (BACK
        budget points: the lifted code checks the budget there and may yield)"""
        last = run[-1]
        src = None
        if ctrl:
            mn = last.mnemonic
            src = last.pc
            if mn == "jr":
                succ = ["ret" if last.rs == 31 else "dyn"]
            elif mn == "j":
                succ = [last.target]
            elif mn == "jal":
                succ = ["call:%08x" % last.target, last.pc + 8]
            elif mn == "jalr" or mn in r5900.LINK_BRANCHES:
                succ = ["call"]
            elif last.kind == "branch":
                succ = ([] if branch_never(last) else [last.target]) + ([] if branch_always(last) else [last.pc + 8])
            else:
                succ = ["?"]
        else:
            succ = ["trap"] if (last.kind == "unknown" or last.mnemonic == "break") else [last.pc + 4]
        back = [t for t in succ if isinstance(t, int) and src is not None and t <= src]
        return {"label": a, "cost": cost, "succ": succ, "back": back}

    def emit_variant(self, f, trace, blocks_out, call_sym=None, trace_charge=False):
        """--hand: emit function f again (the reference twin, or with trace=True the instrumented twin; call_sym renames direct callees,
        trace_charge makes the blocks report charges instead of block indexes) without changing what the lift reports: counters, dispatch
        entries and trap records are restored afterwards"""
        saved = (dict(self.counts), dict((k, list(v)) for k, v in self.entries.items()), len(self.trap_records))
        self.trace, self.blocks_out, self.call_sym, self.trace_charge = trace, blocks_out, call_sym, trace_charge
        try:
            return self.emit_function(f)
        finally:
            self.trace, self.blocks_out, self.call_sym, self.trace_charge = False, None, None, False
            self.counts, self.entries = saved[0], saved[1]
            del self.trap_records[saved[2]:]


COP0_FAST = True   # --cop0-generic (CORE run 5, doc 8 #8): old: mfc0/ei/di through the generic decoding entry points
RAM_PROV = True   # --no-ram-prov (CORE run 5, doc 8 #9): old: only $sp/$gp bases are RAM-proven
SYSCALL_INLINE = True   # --syscall-resume (CORE run 5, doc 8 #7): old: every syscall gets a resume label + pc re-check
# pure HLE bodies in ps2_kernel.c (never block, reschedule, unwind or move pc): Disable/EnableDispatchThread, GetThreadId,
# ReferThreadStatus, EndOfHeap, PollSema/iPollSema, ReferSemaStatus, CancelAlarm/iCancelAlarm, GsGetIMR/GsPutIMR, SetVSyncFlag,
# MachineType, GetMemorySize
SYSCALL_WHITELIST = {0x27, 0x28, 0x2F, -0x2F, 0x30, -0x31, 0x3E, 0x45, -0x46, 0x47, -0x48, 0x19, -0x1F, 0x70, -0x70, 0x71, -0x71, 0x73, 0x7E, 0x7F}
PROF = False   # --prof (2.1, opt-in, dev cores only): per-function call and exclusive-cycle counters (the block charge constants)
SPIN_SKIP = {}   # --spin-skip (2.4 opt-in, SLPS25499): {(loop head, back-branch pc): used} reviewed pure poll loops, charged in bulk
SPIN_PURE = {"lw", "lwu", "lh", "lhu", "lb", "lbu", "ld", "andi", "ori", "xori", "addiu", "daddiu", "addu", "daddu", "subu", "dsubu", "and", "or",
             "xor", "nor", "sll", "srl", "sra", "dsll", "dsrl", "lui", "slt", "sltu", "slti", "sltiu", "nop", "beq", "bne", "blez", "bgtz", "bltz", "bgez"}
ICACHE_HOOK = False   # --icache-hook (2.1, opt-in): the inline FlushCache tells the runtime when a0 == 2 (instruction cache)
FLUSHCACHE_FAST = True   # --flushcache-syscall (CORE run 4): old path, FlushCache through nimbus_ps2_syscall + resume label
VU0_CALL = False   # --vu0-call (CORE run 4): emit the old out-of-line nimbus_ps2_vu0(c, word, pc) instead of the folded VU0I()
IOP_MODE = False   # --iop: IOP (R3000) image from irxlink.py: 2 MB RAM mirror mask, I/O = physical 0x1F800000.. (scratchpad, HW, SPU2)
# --hand (2.1, NATIVE lane, owner 2026-11-12): hand-written natives bound at guest function addresses. Opt-in, and only for these games;
# a lift without --hand is byte for byte what it was.
HAND_GAMES = ()
# a bound function must be a leaf the native can run atomically: none of these may appear in its lifted body (calls, tail calls, syscalls,
# dispatch, COP0, static I/O, VU1 start through CMSAR1, unsupported words, break). BACK budget points, checked accessors and the
# overflow / conditional traps may appear: the native declines on the inputs that reach them (contract R2, natives/hy_native.h).
HAND_FORBIDDEN = ("TAIL(", "CHECK(", "CALLED(", "syscall", "nimbus_ps2_game_dispatch", "nimbus_ps2_eret", "nimbus_ps2_mfc0", "nimbus_ps2_mtc0",
                  "nimbus_ps2_cop0", "TRAP_UNSUPPORTED", "TRAP_BREAK", "TRAP_DS_BRANCH", "nimbus_ps2_io_", "nimbus_ps2_icache_flush",
                  "nimbus_ps2_overlay", "nimbus_ps2_ctc2(c, 31,")
HAND_SRC_REFUSED = (r"^\s*#\s*include", r"\b_mm_\w+", r"\b__builtin_ia32_\w+", r"\b__asm__\b", r"\basm\s*\(", r"immintrin|xmmintrin|emmintrin|arm_neon")

IOP_RENAMES = ["budget_expired", "trap", "syscall", "io_r8", "io_r16", "io_r32", "io_r64", "io_r128", "io_w8", "io_w16", "io_w32",
               "io_w64", "io_w128", "mmi", "vu0", "cfc2", "ctc2", "mfc0", "mtc0", "cop0_op", "fpu", "game_dispatch", "get_module",
               "cpcond0", "eret"]


def iop_preamble(pre):
    head = "// IOP mode (irxlink image): the runtime entry points are the IOP's (nimbus_iop_*), memory = 2 MB IOP RAM.\n"
    head += "".join("#define nimbus_ps2_%s nimbus_iop_%s\n" % (n, n) for n in IOP_RENAMES)
    pre = pre.replace("0x7FFFFFFFu", "0x001FFFFFu").replace("0x7FFFFFF0u", "0x001FFFF0u")
    pre = pre.replace("#define IO(a) __builtin_expect(NIMBUS_PS2_IS_IO(a), 0)",
                      "#define IO(a) __builtin_expect((((uint32_t)(a)) & 0x1FFFFFFFu) >= 0x1F800000u, 0)")
    b, e = pre.index("//EE-ONLY-BEGIN"), pre.index("//EE-ONLY-END") + len("//EE-ONLY-END\n")
    pre = pre[:b] + pre[e:]   # IOP TUs have no COP2: keep the IOP lift source unchanged
    i = pre.index("#include")
    return pre[:i] + head + pre[i:]


def r5900_is_io(a):
    if IOP_MODE:
        return (a & 0x1FFFFFFF) >= 0x1F800000
    return ((a & 0x7FFFFFFF) >> 28) == 1


def load_seeds(path):
    out = []
    if not path:
        return out
    with open(path, encoding="utf-8") as fh:
        for line in fh:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            try:
                out.append(int(line.split("\t")[0].split()[0], 16))
            except ValueError:
                continue
    return out


def load_hand(path):
    """--hand table (games/SLUS21678/natives/HY.tsv): addr, kind, state, name, source[, synth[, owner]]; rows with state off are skipped"""
    import re
    rows, seen = [], set()
    with open(path, encoding="utf-8") as fh:
        for ln, line in enumerate(fh, 1):
            if not line.strip() or line.startswith("#"):
                continue
            t = [x.strip() for x in line.rstrip("\n").split("\t")]
            if len(t) < 5:
                raise SystemExit("lift.py: --hand %s:%d: need addr, kind, state, name, source" % (path, ln))
            try:
                x = int(t[0], 16)
            except ValueError:
                raise SystemExit("lift.py: --hand %s:%d: bad address %r" % (path, ln, t[0]))
            if t[1] != "hand":
                raise SystemExit("lift.py: --hand %s:%d: kind %r (only 'hand' is supported; gen / matched_c are reserved)" % (path, ln, t[1]))
            if t[2] not in ("on", "off"):
                raise SystemExit("lift.py: --hand %s:%d: state %r (on or off)" % (path, ln, t[2]))
            if x in seen:
                raise SystemExit("lift.py: --hand %s:%d: %08x listed twice" % (path, ln, x))
            # name and source land in C comments, string literals and an #include line (as recomp/backend/hand.py checks its sources)
            if not re.fullmatch(r"[A-Za-z0-9_.:+-]*", t[3]) or not re.fullmatch(r"[A-Za-z0-9_./+-]+", t[4]) or ".." in t[4]:
                raise SystemExit("lift.py: --hand %s:%d: name / source may use only letters, digits and _ . : + - (source also /, no ..)" % (path, ln))
            if len(t) > 5 and not re.fullmatch(r"[A-Za-z0-9_=:*+.@ -]*", t[5]):
                raise SystemExit("lift.py: --hand %s:%d: synth recipe may use only letters, digits, spaces and _ = : * + . @ -" % (path, ln))
            seen.add(x)
            if t[2] == "on":
                rows.append({"addr": x, "name": t[3], "source": t[4], "synth": t[5] if len(t) > 5 and t[5] else "-",
                             "owner": t[6] if len(t) > 6 else ""})
    return sorted(rows, key=lambda r: r["addr"])


def bt3_guard_dispatch(lines):
    result, found = [], 0
    for line in lines:
        result.append(line)
        if "void nimbus_ps2_game_dispatch(NimbusPs2Ctx* c) {" in line:
            result.append("  if (!nimbus_ps2_bt3_can_run(c)) return; /* before any guest instruction */")
            found += 1
    if found != 1:
        raise SystemExit("lift.py: BT3 dispatcher admission guard could not be placed exactly once")
    return result


def hand_bind(a, img, disc, em, funcs):
    """--hand (2.1, NATIVE lane): bind hand-written natives (contract games/SLUS21678/natives/hy_native.h) at guest function addresses.
    For each bound function X the lift gets, in hy_bind.c:
      fn_X  the wrapper (same public name: callers, the dispatcher and the state loader reach it): entered at X it runs the native hy_X,
            whose 0 means declined (nothing written) and runs fl_X from the same state; any other entry (loop heads, callbacks) runs fl_X;
      fl_X  the lifted body exactly as the lift emits it without --hand (the reference twin);
      fx_X  the lifted body with memory-touch and block hooks (compiled only with -DNIMBUS_PS2_HY_CAPTURE or -DNIMBUS_PS2_HY_HARNESS).
    The native source, natives/hy_native.h and MASTER-TOOL-MIRROR/tools/ps2hy/hy_trace.h are copied into the lift folder (covered by SOURCE.sha256).
    Returns (files, placeholder lines per bound entry, report rows, facts lines)."""
    import re
    if a.game_id not in HAND_GAMES:
        raise SystemExit("lift.py: --hand is an opt-in of %s only (game id %s)" % (", ".join(HAND_GAMES), a.game_id))
    table = os.path.abspath(a.hand)
    root = os.path.dirname(table)
    hdr = os.path.join(root, "hy_native.h")
    trc = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "ps2hy", "hy_trace.h")
    for p in (hdr, trc):
        if not os.path.isfile(p):
            raise SystemExit("lift.py: --hand: %s missing" % p)
    rows = load_hand(table)
    body = dict(funcs)
    files, place, rep, facts = {}, {}, [], []
    files["hy_native.h"] = open(hdr, encoding="utf-8").read()
    files["hy_trace.h"] = open(trc, encoding="utf-8").read()
    src = ["// Generated by MASTER-TOOL-MIRROR/tools/ps2recomp/lift.py --hand (Nimbus 2.1, %s) for %s: hand natives bound at guest function addresses." % (LIFTER_VERSION, a.game_id),
           "// Game-derived (lifted bodies): never commit. Do not edit. Per function X: fn_X = the wrapper every caller and the dispatcher reach,",
           "// hy_X = the hand native (natives/ee, contract hy_native.h: 1 = ran, 0 = declined with nothing written), fl_X = the lifted body",
           "// (reference twin: also every entry other than X), fx_X = the lifted body with memory/block hooks (capture cores and MASTER-TOOL-MIRROR/tools/ps2hy only).",
           "// -DNIMBUS_PS2_HY_TWIN builds the same core with every native off (fn_X always runs fl_X).",
           '#include "ps2_lift.h"', '#include "hy_native.h"',
           "#if defined(NIMBUS_PS2_HY_CAPTURE) || defined(NIMBUS_PS2_HY_HARNESS)", "#define HY_TRACED 1", '#include "hy_trace.h"', "#endif"]
    tables = []
    # shared helper headers (static inline functions and macros, no state): every .h file in the folder of a bound native is copied too and
    # included once, after hy_native.h and before the first native (same refusals as a native source)
    shared = []
    for r in rows:
        d = os.path.dirname(os.path.normpath(os.path.join(root, r["source"])))
        if os.path.isdir(d) and d.startswith(root + os.sep):
            for hn in sorted(os.listdir(d)):
                hp = os.path.join(d, hn)
                if hn.endswith(".h") and os.path.isfile(hp) and hp not in shared:
                    shared.append(hp)
    for hp in shared:
        htext = open(hp, encoding="utf-8").read()
        for pat in HAND_SRC_REFUSED:
            m = re.search(pat, htext, re.M)
            if m:
                raise SystemExit("lift.py: --hand: %s: %r is not allowed in a native header (contract R3/R4, natives/hy_native.h)" % (hp, m.group(0).strip()))
        hrel = os.path.relpath(hp, root).replace(os.sep, "/")
        files["hy_src/" + hrel] = htext
        src.append('#include "hy_src/%s"   /* shared native helpers, sha256 %s */' % (hrel, hashlib.sha256(htext.encode("utf-8")).hexdigest()[:16]))
    # direct calls to leaves (2.1 NATIVE, asked by NATIVE-VU0): a bound function may call functions that are themselves leaves (the same test).
    # Its native does their work too (or calls their native), never the lifted code. Each callee Y gets, once: fc_Y + fn_Y -> fc_Y for
    # MASTER-TOOL-MIRROR/tools/ps2hy (the twin's call target there), and fz_Y = Y traced with memory hooks and charge hooks (HYK) for fx_X.
    call_re = re.compile(r"CHECK\(0x([0-9a-f]{8})u\); c->pc = 0x([0-9a-f]{8})u; fn_([0-9a-f]{8})\(c\); CALLED\(0x[0-9a-f]{8}u\);")
    prep, callees = [], {}
    for k, r in enumerate(rows):
        x = r["addr"]
        f = disc.funcs.get(x)
        if f is None:
            raise SystemExit("lift.py: --hand: %08x (%s) is not a lifted function entry" % (x, r["name"]))
        if img.in_ov(x):
            raise SystemExit("lift.py: --hand: %08x (%s) is overlay code (not supported)" % (x, r["name"]))
        blocks = []
        plain = em.emit_variant(f, False, blocks)
        if plain != body[x]:
            raise SystemExit("lift.py: --hand: emitting %08x again gave other text (emitter state)" % x)
        text = "\n".join(plain)
        calls = []
        for m in call_re.finditer(text):
            if not (m.group(1) == m.group(2) == m.group(3)):
                raise SystemExit("lift.py: --hand: %08x: unexpected call form %r" % (x, m.group(0)))
            y = int(m.group(1), 16)
            if y not in calls:
                calls.append(y)
        bad = [tk for tk in HAND_FORBIDDEN if tk in call_re.sub("", text)]
        if bad:
            raise SystemExit("lift.py: --hand: %08x (%s) is not a function a native can replace atomically: %s" % (x, r["name"], ", ".join(bad)))
        for y in calls:
            if y == x or y not in disc.funcs or img.in_ov(y):
                raise SystemExit("lift.py: --hand: %08x (%s) calls %08x, which is not a bindable leaf (itself, unknown or overlay code)" % (x, r["name"], y))
            if y not in callees:
                yblocks = []
                yplain = em.emit_variant(disc.funcs[y], False, yblocks)
                ybad = [tk for tk in HAND_FORBIDDEN if tk in "\n".join(yplain)]
                if ybad:
                    raise SystemExit("lift.py: --hand: %08x (%s) calls %08x, which is not a leaf: %s" % (x, r["name"], y, ", ".join(ybad)))
                ytraced = em.emit_variant(disc.funcs[y], True, None, None, True)
                callees[y] = (yplain, ytraced, yblocks, x)
        traced = em.emit_variant(f, True, None, dict((y, "fz_%08x" % y) for y in calls))
        prep.append((k, r, x, blocks, plain, text, traced, calls))
    for y in sorted(callees):
        yplain, ytraced, yblocks, first = callees[y]
        src += ["", "/* ---- callee %08x (called by bound %08x): plain copy for MASTER-TOOL-MIRROR/tools/ps2hy, traced copy with charge hooks for the instrumented twins ---- */" % (y, first),
                "#if defined(NIMBUS_PS2_HY_HARNESS)", "static FN(fc_%08x) {" % y] + yplain[1:] + [
                "FN(fn_%08x) { TAIL(fc_%08x); }" % (y, y), "#endif", "#if defined(HY_TRACED)", "static FN(fz_%08x) {" % y] + ytraced[1:] + ["#endif"]
        for i, b in enumerate(yblocks):
            facts.append("%08x\t%s\t%d\t%08x\t%d\t%s\t%s" % (y, "(callee of %08x)" % first, i, b["label"], b["cost"],
                         ",".join(tk if isinstance(tk, str) else "%08x" % tk for tk in b["succ"]) or "-",
                         ",".join("%08x" % tk for tk in b["back"]) or "-"))
    for k, r, x, blocks, plain, text, traced, calls in prep:
        sp = os.path.normpath(os.path.join(root, r["source"]))
        if not sp.startswith(root + os.sep) or not os.path.isfile(sp) or not sp.endswith(".c"):
            raise SystemExit("lift.py: --hand: %08x: source %s is not a .c file under %s" % (x, r["source"], root))
        stext = open(sp, encoding="utf-8").read()
        if not re.search(r"\bint\s+hy_%08x\s*\(\s*NimbusPs2Ctx\s*\*" % x, stext):
            raise SystemExit("lift.py: --hand: %s does not define int hy_%08x(NimbusPs2Ctx* c)" % (r["source"], x))
        for pat in HAND_SRC_REFUSED:
            m = re.search(pat, stext, re.M)
            if m:
                raise SystemExit("lift.py: --hand: %s: %r is not allowed in a native (contract R3/R4, natives/hy_native.h)" % (r["source"], m.group(0).strip()))
        rel = os.path.relpath(sp, root).replace(os.sep, "/")
        files["hy_src/" + rel] = stext
        ssha = hashlib.sha256(stext.encode("utf-8")).hexdigest()
        fl = ["static FN(fl_%08x) {" % x] + plain[1:]
        fxl = ["static FN(fx_%08x) {" % x] + traced[1:]
        tsha = hashlib.sha256("\n".join(fl).encode()).hexdigest()[:16]
        lab = dict((b["label"], i) for i, b in enumerate(blocks))
        edges = []
        for i, b in enumerate(blocks):
            for tk in b["succ"]:
                if tk == "ret":
                    edges.append((i, 0xFFFF))
                elif isinstance(tk, int) and tk in lab:
                    edges.append((i, lab[tk]))
        entry_block = lab.get(x, 0)
        nback = sum(len(b["back"]) for b in blocks)
        nchk = sum(text.count(m) for m in ("R8(c,", "R16(c,", "R32(c,", "R64(c,", "R128(c,", "W8(c,", "W16(c,", "W32(c,", "W64(c,", "W128(c,", "P_LWL(", "P_LWR(", "P_SWL(", "P_SWR(", "P_LDL(", "P_LDR(", "P_SDL(", "P_SDR("))
        ntrap = text.count("TRAPX(")
        src += ["", "/* ---- %08x %s: native %s (sha256 %s); lifted twin %s: %d blocks, %d budget points, %d checked accesses, %d trap sites, calls %s ---- */"
                % (x, r["name"], rel, ssha[:16], tsha, len(blocks), nback + len(calls), nchk, ntrap, " ".join("%08x" % y for y in calls) or "none"),
                '#include "hy_src/%s"' % rel] + fl + ["#if defined(HY_TRACED)"] + fxl + ["#endif",
                "#if !defined(NIMBUS_PS2_HY_HARNESS)", "FN(fn_%08x) {" % x,
                "#if defined(NIMBUS_PS2_HY_CAPTURE)",
                "  if (__builtin_expect(hy_cap_state != 0, 0) && c->pc == %s && hy_cap_call(c, %du, fx_%08x)) return;" % (U(x), k, x),
                "#endif", "#if !defined(NIMBUS_PS2_HY_TWIN)",
                "  if (__builtin_expect(c->pc == %s, 1) && hy_%08x(c)) return;" % (U(x), x),
                "#endif", "  TAIL(fl_%08x);" % x, "}", "#endif"]
        tables += ["static const uint32_t hyb_lab_%d[] = { %s };" % (k, ", ".join(U(b["label"]) for b in blocks)),
                   "static const uint16_t hyb_cost_%d[] = { %s };" % (k, ", ".join(str(b["cost"]) for b in blocks)),
                   "static const uint16_t hyb_edge_%d[][2] = { %s };" % (k, ", ".join("{ %d, %d }" % e for e in edges) if edges else "{ 0, 0 }")]
        tables.append(("  { %s, \"%s\", \"%s\", \"%s\", \"%s\", \"%s\", fl_%08x, fx_%08x, hy_%08x, %du, hyb_lab_%d, hyb_cost_%d, %du, hyb_edge_%d, %du },"
                       % (U(x), r["name"], rel, ssha[:16], tsha, r["synth"].replace('"', "'"), x, x, x, len(blocks), k, k, len(edges), k, entry_block)))
        place[x] = ["/* fn_%08x (%s): bound to a hand native, see hy_bind.c */" % (x, r["name"])]
        rep.append({"address": "%08x" % x, "name": r["name"], "source": rel, "source_sha256": ssha, "twin_sha256_16": tsha,
                    "blocks": len(blocks), "budget_points": nback + len(calls), "checked_accesses": nchk, "trap_sites": ntrap, "synth": r["synth"],
                    "owner": r["owner"], "calls": ["%08x" % y for y in calls]})
        for i, b in enumerate(blocks):
            facts.append("%08x\t%s\t%d\t%08x\t%d\t%s\t%s" % (x, r["name"], i, b["label"], b["cost"],
                         ",".join(tk if isinstance(tk, str) else "%08x" % tk for tk in b["succ"]) or "-",
                         ",".join("%08x" % tk for tk in b["back"]) or "-"))
    # the table the dev capture and MASTER-TOOL-MIRROR/tools/ps2hy read (block labels and charges, static edges; 0xFFFF = return)
    src += ["", "#if defined(HY_TRACED)"] + [l for l in tables if not l.startswith("  {")] + [
        "const HyBindRow hy_bind_rows[%d] = {" % max(1, len(rows))] + [l for l in tables if l.startswith("  {")] + (
        [] if rows else ["  { 0 },"]) + ["};", "const uint32_t hy_bind_count = %du;" % len(rows), "#endif"]
    files["hy_bind.c"] = "\n".join(src) + "\n"
    return files, place, rep, facts


def main():
    ap = argparse.ArgumentParser(description="ps2recomp lifter (Nimbus 1.8)")
    ap.add_argument("--elf", required=True)
    ap.add_argument("--seeds", action="append", default=[], help="TSV(s) with hex address in column 1 (repeatable)")
    ap.add_argument("--out", required=True, help="output directory (game-derived: keep it outside ~/nimbus)")
    ap.add_argument("--tus", type=int, default=64)
    ap.add_argument("--game-id")
    ap.add_argument("--standalone", action="store_true",
                    help="Require an explicit module ID, strict translation and the CPU host budget contract")
    ap.add_argument("--code", action="append", default=[], help="LO:HI code range override (hex), repeatable; default = executable sections")
    ap.add_argument("--strict", action="store_true", help="fail on any unsupported/unknown instruction in reached code")
    ap.add_argument("--flushcache-syscall", action="store_true", help="old path: FlushCache stubs through the runtime syscall + resume label")
    ap.add_argument("--vu0-call", action="store_true", help="old path: COP2 macro + MMI ops as run-time-decoded calls (default: folded inline)")
    ap.add_argument("--cop0-generic", action="store_true", help="old path: mfc0 Status / ei / di through the generic COP0 entry points")
    ap.add_argument("--no-ram-prov", action="store_true", help="old path: no RAM provenance through register copies")
    ap.add_argument("--syscall-resume", action="store_true", help="old path: whitelisted syscalls keep the resume label + pc re-check")
    ap.add_argument("--iop", action="store_true", help="IOP image from irxlink.py (IOP memory map, nimbus_iop_* runtime, prefix iopfn)")
    ap.add_argument("--funcs", help="2.1 opt-in: TSV of known functions (hex start, hex size, name, image). Starts become seeds; gap and "
                    "weak seeds inside a known function become its interior entries; jr tables without a bound check are bounded by "
                    "the owning function's extent. Writes FUNCTIONS.tsv (not part of SOURCE.sha256)")
    ap.add_argument("--io-kseg1", action="store_true", help="2.2 opt-in (SLES55605): addresses 0xBxxxxxxx (kseg1, the uncached kernel mirror of physical 0x1xxxxxxx) are hardware I/O too, as on the console (SLES55605 starts EE Timer 2 with kernel-mode stores to 0xB0001000..; without it they land in RAM and its alarms never fire). Default: the emitted IO() test is unchanged, so other games lift byte-identically")
    ap.add_argument("--overlay-set", action="append", default=[], help="2.2 opt-in (SLES55605): FILE:BASE:CODE_END, repeatable: several raw code "
                    "images the game loads in turn at the SAME base (Metrowerks overlay modules). Each is lifted as its own module (ov<k>_ symbols, own entry "
                    "table, PSP port ADR-4 decision 3); the dispatcher uses the table of the overlay the runtime identifies in RAM (nimbus_ps2_overlay_which); "
                    "a target the identified overlay does not have traps. Main-program targets reached from an overlay become main seeds.")
    ap.add_argument("--overlay", help="2.1 opt-in: FILE:BASE:CODE_END (hex), a raw code image the game loads at BASE; lifted in the same run "
                    "with its own entry table, entered from the main program only through the dispatcher's overlay guard")
    ap.add_argument("--icache-hook", action="store_true", help="2.1 opt-in: the inline FlushCache calls nimbus_ps2_icache_flush when a0 == 2")
    ap.add_argument("--prof", action="store_true", help="2.1 opt-in, dev cores only: count calls and exclusive cycles per function (exported table nimbus_ps2_get_prof; the cycle charge and every digest are unchanged)")
    ap.add_argument("--hand", help="2.1 opt-in (NATIVE lane), SLUS21678 only: HY.tsv of hand natives (games/SLUS21678/natives, contract hy_native.h) "
                    "bound at guest function addresses; the lifted bodies stay linked as the reference twins (hy_bind.c, HY-FACTS.tsv)")
    ap.add_argument("--spin-skip", action="append", default=[], help="2.4 opt-in (SLPS25499): HEAD:BRANCH (hex), repeatable: a reviewed poll loop "
                    "whose body (HEAD .. BRANCH and its delay slot) is only loads, ALU ops and branches, and whose loaded values change only at a "
                    "scheduling point (INTC_STAT, RAM; never a timer). Its back edge charges the remaining identical iterations at once (whole "
                    "iterations, the loop's own block costs): the budget check, the scheduler and every value stay exactly as without it "
                    "(proof: equal digest series). Lift stops if a site is impure or never emitted. Absent: output unchanged byte for byte")
    ap.add_argument("--bt3-view-hooks", action="store_true", help="exact USA BT3 image only: entry callbacks on the three view functions (per-player full screen online); requires a new core identity")
    ap.add_argument("--bt3-session-hooks", action="store_true", help="exact USA BT3 image only: versioned post-operation session callbacks; requires a new core identity")
    a = ap.parse_args()
    global IOP_MODE, VU0_CALL, FLUSHCACHE_FAST, RAM_PROV, SYSCALL_INLINE, COP0_FAST, ICACHE_HOOK, PROF
    global BT3_VIEW_ENTRIES, BT3_VIEW_PRE, BT3_VIEW_POST, BT3_HOOK_ENTRIES, BT3_HOOK_TAILS, HAND_GAMES
    import re as _re
    if a.standalone:
        if not a.game_id:
            ap.error("--standalone requires --game-id")
        if a.hand or a.bt3_view_hooks or a.bt3_session_hooks:
            ap.error("legacy host extensions are not available in the standalone interface")
        a.strict = True
    if a.hand or a.bt3_view_hooks or a.bt3_session_hooks or a.game_id is None:
        import legacy_hooks as legacy
        if a.game_id is None:
            a.game_id = legacy.DEFAULT_ID
        BT3_VIEW_ENTRIES, BT3_VIEW_PRE, BT3_VIEW_POST = legacy.BT3_VIEW_ENTRIES, legacy.BT3_VIEW_PRE, legacy.BT3_VIEW_POST
        BT3_HOOK_ENTRIES, BT3_HOOK_TAILS = legacy.BT3_HOOK_ENTRIES, legacy.BT3_HOOK_TAILS
        HAND_GAMES = (legacy.HOOK_ID,)
    if not _re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.-]{0,62}", a.game_id):
        ap.error("invalid module identifier")
    if a.tus < 1:
        ap.error("at least one translation unit is required")
    ICACHE_HOOK = a.icache_hook
    for x in a.spin_skip:
        h_, b_ = (int(v, 16) for v in x.split(":"))
        SPIN_SKIP[(h_, b_)] = False
    PROF = a.prof
    if a.iop and a.hand:
        raise SystemExit("lift.py: --hand is an EE option")
    if a.overlay_set and (a.overlay or a.iop or a.hand or a.prof or a.bt3_view_hooks or a.bt3_session_hooks):
        raise SystemExit("lift.py: --overlay-set cannot be combined with --overlay, --iop, --hand, --prof or the BT3 hooks")
    if a.iop and (a.funcs or a.overlay or a.icache_hook or a.prof):
        raise SystemExit("lift.py: --funcs / --overlay / --icache-hook are EE options")
    IOP_MODE = a.iop
    RAM_PROV = not a.no_ram_prov
    COP0_FAST = not a.cop0_generic
    SYSCALL_INLINE = not a.syscall_resume and not a.iop
    VU0_CALL = a.vu0_call
    FLUSHCACHE_FAST = not a.flushcache_syscall and not IOP_MODE
    # Compare resolved path components. Sibling worktrees such as nimbus-peer
    # are outside the product, including when the home path is a symlink.
    product = os.path.realpath(os.path.expanduser("~/nimbus"))
    if os.path.commonpath((os.path.realpath(a.out), product)) == product:
        raise SystemExit("lift.py: refusing to write lifted (game-derived) C under ~/nimbus")
    img = Image(a.elf)
    if a.bt3_view_hooks and (a.iop or a.game_id != legacy.HOOK_ID or img.sha256 != legacy.BT3_HOOK_IMAGE):
        raise SystemExit("lift.py: --bt3-view-hooks requires the exact SLUS21678 USA executable")
    if a.bt3_session_hooks and (a.iop or a.game_id != legacy.HOOK_ID or img.sha256 != legacy.BT3_HOOK_IMAGE):
        raise SystemExit("lift.py: --bt3-session-hooks requires the exact SLUS21678 USA executable")
    if a.code:
        img.code = sorted((int(x.split(":")[0], 16), int(x.split(":")[1], 16), "cli") for x in a.code)
    if a.overlay:
        of, ob, oe = a.overlay.rsplit(":", 2)
        img.add_overlay(of, int(ob, 16), int(oe, 16))
    seeds = [img.entry]
    for p in a.seeds:
        seeds += load_seeds(p)
    disc = Discovery(img, log=lambda *x: None)
    fnames = {}
    if a.funcs:
        frows = []
        with open(a.funcs, encoding="utf-8") as fh:
            for line in fh:
                t = line.rstrip("\n").split("\t")
                if not line.strip() or line.startswith("#"):
                    continue
                st, sz = int(t[0], 16), int(t[1], 16)
                if not img.in_code(st) or st & 3:
                    raise SystemExit("lift.py: --funcs: %08x is not in the code ranges" % st)
                frows.append((st, sz))
                fnames[st] = t[2] if len(t) > 2 else ""
        disc.set_funcs(frows)
        seeds += [st for st, _ in frows]
    ovmods = []   # --overlay-set: (k, image of main + overlay k, its discovery)
    if a.overlay_set:
        base0 = None
        for k, spec in enumerate(a.overlay_set):
            parts = spec.rsplit(":", 3)
            if len(parts) == 4 and "-" in parts[3]:   # 2.2: FILE:BASE:CODE_END:LO-HI[,LO-HI] (extra overlay code ranges)
                of, ob, oe = parts[:3]
                extra = [tuple(int(v, 16) for v in r.split("-")) for r in parts[3].split(",")]
            else:
                of, ob, oe = spec.rsplit(":", 2)
                extra = []
            ob, oe = int(ob, 16), int(oe, 16)
            base0 = ob if base0 is None else base0
            if ob != base0:
                raise SystemExit("lift.py: --overlay-set: every overlay must load at the same base (%08x != %08x)" % (ob, base0))
            ik = Image(a.elf)
            ik.code = list(img.code)
            ik.add_overlay(of, ob, oe, extra)
            # pointer words in the overlay's data that name its own code (Metrowerks keeps constructor tables and vtables there)
            ptrs = []
            for x in range(ik.ov["hi"], ik.ov["base"] + ik.ov["size"] - 3, 4):
                w = ik.word(x)
                if w is not None and ik.in_ov(w) and not w & 3:
                    ptrs.append(w)
            # 2.2: the main program's data also names overlay code (C++ vtables of overlay classes live in the main ELF: UN5 0x60DCE4 ->
            # ADV 0x725410). A word that points into this overlay seeds it only where the overlay has a function start there (a
            # prologue, or the first word after an unconditional jump, its delay slot and zero padding): the other overlays at the
            # same addresses hold unrelated code, and seeding them there would split their functions.
            def _ov_start(v, _ik=ik):
                x = _ik.word(v)
                if not _ik.in_ov(v) or x is None or x == 0 or r5900.decode(x, v).kind == "unknown":
                    return False
                if (x >> 16) == 0x27BD and x & 0x8000:
                    return True
                k = v - 4
                while _ik.in_ov(k) and _ik.word(k) == 0:
                    k -= 4
                if not _ik.in_ov(k - 4):
                    return False
                return r5900.decode(_ik.word(k - 4), k - 4).mnemonic in ("jr", "j") or r5900.decode(_ik.word(k), k).mnemonic in ("jr", "j")
            mainptrs = set()
            for va, off, fs, ms in img.segs:
                for x in range(va, va + fs - 3, 4):
                    w = img.word(x)
                    if w is not None and not w & 3 and _ov_start(w):
                        mainptrs.add(w)
            ik.ov["main_ptr_seeds"] = len(mainptrs)
            dk = Discovery(ik, log=lambda *x: None)
            dk.run(seeds + ptrs + sorted(mainptrs))
            ovmods.append((k, ik, dk))
            seeds = seeds + sorted(e for e in dk.funcs if not ik.in_ov(e))   # the main functions this overlay reaches are main entries
    disc.run(seeds)
    em = Emitter(img, disc, prefix="iopfn" if a.iop else "fn")
    em.bt3_hooks = a.bt3_session_hooks
    em.bt3_view = a.bt3_view_hooks
    if em.bt3_view and any(e not in disc.funcs for e in BT3_VIEW_ENTRIES):
        raise SystemExit("lift.py: a BT3 view hook address is not a lifted function entry")
    if em.bt3_hooks and any(e not in disc.funcs for e in BT3_HOOK_ENTRIES):
        raise SystemExit("lift.py: BT3 session hook functions missing; supply the matched function table")
    em.prof_index = dict((e, k) for k, e in enumerate(sorted(disc.funcs)))
    funcs = []
    for e in sorted(disc.funcs):
        funcs.append((e, em.emit_function(disc.funcs[e])))
    if em.bt3_view:
        for entry, body in funcs:
            if entry in BT3_VIEW_PRE and not any("bt3-view-entry" in line for line in body):
                raise SystemExit("lift.py: BT3 view entry hook %08x was not emitted" % entry)
            if entry in BT3_VIEW_POST and (not any("nimbus_ps2_bt3_view(" in line for line in body) or any("TAIL(" in line for line in body)):
                raise SystemExit("lift.py: BT3 view hook %08x has a tail exit or no normal return" % entry)
        if a.hand and any(r["addr"] in BT3_VIEW_ENTRIES for r in load_hand(a.hand)):
            raise SystemExit("lift.py: a BT3 view hook function cannot also be replaced by --hand")
    if em.bt3_hooks:
        for entry, body in funcs:
            if entry in BT3_HOOK_ENTRIES and (not any("nimbus_ps2_bt3_post" in line for line in body) or any("TAIL(" in line and "bt3-after-body-tail" not in line for line in body)):
                raise SystemExit("lift.py: BT3 hook %08x has an uncovered tail exit or no normal return" % entry)
        if a.hand and any(r["addr"] in BT3_HOOK_ENTRIES for r in load_hand(a.hand)):
            raise SystemExit("lift.py: BT3 hook function cannot also be replaced by --hand")
    ovout = []   # --overlay-set: (k, image, emitter, [(entry, body)])
    for k, ik, dk in ovmods:
        ek = Emitter(ik, dk, prefix="ov%d" % k)
        def symk(e, _ek=ek, _ik=ik, _k=k):
            if _ik.in_ov(e):
                return "%s_%08x" % (_ek.prefix, e)
            if e not in disc.funcs:
                raise SystemExit("lift.py: --overlay-set: overlay %d reaches %08x, which is not a lifted main-program function" % (_k, e))
            return "fn_%08x" % e
        ek.sym = symk
        ek.prof_index = {}
        ovout.append((k, ik, ek, [(e, ek.emit_function(dk.funcs[e])) for e in sorted(dk.funcs) if ik.in_ov(e)]))
    hand_files, hand_place, hand_rep, hand_facts = ({}, {}, [], []) if not a.hand else hand_bind(a, img, disc, em, funcs)
    problems = []
    for e in sorted(disc.funcs):
        for pa, why in sorted(disc.funcs[e].problems):
            problems.append({"function": "%08x" % e, "address": "%08x" % pa, "problem": why})
    if a.strict and (em.trap_records or em.counts["trap_ds_branch"] or any(ek.trap_records or ek.counts["trap_ds_branch"] for _, _, ek, _ in ovout)):
        print("lift.py: --strict: %d unsupported, %d ds-branch" % (len(em.trap_records) + sum(len(ek.trap_records) for _, _, ek, _ in ovout),
              em.counts["trap_ds_branch"] + sum(ek.counts["trap_ds_branch"] for _, _, ek, _ in ovout)), file=sys.stderr)
        sys.exit(1)
    os.makedirs(a.out, exist_ok=True)
    for fn in os.listdir(a.out):
        if fn.endswith(".c") or fn.endswith(".h") or fn in ("MANIFEST.txt", "SOURCE.sha256", "LIFT-REPORT.json", "FUNCTIONS.tsv", "HY-FACTS.tsv"):
            os.remove(os.path.join(a.out, fn))
    if a.hand and os.path.isdir(os.path.join(a.out, "hy_src")):
        import shutil
        shutil.rmtree(os.path.join(a.out, "hy_src"))   # --hand: the natives copied by the previous lift into this (game-derived) folder
    pre = PREAMBLE.replace("%(ver)s", LIFTER_VERSION)
    if a.standalone and not a.iop:
        # A CPU-only callback can yield without switching the guest PC.
        pre = pre.replace("if (c->pc != (R)) return;", "if (c->budget <= 0 || c->pc != (R)) return;")
    if a.bt3_view_hooks:
        pre += "\nvoid nimbus_ps2_bt3_view(NimbusPs2Ctx*, uint32_t);\nint nimbus_ps2_bt3_view_pre(NimbusPs2Ctx*, uint32_t);\n"
    if a.bt3_session_hooks:
        pre += "\nvoid nimbus_ps2_bt3_post(NimbusPs2Ctx*, uint32_t);\nint nimbus_ps2_bt3_can_run(NimbusPs2Ctx*);\n"
    if a.iop:
        pre = iop_preamble(pre)
    if a.io_kseg1:   # 2.2 opt-in: kseg1 0xB.. is I/O as well (one extra test on the cold IO path of every access)
        if a.iop: raise SystemExit("lift.py: --io-kseg1 is for EE lifts only")
        old_io = "#define IO(a) __builtin_expect(NIMBUS_PS2_IS_IO(a), 0)"
        if pre.count(old_io) != 1: raise SystemExit("lift.py: --io-kseg1: IO() line not found once in the preamble")
        pre = pre.replace(old_io, "#define IO(a) __builtin_expect(NIMBUS_PS2_IS_IO(a) | ((((uint32_t)(a)) >> 28) == 0xBu), 0)   /* --io-kseg1 */")
    protos = ["FN(%s);" % em.sym(e) for e, _ in funcs] + ["FN(%s);" % ek.sym(e) for _, _, ek, fk in ovout for e, _ in fk]
    if PROF:
        pre += ("/* --prof: dev counters (host-side statistics only; never guest-visible) */\n"
                "extern uint64_t nimbus_ps2_prof_calls[%d], nimbus_ps2_prof_cycles[%d];\n"
                "#define NPROF_CALL(i) (nimbus_ps2_prof_calls[i]++)\n#define NPROF_CYC(i, n) (nimbus_ps2_prof_cycles[i] += (n))\n" % (len(funcs), len(funcs)))
    files = {}
    files["ps2_lift.h"] = "#pragma once\n" + pre + "\n".join(protos) + "\n"
    ntu = max(1, min(a.tus, len(funcs) + sum(len(fk) for _, _, _, fk in ovout)))
    # balance TUs by line count, keeping address order
    tufuncs = funcs + [x for _, _, _, fk in ovout for x in fk]   # --overlay-set: the overlay modules join the TUs (without it: funcs)
    total = sum(len(b) for _, b in tufuncs)
    per = total // ntu + 1
    tus, cur, curn = [], [], 0
    for e, b in tufuncs:
        cur.append(hand_place.get(e, b))   # --hand: a bound function's body moves to hy_bind.c; the TU split is computed as without --hand
        curn += len(b)
        if curn >= per and len(tus) < ntu - 1:
            tus.append(cur)
            cur, curn = [], 0
    if cur:
        tus.append(cur)
    names = []
    for ti, bodies in enumerate(tus):
        nm = "tu_%03d.c" % ti
        files[nm] = '#include "ps2_lift.h"\n' + "\n".join("\n".join(b) for b in bodies) + "\n"
        names.append(nm)
    if a.hand:
        files.update(hand_files)
        names.append("hy_bind.c")   # the other copied files are #included by hy_bind.c
    # dispatch table: one owner per address (function whose entry is the greatest <= addr, else the lowest entry)
    rows = []
    for addr in sorted(em.entries):
        cands = em.entries[addr]
        kinds = 0
        for kd, _ in cands:
            kinds |= kd
        owners = sorted(set(e for _, e in cands))
        le = [e for e in owners if e <= addr]
        own = le[-1] if le else owners[0]
        rows.append((addr, own, kinds))
    ov = img.ov
    ovrows = [r for r in rows if img.in_ov(r[0])]
    if ov:
        rows = [r for r in rows if not img.in_ov(r[0])]   # main table and overlay table are separate (ADR-4 of the PSP port)
    disp = ['#include "ps2_lift.h"', "#include \"nimbus_ps2_program.h\"",
            "static const NimbusPs2Entry g_entries[%d] = {" % len(rows)]
    for addr, own, kinds in rows:
        disp.append("  {%s, %s, %du}," % (U(addr), em.sym(own), kinds))
    disp += ["};"]
    if ov:
        disp.append("static const NimbusPs2Entry g_ov_entries[%d] = {" % len(ovrows))
        for addr, own, kinds in ovrows:
            disp.append("  {%s, %s, %du}," % (U(addr), em.sym(own), kinds))
        disp += ["};",
                 "__attribute__((visibility(\"default\"))) void nimbus_ps2_game_dispatch(NimbusPs2Ctx* c) {",
                 "  uint32_t t = c->pc; const NimbusPs2Entry* e = g_entries; size_t lo = 0, hi = %du;" % len(rows),
                 "  if (__builtin_expect((uint32_t)(t - %s) < %s, 0)) { /* overlay code: only while the guard holds */" % (U(ov["lo"]), U(ov["hi"] - ov["lo"])),
                 "    if (!nimbus_ps2_overlay_enter(c, 0u)) return;",
                 "    e = g_ov_entries; hi = %du; }" % len(ovrows),
                 "  while (lo < hi) { size_t mid = lo + ((hi - lo) >> 1); uint32_t a = e[mid].guest_addr;",
                 "    if (a == t) { e[mid].fn(c); return; } if (a < t) lo = mid + 1; else hi = mid; }",
                 "  nimbus_ps2_trap(c, NIMBUS_PS2_TRAP_NO_ENTRY, t, c->r[31].u32[0]);",
                 "}",
                 "static const NimbusPs2Overlay g_ov[1] = { { \"%s\", \"%s\", %s, %s, %s, %s, 0x%016xull, g_ov_entries, %du } };" % (
                     ov["name"], ov["sha256"], U(ov["base"]), U(ov["size"]), U(ov["lo"]), U(ov["hi"] - ov["lo"]), ov["fnv1a64"], len(ovrows))]
    elif ovout:
        def owner_rows(entries, keep):
            out = []
            for addr in sorted(entries):
                if not keep(addr):
                    continue
                cands = entries[addr]; kinds = 0
                for kd, _ in cands:
                    kinds |= kd
                owners = sorted(set(e for _, e in cands)); le = [e for e in owners if e <= addr]
                out.append((addr, le[-1] if le else owners[0], kinds))
            return out
        lo_all = min(ik.ov["lo"] for _, ik, _, _ in ovout); hi_all = max(ik.ov.get("hi_ext", ik.ov["hi"]) for _, ik, _, _ in ovout)
        ovtabs = []
        for k, ik, ek, fk in ovout:
            orows = owner_rows(ek.entries, ik.in_ov)
            ovtabs.append((k, ik, len(orows)))
            disp.append("static const NimbusPs2Entry g_ov%d_entries[%d] = {" % (k, len(orows)))
            for addr, own, kinds in orows:
                disp.append("  {%s, %s, %du}," % (U(addr), ek.sym(own), kinds))
            disp.append("};")
        disp += ["static const NimbusPs2Overlay g_ov[%d] = {" % len(ovtabs)]
        for k, ik, n in ovtabs:
            o = ik.ov
            disp.append("  { \"%s\", \"%s\", %s, %s, %s, %s, 0x%016xull, g_ov%d_entries, %du }," % (
                o["name"], o["sha256"], U(o["base"]), U(o["size"]), U(o["lo"]), U(o["hi"] - o["lo"]), o["fnv1a64"], k, n))
        disp += ["};",
                 "__attribute__((visibility(\"default\"))) void nimbus_ps2_game_dispatch(NimbusPs2Ctx* c) {",
                 "  uint32_t t = c->pc; const NimbusPs2Entry* e = g_entries; size_t lo = 0, hi = %du;" % len(rows),
                 "  if (__builtin_expect((uint32_t)(t - %s) < %s, 0)) { /* the overlay slot: the table of the overlay identified in RAM (--overlay-set) */" % (U(lo_all), U(hi_all - lo_all)),
                 "    const NimbusPs2Overlay* o = nimbus_ps2_overlay_which(c); if (!o) return;",
                 "    e = o->entries; hi = o->entry_count; }",
                 "  while (lo < hi) { size_t mid = lo + ((hi - lo) >> 1); uint32_t a = e[mid].guest_addr;",
                 "    if (a == t) { e[mid].fn(c); return; } if (a < t) lo = mid + 1; else hi = mid; }",
                 "  nimbus_ps2_trap(c, NIMBUS_PS2_TRAP_NO_ENTRY, t, c->r[31].u32[0]);",
                 "}"]
    else:
        disp += ["__attribute__((visibility(\"default\"))) void nimbus_ps2_game_dispatch(NimbusPs2Ctx* c) {",
                 "  uint32_t t = c->pc; size_t lo = 0, hi = %du;" % len(rows),
                 "  while (lo < hi) { size_t mid = lo + ((hi - lo) >> 1); uint32_t a = g_entries[mid].guest_addr;",
                 "    if (a == t) { g_entries[mid].fn(c); return; } if (a < t) lo = mid + 1; else hi = mid; }",
                 "  nimbus_ps2_trap(c, NIMBUS_PS2_TRAP_NO_ENTRY, t, c->r[31].u32[0]);",
                 "}"]
    disp += ["static const NimbusPs2CodeRange g_code[] = {%s};" % ", ".join("{%s, %s}" % (U(lo), U(hi - lo)) for lo, hi, _ in img.code),
             "static const NimbusPs2Program g_prog = { NIMBUS_PS2_PROGRAM_ABI, sizeof(NimbusPs2Program), %s, \"%s\", \"%s\"," % ("NIMBUS_PS2_QUAL_OVERLAYS" if ov or ovout else "0", a.game_id, img.sha256),
             "  g_code, %d, g_entries, %d, 0, 0, %d, %d, NIMBUS_PS2_CTX_ABI, sizeof(NimbusPs2Ctx), %s, 0, 0, %d, NIMBUS_PS2_LIFT_COST_MODEL%s };" % (
                 len(img.code), len(rows), em.counts["instructions"] + sum(ek.counts["instructions"] for _, _, ek, _ in ovout),
                 em.counts["trap_unsupported"] + sum(ek.counts["trap_unsupported"] for _, _, ek, _ in ovout), U(img.entry), 2,
                 ", g_ov, 1" if ov else (", g_ov, %d" % len(ovout) if ovout else "")),
             "static const NimbusPs2Program* prog(void) { return &g_prog; }",
             "static const NimbusPs2NativeModule g_mod = { NIMBUS_PS2_NATIVE_MODULE_ABI, sizeof(NimbusPs2NativeModule), \"%s\", \"%s\", \"%s-%s\", prog };" % (
                 a.game_id, LIFTER_VERSION, a.game_id, LIFTER_VERSION),
             "__attribute__((visibility(\"default\"))) const NimbusPs2NativeModule* nimbus_ps2_get_module(void) { return &g_mod; }"]
    if a.bt3_view_hooks:
        disp += ["static const uint32_t g_bt3_view[] = {1u, %du, %s};" % (len(BT3_VIEW_ENTRIES), ", ".join(U(e) for e in BT3_VIEW_ENTRIES)),
                 "NIMBUS_PS2_GAME_EXPORT const uint32_t* nimbus_ps2_bt3_view_v1(void) { return g_bt3_view; }"]
    if a.bt3_session_hooks:
        disp += ["static const uint32_t g_bt3_hooks[] = {1u, 7u, %s};" % ", ".join(U(e) for e in BT3_HOOK_ENTRIES),
                 "NIMBUS_PS2_GAME_EXPORT const uint32_t* nimbus_ps2_bt3_hooks_v1(void) { return g_bt3_hooks; }",
                 "#if defined(NIMBUS_PS2_SESSION_SOURCE_ID) && !defined(NIMBUS_PS2_HY_TWIN) && !defined(NIMBUS_PS2_HY_CAPTURE) && !defined(NIMBUS_PS2_HY_HARNESS)",
                 "NIMBUS_PS2_GAME_EXPORT const char* nimbus_ps2_bt3_source_v1(void) { return NIMBUS_PS2_SESSION_SOURCE_ID; }",
                 "#else",
                 "NIMBUS_PS2_GAME_EXPORT const char* nimbus_ps2_bt3_source_v1(void) { return 0; }",
                 "#endif"]
    if PROF:
        disp += ["uint64_t nimbus_ps2_prof_calls[%d], nimbus_ps2_prof_cycles[%d];" % (len(funcs), len(funcs)),
                 "static const uint32_t g_prof_addr[%d] = { %s };" % (len(funcs), ", ".join(U(e) for e, _ in funcs)),
                 "typedef struct NimbusPs2Prof { uint32_t count; const uint32_t* addr; uint64_t* calls; uint64_t* cycles; } NimbusPs2Prof;",
                 "static const NimbusPs2Prof g_prof = { %d, g_prof_addr, nimbus_ps2_prof_calls, nimbus_ps2_prof_cycles };" % len(funcs),
                 "__attribute__((visibility(\"default\"))) const NimbusPs2Prof* nimbus_ps2_get_prof(void) { return &g_prof; }"]
    if a.bt3_session_hooks:
        disp = bt3_guard_dispatch(disp)
    files["dispatch.c"] = "\n".join(disp) + "\n"
    names.append("dispatch.c")
    h = hashlib.sha256()
    for nm in sorted(files):
        if "/" in nm:   # --hand: hy_src/<native>.c
            os.makedirs(os.path.dirname(os.path.join(a.out, nm)), exist_ok=True)
        with open(os.path.join(a.out, nm), "w", newline="\n") as fh:
            fh.write(files[nm])
        h.update(nm.encode() + b"\0" + files[nm].encode())
    with open(os.path.join(a.out, "MANIFEST.txt"), "w") as fh:
        fh.write("\n".join(names) + "\n")
    with open(os.path.join(a.out, "SOURCE.sha256"), "w") as fh:
        fh.write("%s  lifted-source (%s, elf %s)\n" % (h.hexdigest(), LIFTER_VERSION, img.sha256))
    kinds = {}
    for _, _, kd in rows:
        for bit, nm in ((1, "function"), (2, "after_call"), (4, "budget"), (8, "jump_table"), (16, "callback"), (32, "after_syscall")):
            if kd & bit:
                kinds[nm] = kinds.get(nm, 0) + 1
    unused = ["%08x:%08x" % k for k, v in SPIN_SKIP.items() if not v]
    if unused: raise SystemExit("lift.py: --spin-skip site(s) never emitted as a back edge: " + " ".join(unused))
    rep = {"lifter": LIFTER_VERSION, "elf_sha256": img.sha256, "entry": "%08x" % img.entry,
           "code_sections": [[("%08x" % lo), ("%08x" % hi), nm] for lo, hi, nm in img.code],
           "discovery": disc.counts, "emit": em.counts, "dispatch_entries": len(rows), "entry_kinds": kinds,
           "tus": len(names), "source_sha256": h.hexdigest(), "problems": problems[:500], "problem_count": len(problems),
           "unsupported": em.trap_records[:500]}
    if a.bt3_view_hooks:
        rep["bt3_view_hooks"] = {"abi": 1, "post_return": ["%08x" % e for e in BT3_VIEW_ENTRIES]}
    if a.bt3_session_hooks:
        rep["bt3_session_hooks"] = {"abi": 1, "post_return": ["%08x" % e for e in BT3_HOOK_ENTRIES], "after_body_tails": {"%08x" % e: ["%08x" % x for x in tail] for e, tail in BT3_HOOK_TAILS.items()}}
    if ov:
        rep["overlay"] = {"name": ov["name"], "sha256": ov["sha256"], "base": "%08x" % ov["base"], "size": ov["size"],
                          "code": ["%08x" % ov["lo"], "%08x" % ov["hi"]], "code_fnv1a64": "%016x" % ov["fnv1a64"],
                          "code_sha256": ov["code_sha256"], "entries": len(ovrows), "main_entries": len(rows),
                          "functions": len([e for e in disc.funcs if img.in_ov(e)])}
    if ovout:
        rep["overlay_set"] = [{"module": "ov%d" % k, "name": ik.ov["name"], "sha256": ik.ov["sha256"], "base": "%08x" % ik.ov["base"], "size": ik.ov["size"],
                               "code": ["%08x" % ik.ov["lo"], "%08x" % ik.ov["hi"]], "code_fnv1a64": "%016x" % ik.ov["fnv1a64"], **({"extra_code": ["%08x-%08x" % x for x in ik.ov["extra"]]} if ik.ov.get("extra") else {}), "main_ptr_seeds": ik.ov.get("main_ptr_seeds", 0),
                               "functions": len(fk), "instructions": ek.counts["instructions"], "unsupported": len(ek.trap_records)} for k, ik, ek, fk in ovout]
    if a.funcs:
        # sidecar for the hot-function planner: one line per lifted function (not part of SOURCE.sha256)
        with open(os.path.join(a.out, "FUNCTIONS.tsv"), "w", newline="\n") as fh:
            fh.write("#entry\tend\tinstructions\timage\tknown\tinterior_entries\tjump_tables\tname\n")
            for e in sorted(disc.funcs):
                f = disc.funcs[e]
                fh.write("%08x\t%08x\t%d\t%s\t%d\t%d\t%d\t%s\n" % (e, max(f.insns) + 4 if f.insns else e, len(f.insns), "ov" if img.in_ov(e) else "main",
                                                                1 if disc.extent_of(e) and disc.extent_of(e)[0] == e else 0, len(f.extra), len(f.jumptables), fnames.get(e, "")))
    if a.hand:
        rep["hand"] = hand_rep
        # sidecar for the native authors (not part of SOURCE.sha256): every block of every bound function with its charge, successors and
        # back-edges (the budget points where the lifted code may yield); a native charges the sum along the path it takes
        with open(os.path.join(a.out, "HY-FACTS.tsv"), "w", newline="\n") as fh:
            fh.write("#function\tname\tblock\tlabel\tcost\tsuccessors\tback_edges\n")
            fh.write("".join(l + "\n" for l in hand_facts))
    with open(os.path.join(a.out, "LIFT-REPORT.json"), "w") as fh:
        json.dump(rep, fh, indent=1, sort_keys=True)
    print("lift: %d functions, %d instructions, %d dispatch entries, %d TUs, %d problems, %d unsupported, source %s" % (
        len(funcs), em.counts["instructions"], len(rows), len(names), len(problems), len(em.trap_records), h.hexdigest()[:16]))
    for k, ik, ek, fk in ovout:
        print("lift: overlay ov%d %s: %d functions, %d instructions, %d unsupported" % (k, ik.ov["name"], len(fk), ek.counts["instructions"], len(ek.trap_records)))


if __name__ == "__main__":
    main()
