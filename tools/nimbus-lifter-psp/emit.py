#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""C emitter for discovered Allegrex functions (lane: lifter, Nimbus 1.6).

One C function per discovered guest function, goto labels per block, operating on NimbusPspCtx (ADR-1) under the
contract in runtime/nimbus-cpu-psp/include/nimbus_psp_lift.h.  Output is ONE combined C file with section markers
(/*@PREAMBLE*/, /*@FUNC name*/, /*@TABLES*/, /*@MODULE*/) that compiles as is; split_tu.py splits it into many TUs.

Fatal by default: any unknown/unsupported instruction in reached code fails the build with address and word.
--trap-candidates turns them into explicit runtime traps that are counted in the qualification sidecar (never
qualifying; the flags are never set true by this tool).
"""
import hashlib
import json
import os
import shutil
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import discover  # noqa: E402

PREFIX_OPS = ("vpfxs", "vpfxt", "vpfxd")
PRIVILEGED = {"mfc0", "mtc0", "ei", "di", "eret", "halt", "mfic", "mtic"}
NOPS = {"nop", "ssnop", "ehb", "sync", "pref", "cache", "synci"}


class Unsupported(Exception):
    pass


REG_CACHE = [True]   # module switch (lift.py --no-reg-cache) for A/B measurements and debugging


def R(n):
    """Guest GPR as a C expression: a function-local copy (register caching; see Emitter.emit_function)."""
    if not REG_CACHE[0]:
        return "c->r[%d]" % n if n else "0u"
    return "r%d" % n if n else "0u"


def gprs(names):
    return set(int(x[1:]) for x in names if x[:1] == "r" and x[1:].isdigit() and x != "r0")


def U(v):
    return "0x%xu" % (v & 0xFFFFFFFF)


COST_MODEL_VERSION = 1
# Cost model v1 (ADR-4 section 3): 1 virtual cycle per instruction plus these extras. Versioned: any change bumps
# COST_MODEL_VERSION (it is part of the program and of save states).
COST_EXTRA = {"mult": 4, "multu": 4, "madd": 4, "maddu": 4, "msub": 4, "msubu": 4, "div": 35, "divu": 35,
              "div.s": 14, "sqrt.s": 14}
COST_EXTRA_PREFIX = (("vmmul", 15), ("vtfm", 8), ("vhtfm", 8), ("vdiv", 14), ("vsqrt", 14), ("vrcp", 4),
                     ("vrsq", 4), ("vsin", 4), ("vcos", 4), ("vexp2", 4), ("vlog2", 4))


def insn_cost(i):
    if i is None:
        return 1
    c = 1 + COST_EXTRA.get(i.mnemonic, 0)
    if i.kind == "vfpu":
        for pre, x in COST_EXTRA_PREFIX:
            if i.mnemonic.startswith(pre):
                c += x
                break
    return c


ENTRY_FUNCTION, ENTRY_AFTER_CALL, ENTRY_BUDGET, ENTRY_JUMP_TABLE, ENTRY_CALLBACK = 1, 2, 4, 8, 16

PREAMBLE_HELPERS = r'''
#include <stdint.h>
#include "nimbus_psp_ctx.h"
#include "nimbus_psp_hle.h"
#include "nimbus_psp_program.h"
#include "nimbus_vfpu.h"
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "generated PSP code assumes a little-endian host"
#endif
#include "nimbus_psp_lift.h"
/* Lowering contract: nimbus_psp_lift.h. All guest state lives in *c: nothing is cached in host locals. */
#define TAIL(fn) __attribute__((musttail)) return fn(c)
#define ADDR(a) (M + ((uint32_t)(a) & NIMBUS_PSP_ADDR_MASK))
#define TRAPX(k, at, w) do { c->pc = (at); nimbus_psp_trap(c, (k), (at), (w)); c->budget = 0; return; } while (0)
#define CHECK(R) do { if (c->budget <= 0) { c->pc = (R); nimbus_psp_budget_expired(c); if (c->budget <= 0) return; } } while (0)
#define CALLED(A) do { if (c->pc != (A) || c->budget <= 0) return; } while (0)
#define HLE(stub, nid, A) do { c->pc = (stub); if (nimbus_psp_hle_call(c, (nid)) != NIMBUS_PSP_RUN) { \
    c->pc = (A); c->budget = 0; return; } c->pc = (A); } while (0)
static inline uint32_t LD32(const uint8_t* p) { uint32_t v; __builtin_memcpy(&v, p, 4); return v; }
static inline uint16_t LD16(const uint8_t* p) { uint16_t v; __builtin_memcpy(&v, p, 2); return v; }
static inline void ST32(uint8_t* p, uint32_t v) { __builtin_memcpy(p, &v, 4); }
static inline void ST16(uint8_t* p, uint16_t v) { __builtin_memcpy(p, &v, 2); }
static inline uint32_t FBITS(float f) { uint32_t u; __builtin_memcpy(&u, &f, 4); return u; }
static inline float BITSF(uint32_t u) { float f; __builtin_memcpy(&f, &u, 4); return f; }
static inline uint32_t P_LWL(uint8_t* M, uint32_t a, uint32_t rt) {
  uint32_t w = LD32(ADDR(a & ~3u)); unsigned s = 8u * (3u - (a & 3u));
  return s ? ((w << s) | (rt & ((1u << s) - 1u))) : w; }
static inline uint32_t P_LWR(uint8_t* M, uint32_t a, uint32_t rt) {
  uint32_t w = LD32(ADDR(a & ~3u)); unsigned s = 8u * (a & 3u);
  return s ? ((w >> s) | (rt & ~(0xFFFFFFFFu >> s))) : w; }
static inline void P_SWL(uint8_t* M, uint32_t a, uint32_t rt) {
  uint8_t* p = ADDR(a & ~3u); uint32_t w = LD32(p); unsigned s = 8u * (3u - (a & 3u));
  ST32(p, s ? ((w & ~(0xFFFFFFFFu >> s)) | (rt >> s)) : rt); }
static inline void P_SWR(uint8_t* M, uint32_t a, uint32_t rt) {
  uint8_t* p = ADDR(a & ~3u); uint32_t w = LD32(p); unsigned s = 8u * (a & 3u);
  ST32(p, s ? ((w & ((1u << s) - 1u)) | (rt << s)) : rt); }
static inline void P_DIV(NimbusPspCtx* c, uint32_t a, uint32_t b) {
  int32_t x = (int32_t)a, y = (int32_t)b;
  if (y == 0) { c->lo = x < 0 ? 1u : 0xFFFFFFFFu; c->hi = a; }
  else if (x == INT32_MIN && y == -1) { c->lo = 0x80000000u; c->hi = 0; }
  else { c->lo = (uint32_t)(x / y); c->hi = (uint32_t)(x % y); } }
static inline void P_DIVU(NimbusPspCtx* c, uint32_t a, uint32_t b) {
  if (b == 0) { c->lo = 0xFFFFFFFFu; c->hi = a; } else { c->lo = a / b; c->hi = a % b; } }
static inline uint64_t P_ACC(const NimbusPspCtx* c) { return ((uint64_t)c->hi << 32) | c->lo; }
static inline void P_SETACC(NimbusPspCtx* c, uint64_t v) { c->lo = (uint32_t)v; c->hi = (uint32_t)(v >> 32); }
static inline uint32_t P_CLZ(uint32_t v) { return v ? (uint32_t)__builtin_clz(v) : 32u; }
static inline uint32_t P_BITREV(uint32_t v) {
  v = ((v >> 1) & 0x55555555u) | ((v & 0x55555555u) << 1); v = ((v >> 2) & 0x33333333u) | ((v & 0x33333333u) << 2);
  v = ((v >> 4) & 0x0F0F0F0Fu) | ((v & 0x0F0F0F0Fu) << 4); return __builtin_bswap32(v); }
/* float -> int32 (no libm). mode: 0 nearest-even, 1 toward zero, 2 toward +inf, 3 toward -inf.
 * NaN / out of range -> 0x7FFFFFFF (MIPS default with the invalid exception masked; Allegrex unverified). */
static inline uint32_t P_FCVTW(float x, uint32_t mode) {
  if (!(x == x) || x >= 2147483648.0f || x < -2147483648.0f) return 0x7FFFFFFFu;
  int32_t t = (int32_t)x; float r = x - (float)t;
  switch (mode & 3u) {
    case 1: break;
    case 2: if (r > 0.0f) t++; break;
    case 3: if (r < 0.0f) t--; break;
    default:
      if (r > 0.5f || (r == 0.5f && (t & 1))) t++;
      else if (r < -0.5f || (r == -0.5f && (t & 1))) t--;
  }
  return (uint32_t)t; }
#define FCC_BIT 0x00800000u
#ifndef TABLE_LINKAGE
#define TABLE_LINKAGE static
#endif
'''


class FnCtx(object):
    def __init__(self, em, img, disc, f, name):
        self.em, self.img, self.disc, self.f, self.name = em, img, disc, f, name
        self.leaders = set(b[0] for b in f.blocks)
        self.entries = {}
        self.lines = []
        self.traps = 0
        self.dirty = set()       # guest GPRs whose local copy may differ from c->r[] (superset; spilling more is safe)
        self.wf = set()          # GPRs written anywhere in the function
        self.live_in = {}        # block start -> GPRs live on entry


class Emitter(object):
    def __init__(self, modules, trap_candidates=False, game_id="generic", core_version="psp-native-r0-dev",
                 overlay_region=(0, 0), inline_vfpu=True, fpu_policy=None):
        """modules: [(Image, Discovery)], main first (module_id 0)."""
        self.inline_vfpu = inline_vfpu
        self.modules = modules
        self.main_img, self.main_disc = modules[0]
        self.trap_candidates = trap_candidates
        self.game_id = game_id
        if fpu_policy is None:
            # Existing direct callers can still opt into a named profile.
            from games import GAMES
            fpu_policy = GAMES.get(game_id, {}).get("fpu_policy", "native")
        if fpu_policy not in ("native", "fcr31"):
            raise ValueError("fpu_policy must be native or fcr31")
        self.fcr31 = fpu_policy == "fcr31"
        self.core_version = core_version
        self.overlay_region = overlay_region
        self.errors = []            # fatal unsupported records
        self.trap_records = []      # explicit trap candidates emitted
        self.vfpu_dyn = set()
        self.vfpu_pfx = set()
        self.counts = {"functions": 0, "instructions": 0, "blocks": 0, "vfpu_folded_ops": 0, "vfpu_dynamic_ops": 0,
                       "vfpu_prefix_dynamic": 0, "hle_call_sites": 0, "direct_calls": 0, "dispatch_calls": 0,
                       "tail_calls": 0, "jumptables": 0, "budget_points": 0, "explicit_traps_semantic": 0}
        self.import_index = {a: k for k, a in enumerate(sorted(self.main_img.stubs))}

    # ---- naming / resolution ----
    def sym(self, img, a):
        return "%s_%08x" % (img.prefix, a)

    def resolve(self, img, t):
        """('direct', sym) | ('hle', stub, nid, name) | ('dispatch',)."""
        disc = self.disc_of(img)
        if t in disc.functions:
            return ("direct", self.sym(img, t))
        stubs = self.main_img.stubs
        if t in stubs:
            lib, nid, nm = stubs[t]
            return ("hle", t, self.import_index[t], "%s.%s" % (lib, nm or ("nid_%08x" % nid)))
        if img.module_id != 0 and t in self.main_disc.functions:
            return ("direct", self.sym(self.main_img, t))
        return ("dispatch",)

    def disc_of(self, img):
        for i, d in self.modules:
            if i is img:
                return d
        raise KeyError(img.name)

    # ---- register cache (locals rN mirror c->r[N]) ----
    def spill(self, fx, regs=None):
        """C that stores dirty locals back to the ctx (does not change fx.dirty: callers decide)."""
        rs = sorted(fx.dirty if regs is None else (set(regs) & fx.dirty)) if REG_CACHE[0] else []
        # a full spill (regs is None) is a runtime boundary: the cached budget B goes back to the ctx too
        return ("c->budget = B; " if regs is None else "") + "".join("c->r[%d] = r%d; " % (n, n) for n in rs)

    def reload(self, fx, regs):
        if not REG_CACHE[0]:
            return ""
        return "".join("r%d = c->r[%d]; " % (n, n) for n in sorted(regs) if n)

    def reload_after(self, fx, ret):
        """Locals that must be refreshed after the ctx may have changed (call/HLE/budget hook): everything live at
        ret plus everything the function writes (a written reg may be spilled later on a merged path)."""
        return self.reload(fx, (fx.live_in.get(ret, set()) | fx.wf)) + "B = c->budget; "

    def trapc(self, fx, kind, pc, word):
        return "{ %sTRAPX(%s, %s, %s); }" % (self.spill(fx), kind, pc, word)

    # ---- unsupported ----
    def unsupported(self, fx, ins, why):
        rec = {"image": fx.img.name, "address": "%08x" % ins.pc, "word": "%08x" % ins.word,
               "mnemonic": ins.mnemonic, "reason": why}
        if not self.trap_candidates:
            self.errors.append(rec)
            return "/* UNSUPPORTED %s */" % why
        self.trap_records.append(rec)
        fx.traps += 1
        return "%s /* trap candidate: %s */" % (self.trapc(fx, "NIMBUS_PSP_TRAP_UNSUPPORTED", U(ins.pc), U(ins.word)), why)

    # ---- instruction semantics (non-control) ----
    def insn(self, fx, i):
        mn = i.mnemonic
        k = i.kind
        s, t, d = i.rs, i.rt, i.rd
        P = U(i.pc)
        W = U(i.word)

        def wr(reg, expr):
            return "%s = %s;" % (R(reg), expr) if reg else "(void)(%s);" % expr

        if k == "nop" or mn in NOPS:
            return "/* %s */" % mn
        if k == "unknown":
            return self.unsupported(fx, i, "unknown word")
        if k == "vfpu":
            return None  # handled by the block-level VFPU pass
        if mn in PRIVILEGED:
            self.counts["explicit_traps_semantic"] += 1
            return self.unsupported(fx, i, "privileged instruction")
        if mn == "break":
            self.counts["explicit_traps_semantic"] += 1
            return self.trapc(fx, "NIMBUS_PSP_TRAP_BREAK", P, W)
        if mn == "syscall":
            self.counts["explicit_traps_semantic"] += 1
            return self.trapc(fx, "NIMBUS_PSP_TRAP_SYSCALL", P, W)
        imm = i.imm
        if mn in ("addu", "addiu"):
            return wr(d if mn == "addu" else t, "%s + %s" % (R(s), R(t) if mn == "addu" else U(imm)))
        if mn in ("add", "addi", "sub"):
            b = R(t) if mn in ("add", "sub") else U(imm)
            dst = t if mn == "addi" else d
            op = "__builtin_sub_overflow" if mn == "sub" else "__builtin_add_overflow"
            return ("{ int32_t o_; if (%s((int32_t)%s, (int32_t)%s, &o_)) %s %s }"
                    % (op, R(s), b, self.trapc(fx, "NIMBUS_PSP_TRAP_OVERFLOW", P, W), wr(dst, "(uint32_t)o_")))
        if mn == "subu":
            return wr(d, "%s - %s" % (R(s), R(t)))
        if mn in ("and", "or", "xor"):
            return wr(d, "%s %s %s" % (R(s), {"and": "&", "or": "|", "xor": "^"}[mn], R(t)))
        if mn == "nor":
            return wr(d, "~(%s | %s)" % (R(s), R(t)))
        if mn in ("andi", "ori", "xori"):
            return wr(t, "%s %s %s" % (R(s), {"andi": "&", "ori": "|", "xori": "^"}[mn], U(imm & 0xFFFF)))
        if mn == "slt":
            return wr(d, "(uint32_t)((int32_t)%s < (int32_t)%s)" % (R(s), R(t)))
        if mn == "sltu":
            return wr(d, "(uint32_t)(%s < %s)" % (R(s), R(t)))
        if mn == "slti":
            return wr(t, "(uint32_t)((int32_t)%s < (int32_t)%d)" % (R(s), imm))
        if mn == "sltiu":
            return wr(t, "(uint32_t)(%s < %s)" % (R(s), U(imm)))
        if mn == "lui":
            return wr(t, U(imm << 16))
        if mn == "sll":
            return wr(d, "%s << %d" % (R(t), i.sa))
        if mn == "srl":
            return wr(d, "%s >> %d" % (R(t), i.sa))
        if mn == "sra":
            return wr(d, "(uint32_t)((int32_t)%s >> %d)" % (R(t), i.sa))
        if mn == "rotr":
            return wr(d, ("(%s >> %d) | (%s << %d)" % (R(t), i.sa, R(t), 32 - i.sa)) if i.sa else R(t))
        if mn == "sllv":
            return wr(d, "%s << (%s & 31u)" % (R(t), R(s)))
        if mn == "srlv":
            return wr(d, "%s >> (%s & 31u)" % (R(t), R(s)))
        if mn == "srav":
            return wr(d, "(uint32_t)((int32_t)%s >> (%s & 31u))" % (R(t), R(s)))
        if mn == "rotrv":
            return ("{ uint32_t n_ = %s & 31u, v_ = %s; %s }" %
                    (R(s), R(t), wr(d, "n_ ? ((v_ >> n_) | (v_ << (32u - n_))) : v_")))
        if mn == "movz":
            return "if (%s == 0) { %s }" % (R(t), wr(d, R(s))) if d else "/* movz $0 */"
        if mn == "movn":
            return "if (%s != 0) { %s }" % (R(t), wr(d, R(s))) if d else "/* movn $0 */"
        if mn in ("max", "min"):
            return wr(d, "((int32_t)%s %s (int32_t)%s) ? %s : %s" % (R(s), ">" if mn == "max" else "<", R(t), R(s), R(t)))
        if mn == "mfhi":
            return wr(d, "c->hi")
        if mn == "mflo":
            return wr(d, "c->lo")
        if mn == "mthi":
            return "c->hi = %s;" % R(s)
        if mn == "mtlo":
            return "c->lo = %s;" % R(s)
        if mn == "mult":
            return "P_SETACC(c, (uint64_t)((int64_t)(int32_t)%s * (int64_t)(int32_t)%s));" % (R(s), R(t))
        if mn == "multu":
            return "P_SETACC(c, (uint64_t)%s * (uint64_t)%s);" % (R(s), R(t))
        if mn in ("madd", "msub"):
            return "P_SETACC(c, P_ACC(c) %s (uint64_t)((int64_t)(int32_t)%s * (int64_t)(int32_t)%s));" % (
                "+" if mn == "madd" else "-", R(s), R(t))
        if mn in ("maddu", "msubu"):
            return "P_SETACC(c, P_ACC(c) %s (uint64_t)%s * (uint64_t)%s);" % ("+" if mn == "maddu" else "-", R(s), R(t))
        if mn == "div":
            return "P_DIV(c, %s, %s);" % (R(s), R(t))
        if mn == "divu":
            return "P_DIVU(c, %s, %s);" % (R(s), R(t))
        if mn == "clz":
            return wr(d, "P_CLZ(%s)" % R(s))
        if mn == "clo":
            return wr(d, "P_CLZ(~%s)" % R(s))
        if mn == "ext":
            pos, size = i.extra["pos"], i.extra["size"]
            mask = (1 << size) - 1
            return wr(t, "(%s >> %d) & %s" % (R(s), pos, U(mask)))
        if mn == "ins":
            pos, size = i.extra["pos"], i.extra["size"]
            mask = ((1 << size) - 1) << pos
            return wr(t, "(%s & %s) | ((%s << %d) & %s)" % (R(t), U(~mask), R(s), pos, U(mask)))
        if mn == "seb":
            return wr(d, "(uint32_t)(int32_t)(int8_t)%s" % R(t))
        if mn == "seh":
            return wr(d, "(uint32_t)(int32_t)(int16_t)%s" % R(t))
        if mn == "wsbh":
            return wr(d, "((%s & 0x00FF00FFu) << 8) | ((%s >> 8) & 0x00FF00FFu)" % (R(t), R(t)))
        if mn == "wsbw":
            return wr(d, "__builtin_bswap32(%s)" % R(t))
        if mn == "bitrev":
            return wr(d, "P_BITREV(%s)" % R(t))
        if mn in ("teq", "tne", "tge", "tgeu", "tlt", "tltu"):
            a_, b_ = R(s), R(t)
            cond = {"teq": "%s == %s", "tne": "%s != %s", "tge": "(int32_t)%s >= (int32_t)%s", "tgeu": "%s >= %s",
                    "tlt": "(int32_t)%s < (int32_t)%s", "tltu": "%s < %s"}[mn] % (a_, b_)
            return "if (%s) %s" % (cond, self.trapc(fx, "NIMBUS_PSP_TRAP_CONDITIONAL", P, W))
        if mn in ("teqi", "tnei", "tgei", "tgeiu", "tlti", "tltiu"):
            a_ = R(s)
            v = U(imm)
            cond = {"teqi": "%s == %s", "tnei": "%s != %s", "tgei": "(int32_t)%s >= (int32_t)%s",
                    "tgeiu": "%s >= %s", "tlti": "(int32_t)%s < (int32_t)%s", "tltiu": "%s < %s"}[mn] % (a_, v)
            return "if (%s) %s" % (cond, self.trapc(fx, "NIMBUS_PSP_TRAP_CONDITIONAL", P, W))
        # memory
        if k == "mem":
            ea = "%s + %s" % (R(s), U(imm))
            if mn == "lw":
                return wr(t, "LD32(ADDR(%s))" % ea) if t else "(void)0; /* lw $0 */"
            if mn == "lh":
                return wr(t, "(uint32_t)(int32_t)(int16_t)LD16(ADDR(%s))" % ea) if t else "/* lh $0 */"
            if mn == "lhu":
                return wr(t, "LD16(ADDR(%s))" % ea) if t else "/* lhu $0 */"
            if mn == "lb":
                return wr(t, "(uint32_t)(int32_t)(int8_t)*ADDR(%s)" % ea) if t else "/* lb $0 */"
            if mn == "lbu":
                return wr(t, "*ADDR(%s)" % ea) if t else "/* lbu $0 */"
            if mn == "sw":
                return "ST32(ADDR(%s), %s);" % (ea, R(t))
            if mn == "sh":
                return "ST16(ADDR(%s), (uint16_t)%s);" % (ea, R(t))
            if mn == "sb":
                return "*ADDR(%s) = (uint8_t)%s;" % (ea, R(t))
            if mn == "lwl":
                return wr(t, "P_LWL(M, %s, %s)" % (ea, R(t))) if t else "/* lwl $0 */"
            if mn == "lwr":
                return wr(t, "P_LWR(M, %s, %s)" % (ea, R(t))) if t else "/* lwr $0 */"
            if mn == "swl":
                return "P_SWL(M, %s, %s);" % (ea, R(t))
            if mn == "swr":
                return "P_SWR(M, %s, %s);" % (ea, R(t))
            if mn == "ll":
                return "%s c->ll_bit = 1;" % (wr(t, "LD32(ADDR(%s))" % ea) if t else "")
            if mn == "sc":
                return "if (c->ll_bit) ST32(ADDR(%s), %s); %s c->ll_bit = 0;" % (ea, R(t), wr(t, "c->ll_bit") if t else "")
            if mn == "lwc1":
                return "__builtin_memcpy(&c->f[%d], ADDR(%s), 4);" % (t, ea)
            if mn == "swc1":
                return "__builtin_memcpy(ADDR(%s), &c->f[%d], 4);" % (ea, t)
        if k == "fpu":
            fs_, ft_, fd_ = i.fs, i.ft, i.fd
            F = lambda n: "c->f[%d]" % n  # noqa: E731
            if mn in ("add.s", "sub.s", "mul.s", "div.s"):
                expr = "%s %s %s" % (F(fs_), {"add.s": "+", "sub.s": "-", "mul.s": "*", "div.s": "/"}[mn], F(ft_))
                return "%s = %s;" % (F(fd_), self.fpu_result(expr, mn[:-2], F(fs_), F(ft_)))
            if mn == "sqrt.s":
                return "%s = %s;" % (F(fd_), self.fpu_result("__builtin_elementwise_sqrt(%s)" % F(fs_), "sqrt", F(fs_)))
            if mn == "abs.s":
                return "%s = BITSF(FBITS(%s) & 0x7FFFFFFFu);" % (F(fd_), F(fs_))
            if mn == "neg.s":
                return "%s = BITSF(FBITS(%s) ^ 0x80000000u);" % (F(fd_), F(fs_))
            if mn == "mov.s":
                return "__builtin_memcpy(&%s, &%s, 4);" % (F(fd_), F(fs_))
            if mn in ("round.w.s", "trunc.w.s", "ceil.w.s", "floor.w.s"):
                mode = {"round.w.s": 0, "trunc.w.s": 1, "ceil.w.s": 2, "floor.w.s": 3}[mn]
                return "%s = BITSF(P_FCVTW(%s, %d));" % (F(fd_), self.fpu_input(F(fs_)), mode)
            if mn == "cvt.w.s":
                return "%s = BITSF(P_FCVTW(%s, c->fcr31 & 3u));" % (F(fd_), self.fpu_input(F(fs_)))
            if mn == "cvt.s.w":
                if self.fcr31:
                    return "%s = BITSF(nimbus_fpu_cvt_s_w(c->fcr31, FBITS(%s)));" % (F(fd_), F(fs_))
                return "%s = (float)(int32_t)FBITS(%s);" % (F(fd_), F(fs_))
            if mn.startswith("c.") and mn.endswith(".s"):
                cond = i.word & 15
                terms = []
                if cond & 1:
                    terms.append("!(a_ == a_ && b_ == b_)")
                if cond & 2:
                    terms.append("a_ == b_")
                if cond & 4:
                    terms.append("a_ < b_")
                e = " || ".join(terms) if terms else "0"
                return ("{ float a_ = %s, b_ = %s; (void)a_; (void)b_; c->fcr31 = (%s) ? (c->fcr31 | FCC_BIT) : "
                        "(c->fcr31 & ~FCC_BIT); }" % (self.fpu_input(F(fs_)), self.fpu_input(F(ft_)), e))
            if mn == "mfc1":
                return wr(t, "FBITS(%s)" % F(fs_)) if t else "/* mfc1 $0 */"
            if mn == "mtc1":
                return "%s = BITSF(%s);" % (F(fs_), R(t))
            if mn == "cfc1":
                if fs_ == 31:
                    return wr(t, "c->fcr31")
                return self.unsupported(fx, i, "cfc1 from fcr%d" % fs_)
            if mn == "ctc1":
                if fs_ == 31:
                    return "c->fcr31 = %s;" % R(t)
                return self.unsupported(fx, i, "ctc1 to fcr%d" % fs_)
        return self.unsupported(fx, i, "no translation for %s" % mn)

    # ---- VFPU (block level: prefix folding) ----
    def vfpu_name(self, mn):
        return mn.replace(".", "_").replace("-", "_")

    def emit_straight(self, fx, insns):
        """Emit a list of non-control instructions, folding adjacent VFPU prefixes into their consumer."""
        out = []
        pending = {}   # 'pfxs'/'pfxt'/'pfxd' -> Insn

        def flush():
            for key in ("pfxs", "pfxt", "pfxd"):
                p = pending.pop(key, None)
                if p is not None:
                    out.append(self.vfpu_dynamic(fx, p))
                    self.counts["vfpu_prefix_dynamic"] += 1

        for i in insns:
            if i.kind == "vfpu" and i.mnemonic in PREFIX_OPS:
                key = "pfx" + i.mnemonic[-1]
                if key in pending:            # an overwritten prefix never reaches a consumer: drop exactly like hw
                    pending[key] = i
                else:
                    pending[key] = i
                continue
            if i.kind == "vfpu" and i.mnemonic != "UNKNOWN-VFPU":
                consumes = any(r in i.reads for r in ("pfxs", "pfxt", "pfxd"))
                if pending and consumes:
                    words = [U(pending[k].word) if k in pending else "NIMBUS_VFPU_PFX_NONE" for k in ("pfxs", "pfxt", "pfxd")]
                    nm = self.vfpu_name(i.mnemonic)
                    self.vfpu_pfx.add(nm)
                    self.counts["vfpu_folded_ops"] += 1
                    rd, wr_ = gprs(i.reads), gprs(i.writes)
                    out.append("%snimbus_vfpu_%s_pfx(c, %s, %s); %s/* %08x %s; folded %s */" % (
                        self.spill(fx, rd), nm, U(i.word), ", ".join(words), self.reload(fx, wr_), i.pc, i.text,
                        " ".join("%08x" % pending[k].pc for k in sorted(pending))))
                    fx.dirty -= rd | wr_
                    pending.clear()
                    continue
                flush()
                inl = self.vfpu_inline(fx, i)
                if inl is not None:
                    out.append(inl)
                    fx.dirty |= gprs(i.writes)
                    continue
                out.append(self.vfpu_dynamic(fx, i))
                continue
            flush()
            if i.kind == "vfpu":
                out.append(self.unsupported(fx, i, "undecoded VFPU word"))
                continue
            out.append(self.insn(fx, i))
            fx.dirty |= gprs(i.writes)
        flush()
        return out

    def fpu_input(self, value):
        return "P_FPU_INPUT(c->fcr31, %s)" % value if self.fcr31 else value

    def fpu_result(self, expr, op, *args):
        if not self.fcr31:
            return expr
        return ("((c->fcr31 & 0x01000003u) ? BITSF(nimbus_fpu_%s(c->fcr31, %s)) : "
                "P_FPU_RESULT(%s))" % (op, ", ".join("FBITS(%s)" % a for a in args), expr))

    def vfpu_inline(self, fx, i):
        """lv.s/lv.q/sv.s/sv.q/mfvc/mtvc(data register) inline (P5 of NOTES-RUNTIME.md); same semantics as the runtime
        helpers except that a misaligned address traps (NIMBUS_PSP_TRAP_ALIGN) instead of being aligned down."""
        mn, w = i.mnemonic, i.word
        if not self.inline_vfpu:
            return None
        if mn in ("lv.s", "sv.s", "lv.q", "sv.q"):
            g = (w >> 21) & 31
            off = w & 0xFFFC
            off = off - 0x10000 if off & 0x8000 else off
            if mn.endswith(".s"):
                r = ((w >> 16) & 31) | ((w & 3) << 5)
                idx = [((r >> 2) & 7) * 16 + (r & 3) * 4 + ((r >> 5) & 3)]
                mask = 3
            else:
                r = ((w >> 16) & 31) | ((w & 1) << 5)
                m, x, tr = (r >> 2) & 7, r & 3, (r >> 5) & 1
                idx = [m * 16 + k * 4 + x if tr else m * 16 + x * 4 + k for k in range(4)]
                mask = 15
            self.counts["vfpu_inline_mem"] = self.counts.get("vfpu_inline_mem", 0) + 1
            if mn.startswith("lv"):
                mv = " ".join("__builtin_memcpy(&c->v[%d], p_ + %d, 4);" % (v, 4 * k) for k, v in enumerate(idx))
            else:
                mv = " ".join("__builtin_memcpy(p_ + %d, &c->v[%d], 4);" % (4 * k, v) for k, v in enumerate(idx))
            return "{ const uint32_t a_ = %s + %s; if (a_ & %du) %s uint8_t* const p_ = ADDR(a_); %s } /* %08x %s */" % (
                R(g), U(off), mask, self.trapc(fx, "NIMBUS_PSP_TRAP_ALIGN", U(i.pc), U(w)), mv, i.pc, i.text)
        if mn == "mfvc":
            g, cr = (w >> 16) & 31, w & 0xFF
            self.counts["vfpu_inline_move"] = self.counts.get("vfpu_inline_move", 0) + 1
            if not g:
                return "/* %08x %s ($0) */" % (i.pc, i.text)
            if cr < 128:
                src = "FBITS(c->v[%d])" % (((cr >> 2) & 7) * 16 + (cr & 3) * 4 + ((cr >> 5) & 3))
            elif cr < 144:
                src = "c->vfpu_ctrl[%d]" % (cr - 128)
            else:
                src = "0u"
            return "%s = %s; /* %08x %s */" % (R(g), src, i.pc, i.text)
        if mn == "mtvc" and (w & 0xFF) < 128:
            g, cr = (w >> 16) & 31, w & 0xFF
            self.counts["vfpu_inline_move"] = self.counts.get("vfpu_inline_move", 0) + 1
            return "c->v[%d] = BITSF(%s); /* %08x %s */" % (
                ((cr >> 2) & 7) * 16 + (cr & 3) * 4 + ((cr >> 5) & 3), R(g), i.pc, i.text)
        return None

    def vfpu_dynamic(self, fx, i):
        if i.mnemonic == "UNKNOWN-VFPU":
            return self.unsupported(fx, i, "undecoded VFPU word")
        nm = self.vfpu_name(i.mnemonic)
        self.vfpu_dyn.add(nm)
        self.counts["vfpu_dynamic_ops"] += 1
        rd, wr_ = gprs(i.reads), gprs(i.writes)
        code = "%snimbus_vfpu_%s(c, %s); %s/* %08x %s */" % (self.spill(fx, rd), nm, U(i.word), self.reload(fx, wr_),
                                                             i.pc, i.text)
        fx.dirty -= rd | wr_
        return code

    # ---- control transfer helpers ----
    def add_entry(self, fx, a, kind):
        fx.entries[a] = fx.entries.get(a, 0) | kind

    def goto(self, fx, src, t):
        """Transfer to static target t from the branch at src (after the slot ran).  Back-edges are budget points."""
        bud = ""
        if t <= src and t in fx.leaders:
            self.add_entry(fx, t, ENTRY_BUDGET)
            self.counts["budget_points"] += 1
            bud = ("if (B <= 0) { %sc->pc = %s; nimbus_psp_budget_expired(c); if (c->budget <= 0) return; %s} "
                   % (self.spill(fx), U(t), self.reload_after(fx, t)))
        if t in fx.leaders:
            return bud + "goto L_%08x;" % t
        return self.tail(fx, t)

    def tail(self, fx, t):
        """Leave this function and continue at t (tail call / fallthrough into another function / unknown)."""
        r = self.resolve(fx.img, t)
        self.counts["tail_calls"] += 1
        sp = self.spill(fx)
        if r[0] == "direct":
            return "%sc->pc = %s; TAIL(%s);" % (sp, U(t), r[1])
        if r[0] == "hle":   # j to an import stub: the stub entry does the HLE call and returns to r31
            return "%sc->pc = %s; TAIL(S_%08x);" % (sp, U(t), t)
        return "%sc->pc = %s; TAIL(nimbus_psp_game_dispatch);" % (sp, U(t))

    def call(self, fx, src, t, ret):
        """Static call (jal/bal/bgezal...) after r31 is set and the slot ran."""
        r = self.resolve(fx.img, t)
        self.add_entry(fx, ret, ENTRY_AFTER_CALL)
        sp, rl = self.spill(fx), self.reload_after(fx, ret)
        if r[0] == "hle":
            self.counts["hle_call_sites"] += 1
            return "%sHLE(%s, %s, %s); %s/* %s */" % (sp, U(t), U(self.main_img.stubs[t][1]), U(ret), rl, r[3])
        self.counts["budget_points"] += 1
        if r[0] == "direct":
            self.counts["direct_calls"] += 1
            return "%sCHECK(%s); c->pc = %s; %s(c); CALLED(%s); %s" % (sp, U(t), U(t), r[1], U(ret), rl)
        self.counts["dispatch_calls"] += 1
        return "%sCHECK(%s); c->pc = %s; nimbus_psp_game_dispatch(c); CALLED(%s); %s" % (sp, U(t), U(t), U(ret), rl)

    def after(self, fx, ret):
        """Continue at ret (fallthrough after a call / not-taken branch)."""
        if ret in fx.leaders:
            return "goto L_%08x;" % ret
        return self.tail(fx, ret)

    def cond(self, i):
        base = {"beql": "beq", "bnel": "bne", "blezl": "blez", "bgtzl": "bgtz", "bltzl": "bltz", "bgezl": "bgez",
                "bltzall": "bltzal", "bgezall": "bgezal", "bc1fl": "bc1f", "bc1tl": "bc1t",
                "bvfl": "bvf", "bvtl": "bvt"}.get(i.mnemonic, i.mnemonic)
        s, t = R(i.rs), R(i.rt)
        if base == "beq":
            return "%s == %s" % (s, t)
        if base == "bne":
            return "%s != %s" % (s, t)
        if base == "blez":
            return "(int32_t)%s <= 0" % s
        if base == "bgtz":
            return "(int32_t)%s > 0" % s
        if base in ("bltz", "bltzal"):
            return "(int32_t)%s < 0" % s
        if base in ("bgez", "bgezal"):
            return "(int32_t)%s >= 0" % s
        if base == "bc1f":
            return "!(c->fcr31 & FCC_BIT)"
        if base == "bc1t":
            return "(c->fcr31 & FCC_BIT) != 0"
        if base in ("bvf", "bvt"):
            return "nimbus_vfpu_bcond(c, %s)" % U(i.word)
        raise Unsupported("branch condition for %s" % i.mnemonic)

    def control(self, fx, br, sl):
        """C for a branch/jump at br with delay slot sl (both Insn)."""
        P = br.pc
        RET = P + 8
        f = fx.f
        if sl.delay_slot:
            return [self.unsupported(fx, br, "branch in delay slot")]
        mn = br.mnemonic
        cond_c = self.cond(br) if br.kind == "branch" and not (discover.branch_never(br) or discover.branch_always(br)) else None
        if br.kind == "branch" and br.is_call or mn == "jal":
            fx.dirty.add(31)          # the link is written before the slot runs
        if mn == "jalr":
            jt_src = R(br.rs)         # captured before the link / slot (as C text the capture is the t_ declaration)
            if br.rd:
                fx.dirty.add(br.rd)
        slot_c = " ".join(self.emit_straight(fx, [sl]))
        out = []
        if br.kind == "branch":
            t = br.target
            never = discover.branch_never(br)
            always = discover.branch_always(br)
            likely = br.likely
            if br.is_call:
                self.add_entry(fx, RET, ENTRY_AFTER_CALL)
                if never:
                    out.append("%s = %s; %s" % (R(31), U(RET), "" if likely else slot_c))
                elif always:
                    out.append("%s = %s; %s %s" % (R(31), U(RET), slot_c, self.call(fx, P, t, RET)))
                elif likely:
                    out.append("{ const int bc_ = %s; %s = %s; if (bc_) { %s %s } }" % (
                        cond_c, R(31), U(RET), slot_c, self.call(fx, P, t, RET)))
                else:
                    out.append("{ const int bc_ = %s; %s = %s; %s if (bc_) { %s } }" % (
                        cond_c, R(31), U(RET), slot_c, self.call(fx, P, t, RET)))
                out.append(self.after(fx, RET))
                return out
            if never:
                if not likely:
                    out.append(slot_c)
                out.append(self.after(fx, RET))
                return out
            if always:
                out.append(slot_c)
                out.append(self.goto(fx, P, t))
                return out
            if likely:
                out.append("if (%s) { %s %s }" % (cond_c, slot_c, self.goto(fx, P, t)))
            else:
                out.append("{ const int bc_ = %s; %s if (bc_) { %s } }" % (cond_c, slot_c, self.goto(fx, P, t)))
            out.append(self.after(fx, RET))
            return out
        if mn == "j":
            out.append(slot_c)
            out.append(self.goto(fx, P, br.target))
            return out
        if mn == "jal":
            out.append("%s = %s; %s" % (R(31), U(RET), slot_c))
            out.append(self.call(fx, P, br.target, RET))
            out.append(self.after(fx, RET))
            return out
        if mn == "jalr":
            self.add_entry(fx, RET, ENTRY_AFTER_CALL)
            self.counts["dispatch_calls"] += 1
            self.counts["budget_points"] += 1
            link = ("%s = %s;" % (R(br.rd), U(RET))) if br.rd else ""
            out.append("{ const uint32_t t_ = %s; %s %s %sCHECK(t_); c->pc = t_; nimbus_psp_game_dispatch(c); CALLED(%s); %s}"
                       % (jt_src, link, slot_c, self.spill(fx), U(RET), self.reload_after(fx, RET)))
            out.append(self.after(fx, RET))
            return out
        if mn == "jr":
            if br.rs == 31:
                out.append("{ const uint32_t t_ = %s; %s %sc->pc = t_; return; }" % (R(31), slot_c, self.spill(fx)))
                return out
            jt = f.jumptables.get(P)
            if jt:
                self.counts["jumptables"] += 1
                cases = []
                for tt in sorted(set(jt["targets"])):
                    if tt in fx.leaders:
                        self.add_entry(fx, tt, ENTRY_JUMP_TABLE)
                        cases.append("case %s: goto L_%08x;" % (U(tt), tt))
                out.append("{ const uint32_t t_ = %s; %s switch (t_) { %s default: break; } %sc->pc = t_; TAIL(nimbus_psp_game_dispatch); } /* jump table %08x %s */"
                           % (R(br.rs), slot_c, " ".join(cases), self.spill(fx), jt["table"], jt["proof"]))
                return out
            out.append("{ const uint32_t t_ = %s; %s %sc->pc = t_; TAIL(nimbus_psp_game_dispatch); }" % (R(br.rs), slot_c, self.spill(fx)))
            return out
        return [self.unsupported(fx, br, "control transfer %s" % mn)]

    # ---- functions ----
    def block_flow(self, fx, start, insns, kind):
        """(successor leaders, ends_in_call) for the register dataflow; mirrors the lowering in control()."""
        f = fx.f
        L = fx.leaders
        last = insns[-1]
        if kind == "fall":
            nx = last.pc + 4
            return ([nx] if nx in L else []), False
        if kind != "control":
            return [], False
        br, sl = insns[-2], insns[-1]
        if sl.delay_slot:
            return [], False
        RET = br.pc + 8
        mn = br.mnemonic
        out = []
        if br.kind == "branch":
            if br.is_call:
                if discover.branch_always(br):
                    return ([RET] if RET in L else []), True
                return ([RET] if RET in L else []), False
            if not discover.branch_never(br) and br.target in L:
                out.append(br.target)
            if not discover.branch_always(br) and RET in L:
                out.append(RET)
            return out, False
        if mn == "j":
            return ([br.target] if br.target in L else []), False
        if mn in ("jal", "jalr"):
            return ([RET] if RET in L else []), True
        if mn == "jr" and br.rs != 31 and br.pc in f.jumptables:
            return [t for t in sorted(set(f.jumptables[br.pc]["targets"])) if t in L], False
        return [], False

    def regflow(self, fx, blocks, insns_of):
        """Liveness (backward) and may-dirty (forward) of guest GPRs over the function's blocks."""
        info = {}
        wf = set()
        used = set()
        for start, addrs, kind in blocks:
            ins = insns_of[start]
            use, defs = set(), set()
            for i in ins:
                if i is None:
                    continue
                r, w = gprs(i.reads), gprs(i.writes)
                use |= r - defs
                defs |= w
                used |= r | w
            sc, call_end = self.block_flow(fx, start, [i for i in ins if i is not None] or [None], kind) \
                if ins and ins[-1] is not None else ([], False)
            info[start] = (use, defs, sc, call_end)
            wf |= defs
        live = {b: set() for b in info}
        changed = True
        while changed:
            changed = False
            for start in sorted(info, reverse=True):
                use, defs, sc, call_end = info[start]
                out = set()
                if not call_end:
                    for t in sc:
                        out |= live[t]
                new = use | (out - defs)
                if new != live[start]:
                    live[start] = new
                    changed = True
        din = {b: set() for b in info}
        changed = True
        while changed:
            changed = False
            for start in sorted(info):
                use, defs, sc, call_end = info[start]
                out = set() if call_end else (din[start] | defs)
                for t in sc:
                    if not out <= din[t]:
                        din[t] |= out
                        changed = True
        return live, din, wf, used | wf

    def emit_function(self, img, disc, f):
        name = self.sym(img, f.entry)
        fx = FnCtx(self, img, disc, f, name)
        self.add_entry(fx, f.entry, ENTRY_FUNCTION)
        for a in f.extra_entries:
            self.add_entry(fx, a, ENTRY_FUNCTION)
        body = []
        blocks = sorted(f.blocks, key=lambda b: b[0])
        insns_of = {b[0]: [disc.insn(a) for a in b[1]] for b in blocks}
        fx.live_in, din, fx.wf, regs_used = self.regflow(fx, blocks, insns_of)
        for bi, (start, addrs, kind) in enumerate(blocks):
            nxt_label = blocks[bi + 1][0] if bi + 1 < len(blocks) else None
            body.append("L_%08x:" % start)
            insns = insns_of[start]
            fx.dirty = set(din[start])
            body.append("B -= %d;" % sum(insn_cost(i) for i in insns))
            self.counts["blocks"] += 1
            self.counts["instructions"] += len(addrs)
            if kind == "control":
                body.extend(self.emit_straight(fx, insns[:-2]))
                body.extend(self.control(fx, insns[-2], insns[-1]))
            elif kind == "problem":
                body.extend(self.emit_straight(fx, insns[:-1]))
                last = insns[-1]
                if last is None:
                    body.append("%sc->pc = %s; TAIL(nimbus_psp_game_dispatch); /* leaves code */" % (self.spill(fx), U(addrs[-1])))
                else:
                    body.append(self.unsupported(fx, last, "unknown word"))
            elif kind == "terminator":
                body.extend(self.emit_straight(fx, insns))
                if insns[-1].mnemonic != "break":     # eret/halt: privileged, already an unsupported record
                    body.append("return;")
            else:  # fall
                body.extend(self.emit_straight(fx, insns))
                nx = addrs[-1] + 4
                if nx in fx.leaders:
                    if nx != nxt_label:
                        body.append("goto L_%08x;" % nx)
                else:
                    body.append(self.after(fx, nx))
        ents = {a: k for a, k in fx.entries.items() if a in fx.leaders}
        extra = sorted(a for a in ents if a != f.entry)
        head = ["void %s(NimbusPspCtx* c) {" % name, "uint8_t* const M = c->mem; (void)M; int64_t B = c->budget;"]
        if regs_used and REG_CACHE[0]:
            head.append("uint32_t %s;" % ", ".join("r%d = c->r[%d]" % (n, n) for n in sorted(regs_used)))
        if extra:
            head.append("switch (c->pc) { %s default: break; }" % " ".join(
                "case %s: goto L_%08x;" % (U(a), a) for a in extra))
        if extra or not blocks or blocks[0][0] != f.entry:
            head.append("goto L_%08x;" % f.entry)
        rows = {a: (k, name) for a, k in ents.items()}
        self.counts["functions"] += 1
        return name, head + body + ["}"], rows, fx.traps, ["void %s(NimbusPspCtx* c);" % name]

    def stub_functions(self):
        out = []
        for a in sorted(self.main_img.stubs):
            lib, nid, nm = self.main_img.stubs[a]
            out.append(("S_%08x" % a, a, [
                "void S_%08x(NimbusPspCtx* c) { /* %s.%s */" % (a, lib, nm or "nid_%08x" % nid),
                "if (nimbus_psp_hle_call(c, %s) != NIMBUS_PSP_RUN) { c->pc = c->r[31]; c->budget = 0; return; }" % U(nid),
                "c->pc = c->r[31]; }"]))
        return out

    def build(self, image_sha256="", output_path=None):
        """Returns (c_text, report), or (True, report) for bounded-memory file output.
        None means fatal unsupported records. The streaming path emits identical
        bytes without retaining every function body and a second combined copy.
        """
        protos = []
        funcs = []
        spool = tempfile.TemporaryFile(mode='w+t', dir=os.path.dirname(output_path)) if output_path else None
        def keep_function(lines):
            if spool:
                spool.write('/*@FUNC %s*/\n' % lines[0].split('(')[0].split()[-1])
                spool.write('\n'.join(lines) + '\n')
            else:
                funcs.append(lines)
        tables = {}
        traps = {}
        ninsn = {}
        for img, disc in self.modules:
            tab = tables.setdefault(img.module_id, {})
            traps[img.module_id] = 0
            before = self.counts["instructions"]
            for e in sorted(disc.functions):
                name, lines, rows, ntr, pr = self.emit_function(img, disc, disc.functions[e])
                traps[img.module_id] += ntr
                keep_function(lines)
                protos.extend(pr)
                for a, (k, fn) in rows.items():
                    if a in tab:
                        ok, ofn = tab[a]
                        # a function start owns its address; otherwise the first (lowest-entry) claimant wins
                        tab[a] = (ok | k, fn if (k & ENTRY_FUNCTION and a == e) else ofn)
                    else:
                        tab[a] = (k, fn)
            ninsn[img.module_id] = self.counts["instructions"] - before
        for name, a, lines in self.stub_functions():
            keep_function(lines)
            protos.append("void %s(NimbusPspCtx* c);" % name)
            if a not in tables[0]:
                tables[0][a] = (ENTRY_FUNCTION, name)
        if self.errors:
            if spool:
                spool.close()
            return None, None
        out = ["// Generated by MASTER-TOOL-MIRROR/tools/psprecomp/emit.py (Nimbus 1.6 lifter). Do not edit. Unqualified until gates pass.",
               "/*@PREAMBLE*/", "#define NIMBUS_PSP_GAME_MODULE 1", PREAMBLE_HELPERS]
        if self.fcr31:
            for op in ("add", "sub", "mul", "div", "sqrt", "cvt_s_w"):
                nargs = 2 if op in ("sqrt", "cvt_s_w") else 3
                out.append("extern uint32_t nimbus_fpu_%s(%s);" % (op, ", ".join(["uint32_t"] * nargs)))
            out.append("static inline float P_FPU_INPUT(uint32_t fcr, float x) { uint32_t b = FBITS(x); "
                       "return (fcr & 0x01000000u) && !(b & 0x7f800000u) ? BITSF(b & 0x80000000u) : x; }")
            # Mirror nimbus_fpu_fix without adding a private runtime header to the core ABI.
            out.append("static inline float P_FPU_RESULT(float x) { uint32_t b = FBITS(x); "
                       "return BITSF((b & 0x7fffffffu) > 0x7f800000u ? 0x7fc00000u : b); }")
        if any(img.meta.get('bank_region') for img, _disc in self.modules):
            out.append('extern int nimbus_psp_overlay_bank_enter(NimbusPspCtx*, uint32_t, uint32_t, uint32_t, uint32_t);')
        for nm in sorted(self.vfpu_dyn):
            out.append("NIMBUS_VFPU_DECL(%s);" % nm)
        for nm in sorted(self.vfpu_pfx):
            out.append("NIMBUS_VFPU_DECL_PFX(%s);" % nm)
        out.extend(sorted(protos))
        out.append("/*@ENDPREAMBLE*/")
        if spool:
            with open(output_path, 'w') as target:
                target.write('\n'.join(out) + '\n')
                spool.seek(0)
                shutil.copyfileobj(spool, target)
                target.write('/*@TABLES*/\n')
                target.write('\n'.join(self.tables_c(tables, traps, ninsn, image_sha256)) + '\n')
                target.write('/*@END*/\n')
            spool.close()
        if not output_path:
            for lines in funcs:
                out.append("/*@FUNC %s*/" % lines[0].split("(")[0].split()[-1])  # "void NAME(" -> NAME
                out.append("\n".join(lines))
            out.append("/*@TABLES*/")
            out.extend(self.tables_c(tables, traps, ninsn, image_sha256))
            out.append("/*@END*/")
        report = {"counts": dict(self.counts), "entries": {str(k): len(v) for k, v in tables.items()},
                  "entry_kinds": {str(k): self._kind_hist(v) for k, v in tables.items()},
                  "trap_candidates": len(self.trap_records), "traps_by_module": {str(k): v for k, v in traps.items()},
                  "instructions_by_module": {str(k): v for k, v in ninsn.items()},
                  "cost_model_version": COST_MODEL_VERSION,
                  "vfpu_helpers_dynamic": sorted(self.vfpu_dyn), "vfpu_helpers_folded": sorted(self.vfpu_pfx)}
        return (True if output_path else "\n".join(out) + "\n"), report

    @staticmethod
    def _kind_hist(tab):
        h = {}
        for _a, (k, _fn) in tab.items():
            for bit, nm in ((1, "function"), (2, "after_call"), (4, "budget"), (8, "jump_table"), (16, "callback")):
                if k & bit:
                    h[nm] = h.get(nm, 0) + 1
        return h

    def import_rows(self):
        mi = self.main_img
        calls = {}
        for img, disc in self.modules:
            for f in disc.functions.values():
                for (_a, t) in f.hle_calls:
                    calls[t] = calls.get(t, 0) + 1
        rows = []
        for a in sorted(mi.stubs):
            lib, nid, nm = mi.stubs[a]
            rows.append((a, nid, lib or "", nm or "UNKNOWN", calls.get(a, 0)))
        return rows

    def tables_c(self, tables, traps, ninsn, image_sha256):
        L = []
        ov = [(img, disc) for img, disc in self.modules if img.module_id != 0]

        def entry_array(name, tab, linkage):
            L.append("%sconst NimbusPspEntry %s[] = {" % (linkage, name))
            for a in sorted(tab):
                L.append("{%s, %s, %du}," % (U(a), tab[a][1], tab[a][0]))
            if not tab:
                L.append("{0, 0, 0},")
            L.append("};")

        entry_array("psp_lift_main_entries", tables[0], "TABLE_LINKAGE ")
        imps = self.import_rows()
        L.append("TABLE_LINKAGE const NimbusPspImport psp_lift_imports[] = {")
        for a, nid, lib, nm, n in imps:
            L.append("{%s, %s, %s, %s, %du}," % (U(a), U(nid), json.dumps(lib), json.dumps(nm), n))
        if not imps:
            L.append("{0, 0, \"\", \"\", 0},")
        L.append("};")
        exps = sorted(self.main_img.exports)
        L.append("TABLE_LINKAGE const NimbusPspExport psp_lift_exports[] = {")
        for a, nm in exps:
            nid = int(nm.split("_")[-1], 16) if nm.startswith("export_") else 0
            L.append("{%s, %s, %du, %s}," % (U(nid), U(a), 1 if self.main_img.in_code(a) else 0, json.dumps(nm)))
        if not exps:
            L.append("{0, 0, 0, \"\"},")
        L.append("};")
        probes = ({img.module_id: [(0, 0)] * 8 for img, _disc in ov}
                  if any(img.meta.get('bank_region') for img, _disc in ov) else self.overlay_probes(ov))
        for img, disc in ov:
            oid = img.module_id - 1
            entry_array("ov%d_entries" % oid, tables[img.module_id], "static ")
            L.append("static const NimbusPspCodeRange ov%d_ranges[] = {%s};" % (
                oid, ", ".join("{%s, %s}" % (U(a), U(b - a)) for a, b in img.code)))
        L.append("TABLE_LINKAGE const NimbusPspOverlay psp_lift_overlays[] = {")
        for img, disc in ov:
            oid = img.module_id - 1
            seg = (img.meta.get("segments") or [[img.code[0][0], img.code[0][1] - img.code[0][0],
                                                 img.code[0][1] - img.code[0][0]]])[0]
            po = probes[img.module_id]
            L.append("{%du, %s, %s, %s, %s, 0x%016xull, %s, {%s}, {%s}, ov%d_ranges, %d, ov%d_entries, %d, %d, %d}," % (
                oid, json.dumps("ov_%08x" % img.meta.get("packfile_offset", 0)), U(seg[0]), U(seg[1]), U(seg[2]),
                img.meta.get("fnv1a64", 0), json.dumps(img.sha256),
                ", ".join(U(o) for o, _w in po), ", ".join(U(w) for _o, w in po),
                oid, len(img.code), oid, len(tables[img.module_id]), ninsn[img.module_id], traps[img.module_id]))
        if not ov:
            L.append("{0},")
        L.append("};")
        L.append("enum { OVERLAY_COUNT = %d, MAIN_ENTRY_COUNT = %d };" % (len(ov), len(tables[0])))
        # main-entry bucket index: entries with guest_addr in [BK_LO + k*4096, BK_LO + (k+1)*4096) are
        # psp_lift_main_entries[bk[k] .. bk[k+1]) (narrows the binary search from ~16 to ~6 steps)
        maddrs = sorted(tables[0])
        bk_lo = (maddrs[0] & ~0xFFF) if maddrs else 0
        nb = ((maddrs[-1] - bk_lo) >> 12) + 1 if maddrs else 1
        bk = []
        j = 0
        for k in range(nb + 1):
            while j < len(maddrs) and maddrs[j] < bk_lo + (k << 12):
                j += 1
            bk.append(j)
        L.append("enum { BK_COUNT = %d }; static const uint32_t BK_LO = %s;" % (nb, U(bk_lo)))
        L.append("static const uint32_t main_buckets[%d] = {%s};" % (nb + 1, ",".join(str(x) for x in bk)))
        # private fast digest (4 x 64-bit lanes) used to confirm a probe match; NimbusPspOverlay.fnv1a64 stays the
        # byte-wise FNV-1a 64 of ADR-4 for other lanes (state validation); both cover the same p_filesz bytes
        # The digest covers only the overlay's discovered CODE words (runs of instruction addresses): overlays keep
        # writable data inline in the same segment, so a digest over all p_filesz bytes stops matching as soon as
        # the game writes its own variables there (seen: input run, TRAP_OVERLAY at 0x08a83520).
        dig, runs_c = [], []
        for img, disc in ov:
            oid = img.module_id - 1
            runs = code_runs(img, disc)
            base = img.code[0][0]
            data = b"".join(bytes(img.word(a + 4 * k).to_bytes(4, "little")) for a, n in runs for k in range(n // 4))
            dig.append(fast_digest(data))
            L.append("static const uint32_t ov%d_code_runs[] = {%s};" % (
                oid, ", ".join("%du, %du" % (a - base, n) for a, n in runs) or "0, 0"))
            runs_c.append("{ov%d_code_runs, %d}" % (oid, len(runs)))
        L.append("static const struct { const uint32_t* runs; uint32_t n; } ov_code[] = {%s};" % (", ".join(runs_c) or "{0, 0}"))
        L.append("static const uint64_t ov_fast_digest[] = {%s};" % (", ".join("0x%016xull" % d for d in dig) or "0"))
        lo, hi = self.overlay_region
        dispatch_c = r"""
static void (*lookup_entry(const NimbusPspEntry* e, uint32_t n, uint32_t a))(NimbusPspCtx*) {
  uint32_t lo = 0, hi = n;
  while (lo < hi) { uint32_t mid = lo + (hi - lo) / 2; if (e[mid].guest_addr < a) lo = mid + 1; else hi = mid; }
  return (lo < n && e[lo].guest_addr == a) ? e[lo].fn : 0;
}
/* Digest over the concatenation of the overlay's code runs (offset, bytes) read from guest memory: 4 lanes of 32-bit
 * words, lane = word index & 3, so the result does not depend on how the stream is split into runs. */
static uint64_t fast_digest_runs(const uint8_t* base, const uint32_t* runs, uint32_t nruns) {
  uint64_t h[4] = {0x9E3779B97F4A7C15ull, 0xC2B2AE3D27D4EB4Full, 0x165667B19E3779F9ull, 0x27D4EB2F165667C5ull};
  const uint64_t K = 0x100000001B3ull; uint64_t n = 0;
  for (uint32_t r = 0; r < nruns; r++) {
    const uint8_t* p = base + runs[2 * r];
    for (uint32_t i = 0; i < runs[2 * r + 1]; i += 4, n++) {
      uint32_t w; __builtin_memcpy(&w, p + i, 4);
      uint64_t x = (h[n & 3] ^ w) * K; h[n & 3] = x ^ (x >> 29);
    }
  }
  return h[0] ^ ((h[1] << 17) | (h[1] >> 47)) ^ ((h[2] << 31) | (h[2] >> 33)) ^ ((h[3] << 47) | (h[3] >> 17)) ^ n;
}
/* 1 + id of the overlay whose probes match guest memory and whose code digest (all discovered instruction words)
 * confirms it; 0 if none. */
static uint32_t identify_overlay(NimbusPspCtx* c) {
  const uint8_t* M = c->mem;
  for (uint32_t k = 0; k < OVERLAY_COUNT; k++) {
    const NimbusPspOverlay* o = &psp_lift_overlays[k]; int ok = 1;
    for (uint32_t j = 0; ok && j < 8; j++) {
      uint32_t w; __builtin_memcpy(&w, M + ((o->base + o->probe_offsets[j]) & NIMBUS_PSP_ADDR_MASK), 4);
      if (w != o->probe_words[j]) ok = 0;
    }
    if (!ok) continue;
    if (fast_digest_runs(M + (o->base & NIMBUS_PSP_ADDR_MASK), ov_code[k].runs, ov_code[k].n) == ov_fast_digest[k])
      return o->id + 1;
  }
  return 0;
}
NIMBUS_PSP_GAME_EXPORT void nimbus_psp_game_dispatch(NimbusPspCtx* c) {
  const uint32_t a = c->pc;
  void (*fn)(NimbusPspCtx*) = 0;
  if (OVERLAY_COUNT && a >= SLOT_LO && a < SLOT_HI) {
    NimbusPspMachineHead* h = (NimbusPspMachineHead*)(void*)c->m;
    uint32_t id = h->active_overlay;
    if (!id || id > OVERLAY_COUNT) { id = identify_overlay(c); h->active_overlay = id; }
    if (!id) { c->pc = a; nimbus_psp_trap(c, NIMBUS_PSP_TRAP_OVERLAY, a, c->r[31]); c->budget = 0; return; }
    fn = lookup_entry(psp_lift_overlays[id - 1].entries, psp_lift_overlays[id - 1].entry_count, a);
  } else {
    const uint32_t k = (a - BK_LO) >> 12;
    if (a >= BK_LO && k < BK_COUNT) {
      const uint32_t b0 = main_buckets[k], b1 = main_buckets[k + 1];
      fn = lookup_entry(psp_lift_main_entries + b0, b1 - b0, a);
    } else {
      fn = lookup_entry(psp_lift_main_entries, MAIN_ENTRY_COUNT, a);
    }
  }
  if (!fn) { c->pc = a; nimbus_psp_trap(c, NIMBUS_PSP_TRAP_NO_ENTRY, a, c->r[31]); c->budget = 0; return; }
  TAIL(fn);
}
static const NimbusPspLiftInfo lift_info = {NIMBUS_PSP_LIFT_ABI, sizeof(NimbusPspLiftInfo), NIMBUS_PSP_LIFT_COST_MODEL,
  SLOT_LO, SLOT_HI - SLOT_LO, psp_lift_overlays, OVERLAY_COUNT, nimbus_psp_game_dispatch, identify_overlay};
NIMBUS_PSP_GAME_EXPORT const NimbusPspLiftInfo* nimbus_psp_get_lift_info(void) { return &lift_info; }""".replace(
            "SLOT_LO", U(lo)).replace("SLOT_HI", U(hi))
        if any(img.meta.get('bank_region') for img, _disc in ov):
            # Keep the common lookup/digest helpers. Only the opt-in format
            # replaces the single-slot identifier/dispatcher; old C is identical.
            dispatch_c = dispatch_c[:dispatch_c.index('/* 1 + id of the overlay')] + self.banked_dispatch_c(ov, lo, hi)
        L.append(dispatch_c)
        L.append("/*@MODULE*/")
        L.append("#ifdef NIMBUS_PSP_SPLIT_MODULE")
        L.append("extern const NimbusPspEntry psp_lift_main_entries[]; extern const NimbusPspImport psp_lift_imports[];")
        L.append("extern const NimbusPspExport psp_lift_exports[];")
        L.append("#endif")
        mi = self.main_img
        meta = mi.meta
        L.append("static const NimbusPspCodeRange main_ranges[] = {%s};" % ", ".join(
            "{%s, %s}" % (U(a), U(b - a)) for a, b in mi.code))
        L.append("static const NimbusPspProgram program = {NIMBUS_PSP_PROGRAM_ABI, sizeof(NimbusPspProgram), 0, %s, %s, "
                 "main_ranges, %d, psp_lift_main_entries, %d, %d, %d, NIMBUS_PSP_CTX_ABI, sizeof(NimbusPspCtx), "
                 "psp_lift_imports, %d, psp_lift_exports, %d, %s, %s, %s, %s, NIMBUS_PSP_HLE_ABI, %d};" % (
                     json.dumps(self.game_id), json.dumps(image_sha256 or mi.sha256), len(mi.code), len(tables[0]),
                     ninsn[0], traps[0], len(imps), len(exps), json.dumps(meta.get("module_name", "")),
                     U(mi.entry or 0), U(meta.get("gp", 0)), U(meta.get("modinfo", 0)), COST_MODEL_VERSION))
        L.append("static const NimbusPspProgram* get_program(void) { return &program; }")
        L.append("static const NimbusPspNativeModule module = {NIMBUS_PSP_NATIVE_MODULE_ABI, sizeof(NimbusPspNativeModule), "
                 "%s, %s, %s, get_program};" % (json.dumps(self.game_id), json.dumps(self.core_version),
                                                json.dumps("%s-%s" % (self.game_id, self.core_version))))
        L.append("NIMBUS_PSP_GAME_EXPORT const NimbusPspNativeModule* nimbus_psp_get_module(void) { return &module; }")
        return L

    @staticmethod
    def banked_dispatch_c(overlays, lo, hi):
        banks = sorted({tuple(img.meta['bank_region']) for img, _disc in overlays})
        if any(banks[i][1] > banks[i + 1][0] for i in range(len(banks) - 1)):
            raise ValueError('overlapping overlay banks')
        return r'''/* MWo3 banks are independent. Identity is derived from THIS console's RAM,
 * including the loaded header ID and exact discovered-code digest. No process
 * global cache or scalar active_overlay is used. This initial correct path is
 * deliberately uncached; performance qualification follows native bring-up. */
static const uint32_t overlay_banks[][2] = {BANK_ROWS};
static int bank_of_addr(uint32_t a) {
  for (uint32_t b = 0; b < BANK_COUNT; b++)
    if (a >= overlay_banks[b][0] && a < overlay_banks[b][1]) return (int)b;
  return -1;
}
static uint32_t identify_overlay(NimbusPspCtx* c) {
  int b = bank_of_addr(c->pc & NIMBUS_PSP_ADDR_MASK); if (b < 0) return 0;
  uint32_t base = overlay_banks[b][0]; const uint8_t* p = c->mem + (base & NIMBUS_PSP_ADDR_MASK);
  uint32_t magic, id, linked_base;
  __builtin_memcpy(&magic, p, 4); __builtin_memcpy(&id, p + 4, 4); __builtin_memcpy(&linked_base, p + 8, 4);
  if (magic != 0x336f574du || !id || id > OVERLAY_COUNT || linked_base != base) return 0;
  const NimbusPspOverlay* o = &psp_lift_overlays[id - 1];
  if (o->id + 1 != id || o->base != base + 64u) return 0;
  return fast_digest_runs(c->mem + (o->base & NIMBUS_PSP_ADDR_MASK), ov_code[id - 1].runs,
                          ov_code[id - 1].n) == ov_fast_digest[id - 1] ? id : 0;
}
NIMBUS_PSP_GAME_EXPORT void nimbus_psp_game_dispatch(NimbusPspCtx* c) {
  const uint32_t a = c->pc & NIMBUS_PSP_ADDR_MASK;
  void (*fn)(NimbusPspCtx*) = 0; int b = bank_of_addr(a);
  if (b >= 0) {
    uint32_t id = identify_overlay(c);
    if (!id) { nimbus_psp_trap(c, NIMBUS_PSP_TRAP_OVERLAY, c->pc, c->r[31]); c->budget = 0; return; }
    if (nimbus_psp_overlay_bank_enter(c, (uint32_t)b, id, overlay_banks[b][0],
                                    overlay_banks[b][1] - overlay_banks[b][0]) != NIMBUS_PSP_RUN) {
      c->budget = 0; return;
    }
    fn = lookup_entry(psp_lift_overlays[id - 1].entries, psp_lift_overlays[id - 1].entry_count, a);
  } else {
    const uint32_t k = (a - BK_LO) >> 12;
    if (a >= BK_LO && k < BK_COUNT) {
      const uint32_t b0 = main_buckets[k], b1 = main_buckets[k + 1];
      fn = lookup_entry(psp_lift_main_entries + b0, b1 - b0, a);
    } else fn = lookup_entry(psp_lift_main_entries, MAIN_ENTRY_COUNT, a);
  }
  if (!fn) { nimbus_psp_trap(c, NIMBUS_PSP_TRAP_NO_ENTRY, c->pc, c->r[31]); c->budget = 0; return; }
  TAIL(fn);
}
static const NimbusPspLiftInfo lift_info = {NIMBUS_PSP_LIFT_ABI, sizeof(NimbusPspLiftInfo), NIMBUS_PSP_LIFT_COST_MODEL,
  SLOT_LO, SLOT_HI - SLOT_LO, psp_lift_overlays, OVERLAY_COUNT, nimbus_psp_game_dispatch, identify_overlay};
NIMBUS_PSP_GAME_EXPORT const NimbusPspLiftInfo* nimbus_psp_get_lift_info(void) { return &lift_info; }'''.replace(
            'BANK_ROWS', ','.join('{%s,%s}' % (U(a), U(z)) for a, z in banks)).replace(
            'BANK_COUNT', str(len(banks)) + 'u').replace('SLOT_LO', U(lo)).replace('SLOT_HI', U(hi))

    def overlay_probes(self, ov, n=8):
        """Per overlay: n (offset, word) pairs on discovered code where this overlay's word differs from the word every
        other overlay has at that offset (or the other overlay is shorter)."""
        res = {}
        for img, disc in ov:
            base = img.code[0][0]
            cands = sorted(a for f in strong_functions(disc) for a in f.insns)
            picked = []
            if cands:
                step = max(1, len(cands) // (4 * n))
                for a in cands[::step] + cands:
                    if len(picked) >= n:
                        break
                    w = img.word(a)
                    if not w or any((a - base, w) == p for p in picked):
                        continue
                    if all(o.word(a) != w for o, _d in ov if o is not img):
                        picked.append((a - base, w))
            while len(picked) < n:
                picked.append(picked[-1] if picked else (0, 0))
            res[img.module_id] = picked[:n]
        return res


STRONG_SEEDS = ("call", "main-call", "overlay-call", "entry", "export")


def strong_functions(disc):
    """Functions reached from strong evidence (calls, main->overlay calls, given seeds). Weak-seeded overlay
    'functions' may be inline data decoded as code, which the game can overwrite; identification avoids them."""
    fs = [f for f in disc.functions.values() if f.seed in STRONG_SEEDS or str(f.seed).startswith("seed-")]
    return fs or list(disc.functions.values())


def code_runs(img, disc):
    """Merged runs (addr, bytes) of every address a discovered function executes (normal or delay slot)."""
    fs = strong_functions(disc)
    addrs = sorted(set(a for f in fs for a in (f.insns | f.slots) if img.word(a) is not None))
    runs = []
    for a in addrs:
        if runs and runs[-1][0] + runs[-1][1] == a:
            runs[-1][1] += 4
        else:
            runs.append([a, 4])
    return [tuple(r) for r in runs]


def fast_digest(data):
    """Python twin of the generated fast_digest_runs() over the concatenated code words."""
    M64 = 0xFFFFFFFFFFFFFFFF
    h = [0x9E3779B97F4A7C15, 0xC2B2AE3D27D4EB4F, 0x165667B19E3779F9, 0x27D4EB2F165667C5]
    K = 0x100000001B3
    import struct as _st
    n = len(data) // 4
    for i, w in enumerate(_st.unpack_from("<%dI" % n, data, 0)):
        x = ((h[i & 3] ^ w) * K) & M64
        h[i & 3] = x ^ (x >> 29)
    rot = lambda v, r: ((v << r) | (v >> (64 - r))) & M64  # noqa: E731
    return h[0] ^ rot(h[1], 17) ^ rot(h[2], 31) ^ rot(h[3], 47) ^ n


def qualification(emitter, report, inputs):
    return {
        "native_semantics": True,
        "interpreter_fallback": False,
        "native_trap_candidates": len(emitter.trap_records),
        "native_traps_proven_unreachable": False,
        "discovery_closure_claimed": False,
        "opcode_differential_qualified": False,
        "vfpu_qualified": False,
        "timing_qualified": False,
        "hle_qualified": False,
        "release_qualified": False,
        "inputs": inputs,
        "instruction_records": report["counts"]["instructions"],
        "limitations": [
            "discovery uses weak seeds (pointer words, code constants, sweep jal, gaps); see discovery report",
            "unbounded jump tables are scanned, not proven",
            "VFPU semantics live in runtime helpers (not part of this sidecar)",
            "div-by-zero / cvt.w.s invalid results follow the generic MIPS convention; Allegrex hardware unverified",
            ("scalar FPU arithmetic uses canonical NaNs and guest FCR31 RM/FS; hardware qualification remains separate"
             if emitter.fcr31 else
             "FPU arithmetic ignores fcr31 rounding mode/flush-to-zero; NaN payload propagation is host-defined"),
            "FPU exception cause/flag bits in fcr31 are not modelled (qemu sets inexact; only the condition bit is kept)",
            "budget: every block charges cost model v1 on entry, checks only at back-edges and calls (not cycle-accurate)",
        ],
    }
