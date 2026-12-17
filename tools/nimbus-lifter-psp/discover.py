#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Function discovery + delay-slot-aware CFG for Allegrex images (lane: lifter, Nimbus 1.6).

Seeds, strongest first:
  strong  entry, exports, caller-given seeds, every jal / bal target reached from strong code (fixpoint)
  weak    pointer-table words in data/rodata that point into code, lui+addiu/ori constants in reached code that
          form a code address, linear-sweep jal targets, and (main only) gap starts in uncovered .text.
Weak seeds are validated (the walk must not hit unknown words, leave code, or branch in a delay slot); a weak target
that lies inside an already-discovered function becomes an extra entry of that function instead of a new function.

CFG rules: a branch/jump ends its block together with its delay slot; a branch-likely annuls the slot when not taken;
a delay slot that is itself a branch is flagged ('ds-branch') and becomes a trap in the emitter; a branch target that
lands on a delay slot gets its own block (the slot executes as a normal instruction there).  jal/bal/jalr end the block;
the return address (pc+8) is a 'resume' leader.  jr $ra is a return; jr other = jump table if the lui/addiu/sll/addu/lw
pattern with an sltiu bound proves the table, else 'unbounded' (scanned, unproven) or 'indirect' (runtime dispatch).

Nothing here claims closure: the report lists every unproven category with counts.
"""
import argparse
import bisect
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import allegrex  # noqa: E402

ALWAYS_IF_RS0 = {"bgez", "bgezl", "bgezal", "bgezall", "blez", "blezl"}
NEVER_IF_RS0 = {"bltz", "bltzl", "bltzal", "bltzall", "bgtz", "bgtzl"}
TERMINATORS = {"break", "eret", "halt"}


def branch_always(ins):
    if ins.mnemonic in ("beq", "beql") and ins.rs == ins.rt:
        return True
    return ins.mnemonic in ALWAYS_IF_RS0 and ins.rs == 0


def branch_never(ins):
    if ins.mnemonic in ("bne", "bnel") and ins.rs == ins.rt:
        return True
    return ins.mnemonic in NEVER_IF_RS0 and ins.rs == 0


def is_control(ins):
    return bool(ins.delay_slot)


class Function(object):
    __slots__ = ("image", "entry", "seed", "insns", "slots", "leaders", "extra_entries", "calls", "tailcalls",
                 "jumptables", "indirect_jumps", "indirect_calls", "returns", "problems", "hazards", "blocks",
                 "ext_jumps", "hle_calls", "backedge_targets")

    def __init__(self, image, entry, seed):
        self.image = image
        self.entry = entry
        self.seed = seed                 # category of the seed that created it
        self.insns = set()               # addresses executed as normal instructions
        self.slots = set()               # addresses executed as delay slots
        self.leaders = set()
        self.extra_entries = set()       # weak targets inside this function (entered via dispatcher)
        self.calls = []                  # (pc, target)   static calls (jal/bal) inside this image
        self.hle_calls = []              # (pc, stub)     jal to an import stub
        self.ext_jumps = []              # (pc, target, kind) j/jal to another image / overlay region / unknown
        self.tailcalls = []              # (pc, target)   edge to another function entry
        self.jumptables = {}             # jr pc -> dict(table, targets, proof)
        self.indirect_jumps = []         # jr (non-ra) pcs left to the runtime dispatcher
        self.indirect_calls = []         # jalr pcs
        self.returns = []                # jr $ra pcs
        self.problems = []               # (pc, kind, word)   unknown/out-of-code/... in reached code
        self.hazards = []                # (pc, kind)  ds-branch etc.
        self.blocks = []                 # [(start, [addrs], kind)]
        self.backedge_targets = set()


class Discovery(object):
    def __init__(self, image, weak=True, gaps=True, log=None):
        self.img = image
        self.weak = weak
        self.gaps = gaps
        self.cache = {}
        self.functions = {}              # entry -> Function
        self.entries = set()
        self.seed_kind = {}              # entry -> category
        self.rejected = []               # (addr, why, detail)
        self.ext_calls = []              # (from_pc, target, kind) for the driver (cross-image)
        self.log = log or (lambda *a: None)
        self.jt_targets = set()
        self.owner = {}                  # addr -> set(entry) of functions executing it as a normal instruction
        self.covered = set()             # normal + slot addresses of any function (monotonic; for gap seeding)
        self._pending = []
        self._extra = {}                 # function entry -> extra entries attached to it
        self.post_term_added = 0

    # ---- decode cache ----
    def insn(self, a):
        i = self.cache.get(a)
        if i is None:
            if not self.img.in_code(a):
                return None
            w = self.img.word(a)
            if w is None:
                return None
            i = allegrex.decode(w, a)
            self.cache[a] = i
        return i

    # ---- jump tables ----
    def _find_def(self, reg, a, lo, need=None):
        """Scan backward from a-4 to lo for the last writer of reg; return Insn or None."""
        k = a - 4
        r = "r%d" % reg
        while k >= lo:
            i = self.insn(k)
            if i is None or i.kind == "unknown":
                return None
            if r in i.writes:
                return i
            k -= 4
        return None

    def _const(self, d, lo, depth):
        """Value of the register written by d if it is a lui/addiu/ori constant chain, else None."""
        if d is None or depth <= 0:
            return None
        if d.mnemonic == "lui":
            return (d.imm << 16) & 0xFFFFFFFF
        if d.mnemonic in ("addiu", "ori") and d.rs:
            v = self._const(self._find_def(d.rs, d.pc, lo), lo, depth - 1)
            if v is None:
                return None
            return (v + d.imm) & 0xFFFFFFFF if d.mnemonic == "addiu" else v | d.imm
        return None

    def analyze_jr(self, ins, window=48):
        a = ins.pc
        lo = a - 4 * window
        reg = ins.rs
        d = self._find_def(reg, a, lo)
        if d is None or d.mnemonic != "lw":
            return None
        off = d.imm
        rb = d.rs
        add = self._find_def(rb, d.pc, lo)
        if add is None or add.mnemonic != "addu":
            return None
        base = None
        index = None
        shift_pc = None
        for r in (add.rs, add.rt):
            dd = self._find_def(r, add.pc, lo)
            if dd is None:
                continue
            if dd.mnemonic == "sll" and dd.sa == 2:
                index, shift_pc = dd.rt, dd.pc
            else:
                v = self._const(dd, lo, 3)
                if v is not None:
                    base = v
        if base is None or index is None:
            return None
        table = (base + off) & 0xFFFFFFFF
        bound = None
        # bound: sltiu t, index, N (before the shift, possibly in the slot of the bounds branch)
        k = shift_pc - 4
        while k >= lo:
            i = self.insn(k)
            if i is None or i.kind == "unknown":
                break
            if i.mnemonic == "sltiu" and i.rs == index:
                bound = i.imm & 0xFFFFFFFF
                break
            if ("r%d" % index) in i.writes and i.mnemonic != "sltiu":
                break
            k -= 4
        if bound is None:
            # the bounds check may follow the shift (slot scheduling); look between shift and jr too
            k = shift_pc + 4
            while k < a:
                i = self.insn(k)
                if i is not None and i.mnemonic == "sltiu" and i.rs == index:
                    bound = i.imm & 0xFFFFFFFF
                    break
                k += 4
        targets = []
        proof = "bounded"
        if bound is not None and 0 < bound <= 4096:
            for n in range(bound):
                w = self.img.word(table + 4 * n)
                if w is None or not self.img.in_code(w) or w & 3:
                    return {"table": table, "targets": [], "proof": "bad-entry", "bound": bound}
                targets.append(w)
        else:
            proof = "unbounded"
            for n in range(1024):
                w = self.img.word(table + 4 * n)
                if w is None or not self.img.in_code(w) or w & 3:
                    break
                targets.append(w)
            if not targets:
                return None
        return {"table": table, "targets": targets, "proof": proof, "bound": bound}

    # ---- walking one function ----
    def walk(self, entry, seed, func_entries, validate=False):
        f = Function(self.img, entry, seed)
        f.leaders.add(entry)
        work = [entry]
        img = self.img

        def edge(src, t):
            if t != entry and t in func_entries:
                f.tailcalls.append((src, t))
                return
            if t <= src:
                f.backedge_targets.add(t)
            if t not in f.leaders:
                f.leaders.add(t)
                work.append(t)

        while work:
            if validate and any(not (x[1] == 0 or 0x08800000 <= x[1] < 0x0A000000) for x in f.ext_jumps):
                bad = [x for x in f.ext_jumps if not (x[1] == 0 or 0x08800000 <= x[1] < 0x0A000000)][0]
                f.problems.append((bad[0], "implausible-target", None))
                return f
            a = work.pop()
            while True:
                if a in f.insns:
                    break
                if a != entry and a in func_entries:
                    f.tailcalls.append((a - 4, a))   # fallthrough into another function: tail call
                    break
                ins = self.insn(a)
                if ins is None:
                    f.problems.append((a, "out-of-code", None))
                    if validate:
                        return f
                    break
                f.insns.add(a)
                if ins.kind == "unknown":
                    f.problems.append((a, "unknown", ins.word))
                    if validate:
                        return f
                    break
                if ins.kind == "vfpu" and ins.mnemonic == "UNKNOWN-VFPU":
                    f.problems.append((a, "unknown-vfpu", ins.word))
                    if validate:
                        return f
                    break
                if ins.mnemonic in TERMINATORS:
                    break
                if not is_control(ins):
                    a += 4
                    continue
                # control transfer with delay slot
                s = self.insn(a + 4)
                if s is None or s.kind == "unknown" or s.mnemonic == "UNKNOWN-VFPU":
                    f.problems.append((a + 4, "slot-unknown" if s is not None else "slot-out-of-code",
                                       s.word if s is not None else None))
                    if s is not None:
                        f.slots.add(a + 4)
                    if validate:
                        return f
                    break
                f.slots.add(a + 4)
                if s.delay_slot:
                    f.hazards.append((a, "ds-branch"))
                    if validate:
                        f.problems.append((a, "ds-branch", ins.word))
                        return f
                    break
                mn = ins.mnemonic
                nxt = a + 8
                if ins.kind == "branch" or (ins.kind == "vfpu" and ins.target is not None and mn != "j"):
                    t = ins.target
                    link = ins.is_call
                    if link:
                        if not branch_never(ins):
                            self._call(f, a, t, func_entries)
                        f.leaders.add(nxt)
                        work.append(nxt)
                        break
                    if not branch_never(ins):
                        if img.in_code(t):
                            edge(a, t)
                        else:
                            f.ext_jumps.append((a, t, "branch-out"))
                    if not branch_always(ins):
                        edge(a, nxt)
                    break
                if mn == "j":
                    t = ins.target
                    if img.in_code(t):
                        edge(a, t)
                    else:
                        f.ext_jumps.append((a, t, self._classify_ext(t)))
                    break
                if mn == "jal":
                    self._call(f, a, ins.target, func_entries)
                    f.leaders.add(nxt)
                    work.append(nxt)
                    break
                if mn == "jalr":
                    f.indirect_calls.append(a)
                    f.leaders.add(nxt)
                    work.append(nxt)
                    break
                if mn == "jr":
                    if ins.rs == 31:
                        f.returns.append(a)
                        break
                    jt = self.analyze_jr(ins)
                    if jt and jt["targets"] and jt["proof"] in ("bounded", "unbounded"):
                        f.jumptables[a] = jt
                        for t in jt["targets"]:
                            self.jt_targets.add(t)
                            if t not in f.leaders:
                                f.leaders.add(t)
                                work.append(t)
                    else:
                        f.indirect_jumps.append(a)
                    break
                # any other delay-slot instruction (eret has none) -> treat as unknown control
                f.problems.append((a, "unhandled-control", ins.word))
                break
        return f

    def _classify_ext(self, t):
        img = self.img
        if t in img.stubs:
            return "stub"
        if img.overlay_region and img.overlay_region[0] <= t < img.overlay_region[1]:
            return "overlay-region"
        return "external"

    def _call(self, f, a, t, func_entries):
        img = self.img
        if t in img.stubs:
            f.hle_calls.append((a, t))
        elif img.in_code(t):
            f.calls.append((a, t))
        else:
            k = self._classify_ext(t)
            f.ext_jumps.append((a, t, "call-" + k))
            self.ext_calls.append((a, t, k))

    # ---- driver ----
    def add_seed(self, a, kind):
        if a in self.entries or not self.img.in_code(a) or a & 3:
            return False
        self.entries.add(a)
        self.seed_kind[a] = kind
        self._pending.append(a)
        # functions whose body contains the new entry are cut there: re-walk them
        for e in sorted(self.owner.get(a, ())):
            if e != a and e in self.functions:
                self._unindex(self.functions.pop(e))
                self._pending.append(e)
        return True

    def _index(self, f):
        for a in f.insns:
            self.owner.setdefault(a, set()).add(f.entry)
        self.covered |= f.insns
        self.covered |= f.slots

    def _unindex(self, f):
        for a in f.insns:
            s = self.owner.get(a)
            if s is not None:
                s.discard(f.entry)
                if not s:
                    del self.owner[a]

    def _strong_fixpoint(self):
        while self._pending:
            e = self._pending.pop()
            if e in self.functions or e not in self.entries:
                continue
            f = self.walk(e, self.seed_kind[e], self.entries)
            self.functions[e] = f
            self._index(f)
            for (_pc, t) in f.calls:
                if t not in self.entries:
                    self.add_seed(t, "call")
            # extra entries previously attached to a re-walked function: re-attach
            for x in list(self._extra.get(e, ())):
                if x in f.insns:
                    f.extra_entries.add(x)
                    f.leaders.add(x)

    def _containing(self, a):
        """Functions whose normal instructions include a (sorted by entry)."""
        return [self.functions[e] for e in sorted(self.owner.get(a, ())) if e in self.functions]

    def _weak_candidates(self):
        img = self.img
        cands = []
        # pointer words in data ranges
        for lo, hi in img.data:
            for p in range(lo + (-lo & 3), hi - 3, 4):
                w = img.word(p)
                if w is not None and not w & 3 and img.in_code(w):
                    cands.append((w, "data-ptr"))
        # lui+addiu/ori constants and linear-sweep jal targets inside code ranges
        for lo, hi in img.code:
            last_lui = {}
            for p in range(lo, hi, 4):
                i = self.insn(p)
                if i is None:
                    continue
                if i.mnemonic == "lui":
                    last_lui[i.rt] = (p, (i.imm << 16) & 0xFFFFFFFF)
                elif i.mnemonic in ("addiu", "ori") and i.rs in last_lui and p - last_lui[i.rs][0] <= 64:
                    hi16 = last_lui[i.rs][1]
                    v = (hi16 + i.imm) & 0xFFFFFFFF if i.mnemonic == "addiu" else hi16 | i.imm
                    if img.in_code(v) and not v & 3:
                        cands.append((v, "code-const"))
                elif i.mnemonic == "jal" and img.in_code(i.target):
                    cands.append((i.target, "sweep-jal"))
                if i.delay_slot or i.mnemonic in TERMINATORS:
                    last_lui = {}
        return cands

    def _try_weak(self, a, kind):
        if a in self.entries:
            return
        if a in self.jt_targets and kind != "sweep-jal":
            return
        inside = self._containing(a)
        if inside:
            inside[0].extra_entries.add(a)
            inside[0].leaders.add(a)
            self._extra.setdefault(inside[0].entry, set()).add(a)
            self.seed_kind.setdefault(a, "extra-" + kind)
            return
        f = self.walk(a, kind, self.entries | {a}, validate=True)
        if f.problems:
            p = f.problems[0]
            self.rejected.append((a, kind, "%s@%08x" % (p[1], p[0])))
            return
        self.add_seed(a, kind)
        self._strong_fixpoint()

    def _gap_seeds(self):
        """Walk uncovered code (main only).  Zero words are padding; each uncovered non-zero word is tried in order
        (a rejected start moves on by one word)."""
        img = self.img
        added = 0
        for lo, hi in img.code:
            p = lo
            while p < hi:
                if p in self.covered or img.word(p) == 0:
                    p += 4
                    continue
                before = len(self.entries)
                self._try_weak(p, "gap")
                if len(self.entries) > before:
                    added += 1
                p += 4
        return added

    def _post_terminator_seeds(self):
        """Uncovered code right after an unconditional jump / return (the next function after a function's last block).
        Candidate p = first non-zero word after the delay slot; accepted when the weak walk validates AND (a prologue
        `addiu $sp,$sp,-N` sits in its first 4 instructions, or the walk returns with jr $ra after >= 3 instructions).
        Repeats until nothing new (each accepted function ends in a terminator too).  Returns the number added."""
        img = self.img
        added = 0
        tried = set()
        while True:
            cands = set()
            for f in list(self.functions.values()):
                for a in f.insns:
                    i = self.insn(a)
                    if i is None:
                        continue
                    if i.mnemonic in ("j", "jr") or (i.kind == "branch" and branch_always(i) and not i.is_call):
                        p = a + 8
                    elif i.mnemonic in TERMINATORS:
                        p = a + 4
                    else:
                        continue
                    while img.in_code(p) and img.word(p) == 0 and p not in self.covered:
                        p += 4
                    if img.in_code(p) and p not in self.covered and p not in tried:
                        cands.add(p)
            if not cands:
                return added
            new = 0
            for p in sorted(cands):
                tried.add(p)
                if p in self.covered or p in self.entries:
                    continue
                pro = False
                for k in range(4):
                    i = self.insn(p + 4 * k)
                    if i is not None and i.mnemonic == "addiu" and i.rs == 29 and i.rt == 29 and i.imm < 0:
                        pro = True
                        break
                if not pro:
                    f = self.walk(p, "post-term", self.entries | {p}, validate=True)
                    if f.problems or not f.returns or len(f.insns) < 3:
                        self.rejected.append((p, "post-term", "no prologue/return"))
                        continue
                before = len(self.entries)
                self._try_weak(p, "post-term")
                if len(self.entries) > before:
                    added += 1
                    new += 1
            if not new:
                return added

    def run(self, strong_seeds):
        img = self.img
        for a, kind in strong_seeds:
            self.add_seed(a, kind)
        self._strong_fixpoint()
        self.log("%s: strong fixpoint %d functions" % (img.name, len(self.functions)))
        if self.weak:
            cands = self._weak_candidates()
            order = {"sweep-jal": 0, "data-ptr": 1, "code-const": 2}
            seen = set()
            for a, kind in sorted(cands, key=lambda c: (order[c[1]], c[0])):
                if (a, kind) in seen:
                    continue
                seen.add((a, kind))
                self._try_weak(a, kind)
            self.log("%s: after weak seeds %d functions" % (img.name, len(self.functions)))
            n = self._post_terminator_seeds()
            self.post_term_added = n
            self.log("%s: post-terminator seeds added %d" % (img.name, n))
            if self.gaps:
                n = self._gap_seeds()
                self.log("%s: gap seeds added %d" % (img.name, n))
        self.finish()
        return self

    def add_external_seed(self, a, kind):
        """Seed from another image (cross-image call/jump); returns True if a new function was created."""
        if a in self.entries or not self.img.in_code(a):
            return False
        inside = self._containing(a)
        if inside:
            inside[0].extra_entries.add(a)
            inside[0].leaders.add(a)
            self._extra.setdefault(inside[0].entry, set()).add(a)
            self.seed_kind.setdefault(a, "extra-" + kind)
            return False
        self.add_seed(a, kind)
        self._strong_fixpoint()
        return True

    # ---- blocks ----
    def finish(self):
        for f in self.functions.values():
            self.build_blocks(f)

    def build_blocks(self, f):
        leaders = sorted(set(a for a in f.leaders if a in f.insns))
        lset = set(leaders)
        entries = self.entries
        blocks = []
        for L in leaders:
            addrs = []
            a = L
            kind = "fall"
            while True:
                ins = self.insn(a)
                addrs.append(a)
                if ins is None or ins.kind == "unknown":
                    kind = "problem"
                    break
                if ins.mnemonic in TERMINATORS:
                    kind = "terminator"
                    break
                if is_control(ins):
                    addrs.append(a + 4)
                    kind = "control"
                    break
                n = a + 4
                if n in lset or n not in f.insns or (n != f.entry and n in entries):
                    kind = "fall"
                    break
                a = n
            blocks.append((L, addrs, kind))
        f.blocks = blocks

    # ---- reporting ----
    def summary(self):
        img = self.img
        fs = self.functions.values()
        covered = set()
        nblocks = 0
        for f in fs:
            covered |= f.insns | f.slots
            nblocks += len(f.blocks)
        code_words = img.code_words()
        nonzero = 0
        for lo, hi in img.code:
            for p in range(lo, hi, 4):
                if img.word(p):
                    nonzero += 1
        cat = {}
        for e in self.functions:
            k = self.seed_kind.get(e, "?")
            cat[k] = cat.get(k, 0) + 1
        jt_b = sum(1 for f in fs for j in f.jumptables.values() if j["proof"] == "bounded")
        jt_u = sum(1 for f in fs for j in f.jumptables.values() if j["proof"] == "unbounded")
        prob = {}
        for f in fs:
            for p in f.problems:
                prob[p[1]] = prob.get(p[1], 0) + 1
        haz = {}
        for f in fs:
            for h in f.hazards:
                haz[h[1]] = haz.get(h[1], 0) + 1
        ext = {}
        for f in fs:
            for (_a, _t, k) in f.ext_jumps:
                ext[k] = ext.get(k, 0) + 1
        vf = sum(1 for a in covered if self.insn(a) is not None and self.insn(a).kind == "vfpu")
        vfu = sum(1 for a in covered if self.insn(a) is not None and self.insn(a).mnemonic == "UNKNOWN-VFPU")
        return {
            "image": img.name, "module_id": img.module_id, "sha256": img.sha256,
            "code_ranges": [[lo, hi] for lo, hi in img.code],
            "code_words": code_words, "nonzero_code_words": nonzero,
            "covered_words": len(covered),
            "coverage_of_nonzero": round(len(covered) / max(1, nonzero), 6),
            "functions": len(self.functions), "blocks": nblocks,
            "extra_entries": sum(len(f.extra_entries) for f in fs),
            "functions_by_seed": dict(sorted(cat.items())),
            "unproven": {
                "weak_seed_functions": sum(v for k, v in cat.items() if k in ("data-ptr", "code-const", "sweep-jal", "gap",
                                                                              "post-term")),
                "post_terminator_seeds_added": self.post_term_added,
                "jumptables_unbounded": jt_u,
                "indirect_jumps_runtime_dispatch": sum(len(f.indirect_jumps) for f in fs),
                "indirect_calls_jalr": sum(len(f.indirect_calls) for f in fs),
                "uncovered_nonzero_words": nonzero - len(covered & set(a for lo, hi in img.code for a in range(lo, hi, 4) if img.word(a))),
                "external_transfers": ext,
                "hazards": haz,
                "problems_in_reached_code": prob,
                "rejected_weak_seeds": len(self.rejected),
                "vfpu_words_reached": vf, "vfpu_undecoded_reached": vfu,
            },
            "jumptables_bounded": jt_b,
            "returns": sum(len(f.returns) for f in fs),
            "static_calls": sum(len(f.calls) for f in fs),
            "hle_calls": sum(len(f.hle_calls) for f in fs),
            "closure_claimed": False,
        }

    def to_json(self):
        out = []
        for e, f in sorted(self.functions.items()):
            out.append({
                "entry": "%08x" % e, "seed": f.seed, "insns": len(f.insns),
                "extra_entries": ["%08x" % a for a in sorted(f.extra_entries)],
                "blocks": [["%08x" % b[0], len(b[1]), b[2]] for b in f.blocks],
                "calls": ["%08x>%08x" % c for c in sorted(f.calls)],
                "hle_calls": ["%08x>%08x" % c for c in sorted(f.hle_calls)],
                "tailcalls": ["%08x>%08x" % c for c in sorted(set(f.tailcalls))],
                "jumptables": {"%08x" % a: {"table": "%08x" % j["table"], "proof": j["proof"], "n": len(j["targets"])}
                               for a, j in sorted(f.jumptables.items())},
                "indirect_jumps": ["%08x" % a for a in sorted(f.indirect_jumps)],
                "indirect_calls": ["%08x" % a for a in sorted(f.indirect_calls)],
                "problems": [["%08x" % p[0], p[1], ("%08x" % p[2]) if p[2] is not None else None] for p in sorted(f.problems)],
                "hazards": [["%08x" % h[0], h[1]] for h in sorted(f.hazards)],
                "ext": [["%08x" % x[0], "%08x" % x[1], x[2]] for x in sorted(f.ext_jumps)],
            })
        return {"summary": self.summary(), "functions": out,
                "rejected_weak_seeds": [["%08x" % r[0], r[1], r[2]] for r in sorted(self.rejected)]}


def strong_seeds(img):
    s = []
    if img.entry is not None and img.in_code(img.entry):
        s.append((img.entry, "entry"))
    for a, _n in img.exports:
        if img.in_code(a):
            s.append((a, "export"))
    s.extend(img.extra_seeds)
    return s


def main():
    import image as imagemod
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("elf")
    ap.add_argument("out_json")
    ap.add_argument("--imports-tsv")
    ap.add_argument("--no-weak", action="store_true")
    a = ap.parse_args()
    img = imagemod.load_main(a.elf, imports_tsv=a.imports_tsv)
    d = Discovery(img, weak=not a.no_weak, log=lambda m: print(m, file=sys.stderr)).run(strong_seeds(img))
    with open(a.out_json, "w") as fh:
        json.dump(d.to_json(), fh, indent=1, sort_keys=True)
        fh.write("\n")
    print(json.dumps(d.summary(), indent=1, sort_keys=True))


if __name__ == "__main__":
    main()
