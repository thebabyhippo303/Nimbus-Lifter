# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Allegrex (PSP CPU) instruction decoder.

Little-endian MIPS32r2 integer ISA + single-precision COP1 + Allegrex
extensions, plus a VFPU *skeleton* (see decode_vfpu / VFPU_GAPS.tsv).
Stdlib only.  See README.md and DECODER_SOURCES.md.

decode(word, pc) -> Insn.  Register names in reads/writes are strings:
'r1'..'r31' (r0 never appears), 'f0'..'f31', 'hi', 'lo', 'fcr31', 'fcc'
(FPU condition bit), 'mem' (memory), 'ic' (interrupt control), 'cop0:N'.
"""

# Operand-text conventions: integer regs "$N", FPU regs "$fN", immediates
# decimal, branch/jump targets absolute hex "0x...".

KINDS = ("alu", "branch", "jump", "mem", "fpu", "vfpu", "cop0", "syscall",
         "nop", "unknown")


class Insn(object):
    __slots__ = ("word", "pc", "mnemonic", "kind", "rs", "rt", "rd", "sa",
                 "fs", "ft", "fd", "imm", "target", "delay_slot", "likely",
                 "reads", "writes", "text", "is_call", "is_return",
                 "is_indirect", "conditional", "mem_size", "is_load",
                 "is_store", "extra")

    def __init__(self, word, pc):
        self.word = word
        self.pc = pc
        self.mnemonic = "unknown"
        self.kind = "unknown"
        self.rs = self.rt = self.rd = self.sa = None
        self.fs = self.ft = self.fd = None
        self.imm = None          # numeric immediate (sign per instruction)
        self.target = None       # absolute branch/jump target, if static
        self.delay_slot = False  # executes the following insn first
        self.likely = False      # delay slot annulled when not taken
        self.reads = frozenset()
        self.writes = frozenset()
        self.text = ""
        self.is_call = False
        self.is_return = False
        self.is_indirect = False
        self.conditional = False
        self.mem_size = 0
        self.is_load = False
        self.is_store = False
        self.extra = {}

    @property
    def fallthrough(self):
        """Address after the delay slot (or after the insn if none)."""
        return (self.pc + (8 if self.delay_slot else 4)) & 0xFFFFFFFF

    def __repr__(self):
        return "<Insn %08x: %s>" % (self.pc, self.text)


def _sx(v, bits):
    m = 1 << (bits - 1)
    return (v ^ m) - m


def _r(n):
    return "$%d" % n


def _f(n):
    return "$f%d" % n


def _rs(*ns):
    return frozenset("r%d" % n for n in ns if n)


def _fs(*ns):
    return frozenset("f%d" % n for n in ns)


COND_NAMES = ["f", "un", "eq", "ueq", "olt", "ult", "ole", "ule",
              "sf", "ngle", "seq", "ngl", "lt", "nge", "le", "ngt"]

_SPECIAL_R3 = {  # rd, rs, rt
    0x20: "add", 0x21: "addu", 0x22: "sub", 0x23: "subu", 0x24: "and",
    0x25: "or", 0x26: "xor", 0x27: "nor", 0x2A: "slt", 0x2B: "sltu",
    0x0A: "movz", 0x0B: "movn", 0x2C: "max", 0x2D: "min",
}
_SPECIAL_MULDIV = {  # rs, rt -> hi/lo
    0x18: "mult", 0x19: "multu", 0x1A: "div", 0x1B: "divu",
    0x1C: "madd", 0x1D: "maddu", 0x2E: "msub", 0x2F: "msubu",
}
_MULDIV_RD_LO = {"madd", "maddu", "msub", "msubu"}  # also read hi/lo

_Z_R3 = 0x7C0
_SPECIAL_ZERO = {}
for _k in _SPECIAL_R3:
    _SPECIAL_ZERO[_k] = _Z_R3
_SPECIAL_ZERO.update({
    0x08: (31 << 16) | (31 << 11) | (31 << 6),          # jr
    0x09: (31 << 16) | (31 << 6),                       # jalr
    0x10: (31 << 21) | (31 << 16) | (31 << 6),          # mfhi
    0x12: (31 << 21) | (31 << 16) | (31 << 6),          # mflo
    0x11: (31 << 16) | (31 << 11) | (31 << 6),          # mthi
    0x13: (31 << 16) | (31 << 11) | (31 << 6),          # mtlo
    0x16: (31 << 16) | (31 << 6), 0x17: (31 << 16) | (31 << 6),  # clz/clo
})
for _k in _SPECIAL_MULDIV:
    _SPECIAL_ZERO[_k] = (31 << 11) | (31 << 6)

_TRAP_R = {0x30: "tge", 0x31: "tgeu", 0x32: "tlt", 0x33: "tltu",
           0x34: "teq", 0x36: "tne"}
_TRAP_I = {8: ("tgei", True), 9: ("tgeiu", True), 10: ("tlti", True),
           11: ("tltiu", True), 12: ("teqi", True), 14: ("tnei", True)}

_IMM_ALU = {0x08: ("addi", True), 0x09: ("addiu", True), 0x0A: ("slti", True),
            0x0B: ("sltiu", True), 0x0C: ("andi", False),
            0x0D: ("ori", False), 0x0E: ("xori", False)}

# name, size, load?, merges-rt
_MEM = {
    0x20: ("lb", 1, True), 0x21: ("lh", 2, True), 0x22: ("lwl", 4, True),
    0x23: ("lw", 4, True), 0x24: ("lbu", 1, True), 0x25: ("lhu", 2, True),
    0x26: ("lwr", 4, True), 0x28: ("sb", 1, False), 0x29: ("sh", 2, False),
    0x2A: ("swl", 4, False), 0x2B: ("sw", 4, False), 0x2E: ("swr", 4, False),
    0x30: ("ll", 4, True), 0x38: ("sc", 4, False),
}

_FP_S2 = {0x00: "add", 0x01: "sub", 0x02: "mul", 0x03: "div"}
_FP_S1 = {0x04: "sqrt", 0x05: "abs", 0x06: "mov", 0x07: "neg",
          0x0C: "round.w", 0x0D: "trunc.w", 0x0E: "ceil.w", 0x0F: "floor.w",
          0x24: "cvt.w"}

# --- VFPU ----------------------------------------------------------------
# Encodings come from vfpu_table.py (public pspdev VFPU docs bit diagrams,
# validated against the real binary; see VFPU_EVIDENCE.md).  A word whose
# major opcode is a VFPU slot but which matches no table entry decodes as
# mnemonic "UNKNOWN-VFPU" and is logged as a gap.
import os as _os
import sys as _sys
_sys.path.insert(0, _os.path.dirname(_os.path.abspath(__file__)))
from vfpu_table import VFPU_TABLE  # noqa: E402

VFPU_SLOTS = frozenset((0x12, 0x18, 0x19, 0x1A, 0x1B, 0x32, 0x34, 0x35, 0x36,
                        0x37, 0x3A, 0x3C, 0x3D, 0x3E, 0x3F))
_VFPU_INDEX = {}
for _e in VFPU_TABLE:
    _VFPU_INDEX.setdefault(_e[2] >> 26, []).append(_e)
_SIZE_OF = {"s": 1, "p": 2, "t": 3, "q": 4}


def vfpu_fields(word, fields):
    return {n: (word >> lo) & ((1 << (hi - lo + 1)) - 1) for n, hi, lo in fields}


def lookup_vfpu(word):
    """-> (mnemonic, {field: value}) or None."""
    for mn, mask, val, fields in _VFPU_INDEX.get(word >> 26, ()):
        if word & mask == val:
            return mn, vfpu_fields(word, fields)
    return None


def vreg(r, kind, size):
    """Decode a 7-bit VFPU register field.

    kind 'v' = scalar (size 1) or vector, 'm' = matrix.  Returns
    (name, elems, valid): name per the docs' convention (S/C/R/M/E + matrix
    + two digits), elems = list of linear storage indices m*16+col*4+row
    (vectors: element order; matrices: outer-major), valid = False if the
    field uses an alignment the docs say is not addressable.
    Encoding of the field: bits 6..5 = row (scalars), bit 5 = transposed
    flag (vectors/matrices), bits 4..2 = matrix, bits 1..0 = column/line,
    bit 6 = start offset (pair: row/col 2, trio: 1, quad: must be 0).
    """
    m = (r >> 2) & 7
    low = r & 3
    if kind == "v" and size == 1:
        row = (r >> 5) & 3
        return "S%d%d%d" % (m, low, row), [m * 16 + low * 4 + row], True
    trans = (r >> 5) & 1
    b6 = (r >> 6) & 1
    start = b6 * {2: 2, 3: 1, 4: 0}[size]
    valid = not (size == 4 and b6)
    if kind == "v":
        if not trans:
            return ("C%d%d%d" % (m, low, start),
                    [m * 16 + low * 4 + start + k for k in range(size)], valid)
        return ("R%d%d%d" % (m, start, low),
                [m * 16 + (start + k) * 4 + low for k in range(size)], valid)
    # matrix
    if size == 2:
        valid = valid and (low & 1) == 0
    elif size == 3:
        valid = valid and (low & 2) == 0
    else:
        valid = valid and low == 0
    if not trans:
        return ("M%d%d%d" % (m, low, start),
                [m * 16 + (low + c) * 4 + start + k
                 for c in range(size) for k in range(size)], valid)
    return ("E%d%d%d" % (m, start, low),
            [m * 16 + (start + c) * 4 + low + k
             for k in range(size) for c in range(size)], valid)


def _shape(base, n, sfx):
    """Operand shapes {role: (kind, size)} for rd/rs/rt (author knowledge of
    standard VFPU operand typing; naming/reads-writes only, never encoding)."""
    v = lambda s: ("v", s)
    m = lambda s: ("m", s)
    sh = {"rd": v(n), "rs": v(n), "rt": v(n)}
    if base in ("vdot", "vhdp", "vdet"):
        sh["rd"] = v(1)
    elif base in ("vfad", "vavg"):
        sh["rd"] = v(1)
    elif base == "vscl":
        sh["rt"] = v(1)
    elif base == "vmscl":
        sh.update(rd=m(n), rs=m(n), rt=v(1))
    elif base == "vmmul":
        sh.update(rd=m(n), rs=m(n), rt=m(n))
    elif base in ("vmmov",):
        sh.update(rd=m(n), rs=m(n))
    elif base in ("vmidt", "vmzero", "vmone"):
        sh.update(rd=m(n))
    elif base in ("vtfm2", "vtfm3", "vtfm4"):
        sh.update(rs=m(n))
    elif base in ("vhtfm2", "vhtfm3", "vhtfm4"):
        sh.update(rs=m(n), rt=v(n - 1))
    elif base == "vrot":
        sh["rs"] = v(1)
    elif base in ("vi2c", "vi2uc"):
        sh.update(rd=v(1), rs=v(4))
    elif base in ("vi2s", "vi2us", "vf2h"):
        sh.update(rd=v(n // 2), rs=v(n))
    elif base == "vh2f":
        sh.update(rd=v(n * 2), rs=v(n))
    elif base in ("vs2i", "vus2i", "vsocp"):
        sh.update(rd=v(n * 2), rs=v(n))
    elif base in ("vc2i", "vuc2ifs"):
        sh.update(rd=v(4), rs=v(1))
    elif base in ("vt4444", "vt5551", "vt5650"):
        sh.update(rd=v(2), rs=v(4))
    return sh


_RS_ONLY_RD = frozenset(("vmov", "vabs", "vneg", "vsat0", "vsat1", "vrcp",
                         "vrsq", "vsin", "vcos", "vexp2", "vlog2", "vsqrt",
                         "vasin", "vnrcp", "vnsin", "vrexp2", "vsrt1", "vsrt2",
                         "vsrt3", "vsrt4", "vbfy1", "vbfy2", "vsgn", "vocp",
                         "vlgb", "vsbz", "vwbn", "vmmov", "vcmovf", "vcmovt",
                         "vf2in", "vf2iz", "vf2iu", "vf2id", "vi2f", "vrot",
                         "vsocp", "vfad", "vavg", "vi2c", "vi2uc", "vi2s",
                         "vi2us", "vf2h", "vh2f", "vs2i", "vus2i", "vc2i",
                         "vuc2ifs", "vt4444", "vt5551", "vt5650", "vrndf1x"))
_NO_RS = frozenset(("vcst", "vzero", "vone", "vidt", "vmidt", "vmzero",
                    "vmone", "vrndi", "vrndf1", "vrndf2", "vrnds", "viim",
                    "vfim", "vnop", "vflush", "vsync"))
_CTRL_NAMES = {128: "pfxs", 129: "pfxt", 130: "pfxd", 131: "vcc", 135: "rev"}


def decode_prefix(kind, imm24):
    """Prefix word payload -> dict (layout from the public docs' prefix
    section, cross-checked by the high-bit-zero statistics in VFPU_EVIDENCE)."""
    if kind == "vpfxd":
        return {"sat": [(imm24 >> (2 * i)) & 3 for i in range(4)],
                "mask": [(imm24 >> (8 + i)) & 1 for i in range(4)],
                "spare": imm24 >> 12}
    return {"swz": [(imm24 >> (2 * i)) & 3 for i in range(4)],
            "abs": [(imm24 >> (8 + i)) & 1 for i in range(4)],
            "cst": [(imm24 >> (12 + i)) & 1 for i in range(4)],
            "neg": [(imm24 >> (16 + i)) & 1 for i in range(4)],
            "spare": imm24 >> 20}


def decode_vfpu(word):
    """Classify a VFPU-space word.  None if the major opcode is not a VFPU
    slot, else a dict {class, mnemonic, raw, fields}.  Mnemonic is
    'UNKNOWN-VFPU' when no table entry matches."""
    op = word >> 26
    if op not in VFPU_SLOTS:
        return None
    r = lookup_vfpu(word)
    if r is None:
        return {"class": "vfpu.unknown", "mnemonic": "UNKNOWN-VFPU",
                "raw": word, "fields": {"op": op, "low26": word & 0x3FFFFFF}}
    mn, f = r
    return {"class": "vfpu", "mnemonic": mn, "raw": word, "fields": f}


def _fmt_vreg(name):
    return name


def _build_vfpu(i, v, word, pc, done, branch):
    mn = v["mnemonic"]
    f = v["fields"]
    if mn == "UNKNOWN-VFPU":
        i.extra["vfpu"] = {"unknown": True, "op": word >> 26}
        i.extra["why"] = "vfpu-unknown"
        return done(mn, "vfpu", "UNKNOWN-VFPU .word 0x%08x" % word)
    base, _, sfx = mn.partition(".")
    n = _SIZE_OF.get(sfx, 1)
    info = {"base": base, "size": n, "fields": f, "operands": []}
    i.extra["vfpu"] = info
    rd_, wr_ = set(), set()
    if mn in ("bvf", "bvt", "bvfl", "bvtl"):
        simm = _sx(f["offset"], 16)
        cc = f["vfpucc"]
        info["cc"] = cc
        t = (pc + 4 + (simm << 2)) & 0xFFFFFFFF
        return branch(mn, "%s %d, 0x%x" % (mn, cc, t), {"vcc"},
                      likely=mn.endswith("l"))
    if mn in ("vpfxs", "vpfxt", "vpfxd"):
        info["prefix"] = decode_prefix(mn, f["imm24"])
        i.imm = f["imm24"]
        return done(mn, "vfpu", "%s 0x%x" % (mn, f["imm24"]), (),
                    {mn.replace("vpfx", "pfx")})
    if mn in ("vnop", "vflush", "vsync"):
        return done(mn, "vfpu", mn, {"pfxs", "pfxt", "pfxd"} if mn == "vnop" else ())
    if mn in ("mfvc", "mtvc"):
        cr = f["ccreg"]
        info["ccreg"] = cr
        info["data_reg"] = cr < 128
        i.rt = f["gpr"]
        reg = ("v%d" % cr) if cr < 128 else "vc%d" % cr
        if mn == "mfvc":
            return done(mn, "vfpu", "mfvc %s, $%d" % (_r(f["gpr"]), cr), {reg},
                        _rs(f["gpr"]))
        return done(mn, "vfpu", "mtvc %s, $%d" % (_r(f["gpr"]), cr), _rs(f["gpr"]),
                    {reg})
    if mn in ("vmtvc", "vmfvc"):
        cr = f["ccreg"]
        info["ccreg"] = cr
        if mn == "vmtvc":
            nm, el, ok = vreg(f["rs"], "v", 1)
            return done(mn, "vfpu", "vmtvc $%d, %s" % (cr, nm),
                        {"v%d" % x for x in el}, {"vc%d" % cr})
        nm, el, ok = vreg(f["rd"], "v", 1)
        return done(mn, "vfpu", "vmfvc %s, $%d" % (nm, cr), {"vc%d" % cr},
                    {"v%d" % x for x in el})
    if base in ("lv", "sv", "lvl", "lvr", "svl", "svr"):
        q = sfx == "q"
        lo = f["rtlo"]
        hi = f["rthi"]
        r7 = lo | (hi << 5)
        nm, el, ok = vreg(r7, "v", 4 if q else 1)
        off = _sx(f["offset"] << 2, 16)
        i.rs = f["gpr"]
        i.imm = off
        i.mem_size = 16 if q else 4
        load = base in ("lv", "lvl", "lvr")
        i.is_load, i.is_store = load, not load
        info["operands"].append(dict(role="vt", name=nm, elems=el, valid=ok))
        t = "%s %s, %d(%s)" % (mn, nm, off, _r(f["gpr"]))
        if f.get("wb"):
            t += ", wb"
            info["wb"] = 1
        vs = {"v%d" % x for x in el}
        if load:
            rd_ = _rs(f["gpr"]) | {"mem"}
            if base in ("lvl", "lvr"):
                rd_ |= vs
            return done(mn, "vfpu", t, rd_, vs)
        return done(mn, "vfpu", t, _rs(f["gpr"]) | vs, {"mem"})
    # --- data-processing forms ---
    sh = _shape(base, n, sfx)
    ops = []
    for role in ("rd", "rs", "rt"):
        if role not in f:
            continue
        kind, sz = sh[role]
        r7 = f[role]
        nm, el, ok = vreg(r7, kind, sz)
        info["operands"].append(dict(role=role, name=nm, elems=el, valid=ok,
                                     kind=kind, size=sz))
        ops.append((role, nm, el))
    extra = []
    for k in ("imval", "cond", "cc_sel"):
        if k in f:
            extra.append("%d" % f[k])
    if base == "viim":
        extra = ["%d" % _sx(f["imval"], 16)]
    text_ops = [nm for role, nm, el in ops if role == "rd"]
    if base == "vcmp":
        text_ops = ["cond%d" % f["cond"]]
        extra = []
    text_ops += [nm for role, nm, el in ops if role != "rd"] + extra
    for role, nm, el in ops:
        s = {"v%d" % x for x in el}
        if role == "rd" and base != "vcmp":
            wr_ |= s
        else:
            rd_ |= s
    if base in ("vcmovf", "vcmovt"):
        rd_ |= {"vcc"}
        rd_ |= {"v%d" % x for role, nm, el in ops if role == "rd" for x in el}
    if base == "vcmp":
        wr_ |= {"vcc"}
    if base in ("vrnds", "vrndi", "vrndf1", "vrndf2"):
        rd_ |= {"vrnd"}
        wr_ |= {"vrnd"}
    if base in ("vsrt1", "vsrt2", "vsrt3", "vsrt4"):
        pass
    pf = {"pfxs", "pfxt", "pfxd"}
    return done(mn, "vfpu", "%s %s" % (mn, ", ".join(text_ops)),
                rd_ | pf, wr_ | pf)


# Gap recording: census.py/consumers call record_vfpu_gap().
VFPU_GAP_LOG = {}


def record_vfpu_gap(word, pc, log=None):
    log = VFPU_GAP_LOG if log is None else log
    ent = log.get(word)
    if ent is None:
        log[word] = [pc, 1]
    else:
        ent[1] += 1


def write_vfpu_gaps(path, log=None):
    log = VFPU_GAP_LOG if log is None else log
    with open(path, "w") as fh:
        fh.write("word\tpc\tcount\n")
        for w, (pc, n) in sorted(log.items(), key=lambda kv: -kv[1][1]):
            fh.write("0x%08x\t0x%08x\t%d\n" % (w, pc, n))


# --- main decoder ------------------------------------------------------------

def decode(word, pc=0):
    word &= 0xFFFFFFFF
    pc &= 0xFFFFFFFF
    i = Insn(word, pc)
    op = word >> 26
    rs = (word >> 21) & 31
    rt = (word >> 16) & 31
    rd = (word >> 11) & 31
    sa = (word >> 6) & 31
    fn = word & 63
    imm = word & 0xFFFF
    simm = _sx(imm, 16)
    i.rs, i.rt, i.rd, i.sa = rs, rt, rd, sa

    def done(mn, kind, text, reads=(), writes=()):
        i.mnemonic = mn
        i.kind = kind
        i.text = text
        i.reads = frozenset(reads)
        i.writes = frozenset(writes)
        return i

    def unknown(why="unknown"):
        i.extra["why"] = why
        return done("unknown", "unknown", ".word 0x%08x" % word)

    def branch(mn, text, reads, link=False, likely=False, cond=True):
        i.target = (pc + 4 + (simm << 2)) & 0xFFFFFFFF
        i.imm = simm
        i.delay_slot = True
        i.likely = likely
        i.conditional = cond
        i.is_call = link
        w = {"r31"} if link else set()
        return done(mn, "branch", text, reads, w)

    if op == 0:  # SPECIAL
        if word == 0:
            return done("nop", "nop", "nop")
        if word == 0x40:
            return done("ssnop", "nop", "ssnop")
        if word == 0xC0:
            return done("ehb", "nop", "ehb")
        zm = _SPECIAL_ZERO.get(fn)
        if zm is not None and word & zm:
            return unknown("special reserved bits")
        if fn in (0x00, 0x02, 0x03):
            if fn == 0x02 and rs == 1:
                mn = "rotr"
            elif rs != 0:
                return unknown("special shift rs")
            else:
                mn = {0: "sll", 2: "srl", 3: "sra"}[fn]
            i.sa = sa
            i.imm = sa
            return done(mn, "alu", "%s %s, %s, %d" % (mn, _r(rd), _r(rt), sa),
                        _rs(rt), _rs(rd))
        if fn in (0x04, 0x06, 0x07):
            if fn == 0x06 and sa == 1:
                mn = "rotrv"
            elif sa != 0:
                return unknown("special shiftv sa")
            else:
                mn = {4: "sllv", 6: "srlv", 7: "srav"}[fn]
            return done(mn, "alu", "%s %s, %s, %s" % (mn, _r(rd), _r(rt), _r(rs)),
                        _rs(rt, rs), _rs(rd))
        if fn == 0x08:
            i.delay_slot = True
            i.is_indirect = True
            i.is_return = rs == 31
            return done("jr", "jump", "jr %s" % _r(rs), _rs(rs))
        if fn == 0x09:
            i.delay_slot = True
            i.is_indirect = True
            i.is_call = True
            t = "jalr %s" % _r(rs) if rd == 31 else \
                "jalr %s, %s" % (_r(rd), _r(rs))
            return done("jalr", "jump", t, _rs(rs), _rs(rd))
        if fn in (0x0A, 0x0B) or fn in _SPECIAL_R3:
            mn = _SPECIAL_R3[fn]
            rds = _rs(rs, rt)
            if fn in (0x0A, 0x0B):
                rds |= _rs(rd)  # conditional write keeps old value
            return done(mn, "alu", "%s %s, %s, %s" % (mn, _r(rd), _r(rs), _r(rt)),
                        rds, _rs(rd))
        if fn == 0x0C:
            i.imm = (word >> 6) & 0xFFFFF
            i.conditional = False
            return done("syscall", "syscall", "syscall 0x%x" % i.imm)
        if fn == 0x0D:
            i.imm = (word >> 6) & 0xFFFFF
            c1, c2 = (word >> 16) & 0x3FF, (word >> 6) & 0x3FF
            return done("break", "syscall", "break %d, %d" % (c1, c2)
                        if c2 else "break %d" % c1)
        if fn == 0x0F:
            i.imm = sa
            return done("sync", "nop", "sync %d" % sa if sa else "sync")
        if fn in (0x10, 0x12):
            mn = "mfhi" if fn == 0x10 else "mflo"
            return done(mn, "alu", "%s %s" % (mn, _r(rd)),
                        {"hi" if fn == 0x10 else "lo"}, _rs(rd))
        if fn in (0x11, 0x13):
            mn = "mthi" if fn == 0x11 else "mtlo"
            return done(mn, "alu", "%s %s" % (mn, _r(rs)), _rs(rs),
                        {"hi" if fn == 0x11 else "lo"})
        if fn in (0x16, 0x17):  # Allegrex clz/clo live in SPECIAL
            mn = "clz" if fn == 0x16 else "clo"
            return done(mn, "alu", "%s %s, %s" % (mn, _r(rd), _r(rs)),
                        _rs(rs), _rs(rd))
        if fn in _SPECIAL_MULDIV:
            mn = _SPECIAL_MULDIV[fn]
            rds = _rs(rs, rt) | ({"hi", "lo"} if mn in _MULDIV_RD_LO else set())
            return done(mn, "alu", "%s %s, %s" % (mn, _r(rs), _r(rt)), rds,
                        {"hi", "lo"})
        if fn in _TRAP_R:
            mn = _TRAP_R[fn]
            code = (word >> 6) & 0x3FF
            i.imm = code
            i.conditional = True
            t = "%s %s, %s" % (mn, _r(rs), _r(rt))
            if code:
                t += ", %d" % code
            return done(mn, "alu", t, _rs(rs, rt))
        return unknown("special funct")

    if op == 1:  # REGIMM
        names = {0: ("bltz", False, False), 1: ("bgez", False, False),
                 2: ("bltzl", False, True), 3: ("bgezl", False, True),
                 0x10: ("bltzal", True, False), 0x11: ("bgezal", True, False),
                 0x12: ("bltzall", True, True), 0x13: ("bgezall", True, True)}
        if rt in _TRAP_I:
            mn, signed = _TRAP_I[rt]
            i.imm = simm if signed else imm
            i.conditional = True
            return done(mn, "alu", "%s %s, %d" % (mn, _r(rs), i.imm), _rs(rs))
        if rt == 0x1F:
            i.imm = simm
            return done("synci", "mem", "synci %d(%s)" % (simm, _r(rs)), _rs(rs))
        if rt not in names:
            return unknown("regimm")
        mn, link, lk = names[rt]
        t = (pc + 4 + (simm << 2)) & 0xFFFFFFFF
        return branch(mn, "%s %s, 0x%x" % (mn, _r(rs), t), _rs(rs), link, lk)

    if op in (2, 3):
        i.target = ((pc + 4) & 0xF0000000) | ((word & 0x3FFFFFF) << 2)
        i.delay_slot = True
        i.is_call = op == 3
        mn = "jal" if op == 3 else "j"
        return done(mn, "jump", "%s 0x%x" % (mn, i.target), (),
                    {"r31"} if op == 3 else ())

    if op in (4, 5, 0x14, 0x15):
        mn = {4: "beq", 5: "bne", 0x14: "beql", 0x15: "bnel"}[op]
        t = (pc + 4 + (simm << 2)) & 0xFFFFFFFF
        return branch(mn, "%s %s, %s, 0x%x" % (mn, _r(rs), _r(rt), t),
                      _rs(rs, rt), likely=op >= 0x14,
                      cond=not (op in (4, 0x14) and rs == rt))
    if op in (6, 7, 0x16, 0x17):
        if rt != 0:
            return unknown("blez/bgtz rt")
        mn = {6: "blez", 7: "bgtz", 0x16: "blezl", 0x17: "bgtzl"}[op]
        t = (pc + 4 + (simm << 2)) & 0xFFFFFFFF
        return branch(mn, "%s %s, 0x%x" % (mn, _r(rs), t), _rs(rs),
                      likely=op >= 0x16)

    if op in _IMM_ALU:
        mn, signed = _IMM_ALU[op]
        v = simm if signed else imm
        i.imm = v
        return done(mn, "alu", "%s %s, %s, %d" % (mn, _r(rt), _r(rs), v),
                    _rs(rs), _rs(rt))
    if op == 0x0F:
        if rs != 0:
            return unknown("lui rs")
        i.imm = imm
        return done("lui", "alu", "lui %s, %d" % (_r(rt), imm), (), _rs(rt))

    if op == 0x10:  # COP0
        if rs == 0 and (word & 0x7F8) == 0:
            i.imm = word & 7
            return done("mfc0", "cop0", "mfc0 %s, $%d, %d" % (_r(rt), rd, i.imm),
                        {"cop0:%d" % rd}, _rs(rt))
        if rs == 4 and (word & 0x7F8) == 0:
            i.imm = word & 7
            return done("mtc0", "cop0", "mtc0 %s, $%d, %d" % (_r(rt), rd, i.imm),
                        _rs(rt), {"cop0:%d" % rd})
        if rs == 0x0B and rd == 12 and sa == 0 and (fn & 0x1F) == 0:
            mn = "ei" if fn & 0x20 else "di"
            return done(mn, "cop0", "%s %s" % (mn, _r(rt)) if rt else mn, {"cop0:12"},
                        _rs(rt) | {"cop0:12"})
        if word == 0x42000018:
            i.is_indirect = True
            return done("eret", "cop0", "eret")
        return unknown("cop0")

    if op == 0x11:  # COP1 (single precision only)
        fs_, ft_, fd_ = rd, rt, sa
        i.fs, i.ft, i.fd = fs_, ft_, fd_
        if rs == 0 and (word & 0x7FF) == 0:
            return done("mfc1", "fpu", "mfc1 %s, %s" % (_r(rt), _f(rd)),
                        _fs(rd), _rs(rt))
        if rs == 4 and (word & 0x7FF) == 0:
            return done("mtc1", "fpu", "mtc1 %s, %s" % (_r(rt), _f(rd)),
                        _rs(rt), _fs(rd))
        if rs == 2 and (word & 0x7FF) == 0:
            return done("cfc1", "fpu", "cfc1 %s, $%d" % (_r(rt), rd),
                        {"fcr31"}, _rs(rt))
        if rs == 6 and (word & 0x7FF) == 0:
            return done("ctc1", "fpu", "ctc1 %s, $%d" % (_r(rt), rd),
                        _rs(rt), {"fcr31"})
        if rs == 8:
            if (word >> 18) & 7:
                return unknown("bc1 cc")
            nm = {0: "bc1f", 1: "bc1t", 2: "bc1fl", 3: "bc1tl"}.get(rt & 3)
            if rt > 3:
                return unknown("bc1")
            t = (pc + 4 + (simm << 2)) & 0xFFFFFFFF
            return branch(nm, "%s 0x%x" % (nm, t), {"fcc"}, likely=rt >= 2)
        if rs == 0x10:  # S
            if fn in _FP_S2:
                mn = _FP_S2[fn] + ".s"
                return done(mn, "fpu", "%s %s, %s, %s" % (mn, _f(fd_), _f(fs_), _f(ft_)),
                            _fs(fs_, ft_), _fs(fd_))
            if fn in _FP_S1 and ft_ == 0:
                mn = _FP_S1[fn] + ".s"
                return done(mn, "fpu", "%s %s, %s" % (mn, _f(fd_), _f(fs_)),
                            _fs(fs_), _fs(fd_))
            if fn >= 0x30 and (word >> 8) & 7 == 0 and sa == 0:
                mn = "c.%s.s" % COND_NAMES[fn & 15]
                return done(mn, "fpu", "%s %s, %s" % (mn, _f(fs_), _f(ft_)),
                            _fs(fs_, ft_), {"fcc"})
            return unknown("cop1.s")
        if rs == 0x14 and fn == 0x20 and ft_ == 0:
            return done("cvt.s.w", "fpu", "cvt.s.w %s, %s" % (_f(fd_), _f(fs_)),
                        _fs(fs_), _fs(fd_))
        return unknown("cop1")

    if op == 0x1F:  # SPECIAL3
        if fn == 0:
            size = rd + 1
            if sa + size > 32:
                return unknown("ext range")
            i.extra.update(pos=sa, size=size)
            return done("ext", "alu", "ext %s, %s, %d, %d" % (_r(rt), _r(rs), sa, size),
                        _rs(rs), _rs(rt))
        if fn == 4:
            size = rd - sa + 1
            if size < 1:
                return unknown("ins range")
            i.extra.update(pos=sa, size=size)
            return done("ins", "alu", "ins %s, %s, %d, %d" % (_r(rt), _r(rs), sa, size),
                        _rs(rs, rt), _rs(rt))
        if fn == 0x20 and rs == 0:
            mn = {2: "wsbh", 3: "wsbw", 0x10: "seb", 0x14: "bitrev",
                  0x18: "seh"}.get(sa)
            if mn:
                return done(mn, "alu", "%s %s, %s" % (mn, _r(rd), _r(rt)),
                            _rs(rt), _rs(rd))
        return unknown("special3")

    if op == 0x1C:  # Allegrex SPECIAL2: halt / mfic / mtic
        if word == 0x70000000:
            return done("halt", "cop0", "halt")
        if fn == 0x24 and rs == 0 and sa == 0:
            return done("mfic", "cop0", "mfic %s, $%d" % (_r(rt), rd),
                        {"ic"}, _rs(rt))
        if fn == 0x26 and rs == 0 and sa == 0:
            return done("mtic", "cop0", "mtic %s, $%d" % (_r(rt), rd),
                        _rs(rt), {"ic"})
        return unknown("special2")

    if op in _MEM:
        mn, size, load = _MEM[op]
        i.imm = simm
        i.mem_size = size
        i.is_load, i.is_store = load, not load
        t = "%s %s, %d(%s)" % (mn, _r(rt), simm, _r(rs))
        if load:
            r = _rs(rs, rt) if mn in ("lwl", "lwr") else _rs(rs)
            return done(mn, "mem", t, r | {"mem"}, _rs(rt))
        r = _rs(rs, rt)
        return done(mn, "mem", t, r, {"mem"})
    if op in (0x31, 0x39):
        ld = op == 0x31
        mn = "lwc1" if ld else "swc1"
        i.imm, i.mem_size, i.ft = simm, 4, rt
        i.is_load, i.is_store = ld, not ld
        t = "%s %s, %d(%s)" % (mn, _f(rt), simm, _r(rs))
        if ld:
            return done(mn, "mem", t, _rs(rs) | {"mem"}, _fs(rt))
        return done(mn, "mem", t, _rs(rs) | _fs(rt), {"mem"})
    if op == 0x2F:
        i.imm = simm
        return done("cache", "mem", "cache %d, %d(%s)" % (rt, simm, _r(rs)),
                    _rs(rs), ())
    if op == 0x33:
        i.imm = simm
        return done("pref", "nop", "pref %d, %d(%s)" % (rt, simm, _r(rs)),
                    _rs(rs), ())

    v = decode_vfpu(word)
    if v is not None:
        return _build_vfpu(i, v, word, pc, done, branch)
    return unknown("opcode")


def decode_blob(data, base):
    """Yield Insn for each little-endian word of bytes `data` at `base`."""
    n = len(data) // 4
    for k in range(n):
        w = int.from_bytes(data[4 * k:4 * k + 4], "little")
        yield decode(w, base + 4 * k)
