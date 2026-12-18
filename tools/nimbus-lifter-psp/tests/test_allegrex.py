# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import os
import random
import re
import sys
import unittest
from collections import Counter

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
sys.path.insert(0, HERE)
import allegrex as A          # noqa: E402
import llvm_oracle as L       # noqa: E402

N_PER_FAMILY = int(os.environ.get("ALLEGREX_TEST_N", "1500"))
STATS = Counter()
FAILS = []

_num = re.compile(r"-?0x[0-9a-f]+|-?\d+")


def norm(text):
    """Normalise operand text: lowercase, numbers -> decimal (mod 2^32 for
    absolute targets handled by caller), whitespace squeezed."""
    text = text.strip().lower()
    text = re.sub(r"\s+", " ", text)
    text = re.sub(r"\s*,\s*", ", ", text)
    return _num.sub(lambda m: str(int(m.group(0), 0)), text)


BR_ABS = ("beq", "bne", "blez", "bgtz", "beql", "bnel", "blezl", "bgtzl",
          "bltz", "bgez", "bltzl", "bgezl", "bltzal", "bgezal", "bltzall",
          "bgezall", "bc1f", "bc1t", "bc1fl", "bc1tl")


REGN = ["zero", "at", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t1", "t2",
        "t3", "t4", "t5", "t6", "t7", "s0", "s1", "s2", "s3", "s4", "s5", "s6",
        "s7", "t8", "t9", "k0", "k1", "gp", "sp", "fp", "ra"]
REGMAP = dict((n, i) for i, n in enumerate(REGN))


def llvm_norm(t):
    """Turn LLVM output (pc=0 relative branch offsets) into our format."""
    t = re.sub(r"\$([a-z][a-z0-9]*)\b",
               lambda m: "$%d" % REGMAP[m.group(1)] if m.group(1) in REGMAP
               else m.group(0), t)
    t = canon(norm(t))
    mn = t.split(" ")[0]
    if mn in BR_ABS or mn in ("j", "jal"):
        head, _, last = t.rpartition(", ") if "," in t else t.rpartition(" ")
        v = int(last) & 0xFFFFFFFF
        return norm("%s%s%d" % (head, ", " if "," in t else " ", v))
    return t


def my_norm(t):
    t = norm(t)
    return t


# aliases LLVM prints for canonical forms
def canon(t):
    t = re.sub(r"^(divu?) \$0, ", r"\1 ", t)
    t = re.sub(r"^b (-?\d+)$", r"beq $0, $0, \1", t)
    t = re.sub(r"^bal (-?\d+)$", r"bgezal $0, \1", t)
    t = re.sub(r"^move (\$\d+), (\$\d+)$", r"addu \1, \2, $0", t)
    t = re.sub(r"^or (\$\d+), (\$\d+), \$0$", r"addu \1, \2, $0", t)
    t = re.sub(r"^beqz (\$\d+), (-?\d+)$", r"beq \1, $0, \2", t)
    t = re.sub(r"^beqzl (\$\d+), (-?\d+)$", r"beql \1, $0, \2", t)
    t = re.sub(r"^bnezl (\$\d+), (-?\d+)$", r"bnel \1, $0, \2", t)
    t = re.sub(r"^bnez (\$\d+), (-?\d+)$", r"bne \1, $0, \2", t)
    t = re.sub(r"^neg (\$\d+), (\$\d+)$", r"sub \1, $0, \2", t)
    t = re.sub(r"^negu (\$\d+), (\$\d+)$", r"subu \1, $0, \2", t)
    t = re.sub(r"^not (\$\d+), (\$\d+)$", r"nor \1, \2, $0", t)
    t = re.sub(r"^jr (\$31)$", r"jr \1", t)
    return t


def gen_words(rng, n):
    """Structured random words per major opcode / funct family."""
    ws = []
    for _ in range(n):
        ws.append(rng.getrandbits(32))
    return ws


def family_words(rng, op, n, extra=None):
    out = []
    for _ in range(n):
        w = rng.getrandbits(32)
        w = (w & 0x03FFFFFF) | (op << 26)
        if extra:
            w = extra(w, rng)
        out.append(w)
    return out


def special(w, rng):
    # bias toward canonical zero fields so a good fraction is valid
    w &= ~(0x3F)
    w |= rng.choice(range(64))
    if rng.random() < 0.8:
        fn = w & 63
        if fn in (0x08,):
            w &= ~((31 << 11) | (31 << 16) | (31 << 6))
        elif fn in (0x10, 0x12):
            w &= ~((31 << 21) | (31 << 16) | (31 << 6))
        elif fn in (0x11, 0x13):
            w &= ~((31 << 16) | (31 << 11) | (31 << 6))
        elif fn in (0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x2E, 0x2F):
            w &= ~((31 << 11) | (31 << 6))
        elif fn in (0x16, 0x17):
            w &= ~((31 << 16) | (31 << 6))
        elif fn in (0x00, 0x02, 0x03):
            w &= ~(31 << 21) if rng.random() < .9 else w
        elif fn in (0x04, 0x06, 0x07):
            w &= ~(31 << 6)
        elif fn < 0x0C or fn >= 0x20:
            w &= ~(31 << 6)
    return w


def regimm(w, rng):
    w = (w & ~(31 << 16)) | (rng.choice([0, 1, 2, 3, 0x10, 0x11, 0x12, 0x13,
                                        4, 8, 0x1F]) << 16)
    return w


def cop1(w, rng):
    rs = rng.choice([0, 2, 4, 6, 8, 0x10, 0x11, 0x14, 3])
    w = (w & ~(31 << 21)) | (rs << 21)
    if rs in (0, 2, 4, 6):
        w &= ~0x7FF
    elif rs == 8:
        w &= ~(7 << 18)
    else:
        if rng.random() < .8:
            w = (w & ~0x3F) | rng.choice(list(range(0, 16)) + [0x24, 0x20,
                                                                0x21] +
                                         list(range(0x30, 0x40)))
        if rng.random() < .7 and (w & 0x3F) >= 0x30:
            w &= ~(0x7 << 8)
            w &= ~(31 << 6)
        elif rng.random() < .7:
            if (w & 0x3F) in (4, 5, 6, 7, 12, 13, 14, 15, 0x24, 0x20):
                w &= ~(31 << 16)
    return w


def cop0(w, rng):
    rs = rng.choice([0, 4, 0x0B, 0x10, 2])
    w = (w & ~(31 << 21)) | (rs << 21)
    if rs in (0, 4):
        w &= ~0x7FF
    return w


def special3(w, rng):
    fn = rng.choice([0, 4, 0x20, 0x3B, 1])
    w = (w & ~0x3F) | fn
    if fn == 0x20:
        w = (w & ~(31 << 21))
        w = (w & ~(31 << 6)) | (rng.choice([2, 3, 0x10, 0x14, 0x18, 4]) << 6)
    return w


FAMILIES = {
    "special": (0x00, special),
    "regimm": (0x01, regimm),
    "j": (0x02, None), "jal": (0x03, None),
    "beq": (0x04, None), "bne": (0x05, None),
    "blez": (0x06, lambda w, r: w & ~(31 << 16) if r.random() < .8 else w),
    "bgtz": (0x07, lambda w, r: w & ~(31 << 16) if r.random() < .8 else w),
    "addi": (0x08, None), "addiu": (0x09, None), "slti": (0x0A, None),
    "sltiu": (0x0B, None), "andi": (0x0C, None), "ori": (0x0D, None),
    "xori": (0x0E, None),
    "lui": (0x0F, lambda w, r: w & ~(31 << 21) if r.random() < .8 else w),
    "cop0": (0x10, cop0), "cop1": (0x11, cop1),
    "beql": (0x14, None), "bnel": (0x15, None),
    "blezl": (0x16, lambda w, r: w & ~(31 << 16)),
    "bgtzl": (0x17, lambda w, r: w & ~(31 << 16)),
    "special3": (0x1F, special3),
}
for _op in (0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x28, 0x29, 0x2A,
            0x2B, 0x2E, 0x2F, 0x30, 0x31, 0x33, 0x38, 0x39):
    FAMILIES["mem%02x" % _op] = (_op, None)

# LLVM-valid encodings the Allegrex does not have (double/paired-single/
# 64-bit FPU, FPU condition codes 1-7, MIPS32r2 FR-mode moves, ...).
NOT_ALLEGREX = re.compile(r"\.d\b|\.l\b|\.ps\b|\$fcc[1-7]|^(mfhc1|mthc1|movf|movt|"
                          r"recip|rsqrt|movn\.|movz\.|movf\.|movt\.|"
                          r"cvt\.s\.pl|cvt\.s\.pu|ldc1|sdc1)")

# Instructions whose Allegrex encoding differs from MIPS32 (or that LLVM does
# not know): verified through a re-encode to the MIPS32 form below, or by
# the hand vectors in AllegrexVectors.
ALLEGREX_ONLY = {"clz", "clo", "madd", "maddu", "msub", "msubu", "max", "min",
                 "wsbw", "bitrev", "halt", "mfic", "mtic", "rotr", "rotrv"}


class Differential(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if L.find_llvm_mc() is None:
            raise unittest.SkipTest("llvm-mc not found")

    def test_differential_families(self):
        rng = random.Random(0x5EED)
        total = 0
        for name, (op, fix) in sorted(FAMILIES.items()):
            words = family_words(rng, op, N_PER_FAMILY, fix)
            ref = L.llvm_disasm(words)
            for w, r in zip(words, ref):
                mine = A.decode(w, 0)
                total += 1
                if r is None:
                    if mine.mnemonic != "unknown" and \
                            mine.mnemonic not in ALLEGREX_ONLY:
                        FAILS.append(("mine-accepts-llvm-rejects", w, mine.text))
                    STATS["llvm-rejected"] += 1
                    continue
                if mine.mnemonic == "unknown":
                    m = re.match(r"(ext|ins)\s.*?(\d+), (\d+)$", r)
                    if m and (int(m.group(2)) + int(m.group(3)) > 32 or
                              int(m.group(3)) < 1):
                        STATS["expected-reject:llvm-lax-" + m.group(1)] += 1
                    elif NOT_ALLEGREX.search(r):
                        STATS["expected-reject:" + r.split()[0]] += 1
                    else:
                        FAILS.append(("mine-rejects", w, r))
                    continue
                a = canon(llvm_norm(r))
                b = canon(my_norm(mine.text))
                if a == b:
                    STATS["match:" + mine.kind] += 1
                    STATS["match-mn:" + mine.mnemonic] += 1
                else:
                    FAILS.append(("mismatch", w, r, mine.text))
        STATS["total-words"] = total
        self.assertEqual(FAILS[:25], [])

    def test_directed(self):
        rng = random.Random(99)
        words = [0x40, 0xC0, 0x42000018, 0, 0x0000000F]
        for rt in (8, 9, 10, 11, 12, 14, 0x1F):
            for _ in range(60):
                words.append((1 << 26) | (rng.randrange(32) << 21) | (rt << 16)
                             | rng.getrandbits(16))
        for rt in range(32):
            words.append(0x41606000 | (rt << 16))          # di
            words.append(0x41606020 | (rt << 16))          # ei
        ref = L.llvm_disasm(words)
        for w, r in zip(words, ref):
            self.assertIsNotNone(r, hex(w))
            self.assertEqual(canon(llvm_norm(r)), my_norm(A.decode(w, 0).text), hex(w))
            STATS["directed:" + A.decode(w, 0).mnemonic] += 1

    def test_allegrex_remapped_to_mips32(self):
        """Allegrex-layout clz/clo/madd/... re-encoded in the MIPS32 layout
        must disassemble to the same text in LLVM."""
        rng = random.Random(7)
        words, remapped = [], []
        for _ in range(1500):
            rs, rt, rd = (rng.randrange(32) for _ in range(3))
            fn = rng.choice([0x16, 0x17, 0x1C, 0x1D, 0x2E, 0x2F])
            if fn in (0x16, 0x17):
                w = (rs << 21) | (rd << 11) | fn
                # MIPS32 SPECIAL2 clz/clo: rs, rt=rd, rd
                m = (0x1C << 26) | (rs << 21) | (rd << 16) | (rd << 11) | \
                    (0x20 if fn == 0x16 else 0x21)
            else:
                w = (rs << 21) | (rt << 16) | fn
                m = (0x1C << 26) | (rs << 21) | (rt << 16) | \
                    {0x1C: 0, 0x1D: 1, 0x2E: 4, 0x2F: 5}[fn]
            words.append(w)
            remapped.append(m)
        ref = L.llvm_disasm(remapped)
        n = 0
        for w, r in zip(words, ref):
            mine = A.decode(w, 0)
            self.assertIsNotNone(r)
            a = llvm_norm(r)
            a = re.sub(r"^(clz|clo) (\$\d+), (\$\d+)$", r"\1 \2, \3", a)
            self.assertEqual(norm(mine.text), a, hex(w))
            n += 1
            STATS["remap:" + mine.mnemonic] += 1

    def test_asm_roundtrip(self):
        """Assemble text with llvm-mc, decode, compare with the source."""
        rng = random.Random(11)
        r3 = ["addu", "add", "subu", "sub", "and", "or", "xor", "nor", "slt",
              "sltu", "movz", "movn", "sllv", "srlv", "srav"]
        lines = []
        for _ in range(800):
            a, b, c = ("$%d" % rng.randrange(1, 32) for _ in range(3))
            m = rng.choice(r3)
            if m in ("sllv", "srlv", "srav"):
                lines.append("%s %s, %s, %s" % (m, a, b, c))
            else:
                lines.append("%s %s, %s, %s" % (m, a, b, c))
        for _ in range(600):
            a, b = ("$%d" % rng.randrange(1, 32) for _ in range(2))
            m = rng.choice(["addiu", "slti", "sltiu"])
            lines.append("%s %s, %s, %d" % (m, a, b, rng.randrange(-32768, 32768)))
            m = rng.choice(["andi", "ori", "xori"])
            lines.append("%s %s, %s, %d" % (m, a, b, rng.randrange(0, 65536)))
            m = rng.choice(["lb", "lh", "lw", "lbu", "lhu", "sb", "sh", "sw",
                            "lwl", "lwr", "swl", "swr"])
            lines.append("%s %s, %d(%s)" % (m, a, rng.randrange(-32768, 32768), b))
            m = rng.choice(["sll", "srl", "sra", "rotr"])
            lines.append("%s %s, %s, %d" % (m, a, b, rng.randrange(32)))
            lines.append("ext %s, %s, %d, %d" % (a, b, 5, 7))
            lines.append("seb %s, %s" % (a, b))
            lines.append("seh %s, %s" % (a, b))
            lines.append("wsbh %s, %s" % (a, b))
            lines.append("mult %s, %s" % (a, b))
        words = L.llvm_asm(lines)
        ok = 0
        for line, w in zip(lines, words):
            mine = A.decode(w, 0)
            src = norm(line)
            if src.startswith("div $0, "):
                src = "div " + src[8:]
            if src.startswith("div"):
                continue
            self.assertEqual(my_norm(mine.text), src, (line, hex(w)))
            ok += 1
        STATS["asm-roundtrip"] = ok
        self.assertGreater(ok, 2000)


class Semantics(unittest.TestCase):
    def test_branch_targets(self):
        pc = 0x08804000
        for off in (-3, -1, 0, 1, 2, 100, 0x7FFF, -0x8000):
            w = (4 << 26) | (1 << 21) | (2 << 16) | (off & 0xFFFF)
            i = A.decode(w, pc)
            self.assertEqual(i.target, (pc + 4 + off * 4) & 0xFFFFFFFF)
            self.assertTrue(i.delay_slot)
            self.assertFalse(i.likely)
            self.assertEqual(i.fallthrough, pc + 8)
            self.assertEqual(i.reads, frozenset({"r1", "r2"}))
        i = A.decode((0x14 << 26) | 1, pc)
        self.assertTrue(i.likely and i.delay_slot)
        self.assertEqual(i.target, pc + 8)
        STATS["semantics-branch"] += 10

    def test_jumps(self):
        pc = 0x08804000
        i = A.decode((3 << 26) | 0x123456, pc)
        self.assertEqual(i.target, 0x123456 << 2)
        self.assertTrue(i.is_call and i.delay_slot)
        self.assertEqual(i.writes, frozenset({"r31"}))
        # region comes from the delay slot address (pc+4)
        i = A.decode((2 << 26) | 5, 0x0FFFFFFC)
        self.assertEqual(i.target, 0x10000014)
        i = A.decode(0x03E00008, pc)
        self.assertTrue(i.is_return and i.is_indirect and i.delay_slot)
        i = A.decode(0x0040F809, pc)       # jalr $2 (ra implicit)
        self.assertTrue(i.is_call)
        self.assertEqual(i.writes, frozenset({"r31"}))
        self.assertEqual(i.reads, frozenset({"r2"}))
        STATS["semantics-jump"] += 6

    def test_likely_regimm_and_link(self):
        for rt, mn, link, lk in ((0x12, "bltzall", 1, 1), (0x11, "bgezal", 1, 0),
                                 (2, "bltzl", 0, 1), (1, "bgez", 0, 0)):
            i = A.decode((1 << 26) | (4 << 21) | (rt << 16) | 3, 0x100)
            self.assertEqual((i.mnemonic, i.is_call, i.likely), (mn, bool(link), bool(lk)))
            self.assertEqual(i.target, 0x100 + 4 + 12)
        STATS["semantics-regimm"] += 4

    def test_r0_never_in_sets(self):
        rng = random.Random(3)
        for _ in range(20000):
            i = A.decode(rng.getrandbits(32), 0)
            self.assertNotIn("r0", i.reads | i.writes)
        STATS["semantics-r0"] += 20000

    def test_nop_syscall(self):
        self.assertEqual(A.decode(0, 0).kind, "nop")
        i = A.decode((0x1234 << 6) | 0x0C, 0)
        self.assertEqual((i.kind, i.imm), ("syscall", 0x1234))


class AllegrexVectors(unittest.TestCase):
    """Hand vectors for Allegrex-only opcodes (no LLVM oracle)."""
    V = [
        (0x70000000, "halt"),
        (0x7000002 | 0x24 << 0 & 0, None),
    ]

    def test_vectors(self):
        T = [
            ((0x08 << 21) | (9 << 11) | 0x2C | (10 << 16), "max $9, $8, $10"),
            ((0x08 << 21) | (9 << 11) | 0x2D | (10 << 16), "min $9, $8, $10"),
            ((0x1F << 26) | (5 << 16) | (6 << 11) | (3 << 6) | 0x20, "wsbw $6, $5"),
            ((0x1F << 26) | (5 << 16) | (6 << 11) | (0x14 << 6) | 0x20, "bitrev $6, $5"),
            ((1 << 21) | (5 << 16) | (6 << 11) | 2, "rotr $6, $5, 0"),
            ((5 << 21) | (6 << 16) | (7 << 11) | (1 << 6) | 6, "rotrv $7, $6, $5"),
            (0x70000000, "halt"),
            ((0x1C << 26) | (4 << 16) | (6 << 11) | 0x24, "mfic $4, $6"),
            ((0x1C << 26) | (4 << 16) | (6 << 11) | 0x26, "mtic $4, $6"),
            (0x0000000F, "sync"),
            (0x42000018, "eret"),
        ]
        for w, t in T:
            self.assertEqual(A.decode(w, 0).text, t, hex(w))
        STATS["allegrex-vectors"] += len(T)


class Vfpu(unittest.TestCase):
    def test_vfpu_slots(self):
        # words in VFPU slots that match no table entry stay UNKNOWN-VFPU
        for w in (0xFFFFFFFF, 0x3F << 26 | 0x12345):
            i = A.decode(w, 0)
            self.assertEqual(i.kind, "vfpu")
            self.assertEqual(i.mnemonic, "UNKNOWN-VFPU")
            self.assertEqual(A.decode_vfpu(w)["raw"], w)
        self.assertIsNone(A.decode_vfpu(0x00000000))
        STATS["vfpu-slots"] = len(A.VFPU_SLOTS)


class Census(unittest.TestCase):
    def test_census_synth(self):
        import io
        import census
        buf = io.StringIO()
        n = census.run(census.synth(20000), 0x08800000, 5, None, out=buf)
        self.assertEqual(n, 20000)
        txt = buf.getvalue()
        for sect in ("class counts", "mnemonic histogram", "unknown opcodes",
                     "VFPU histogram"):
            self.assertIn(sect, txt)
        STATS["census-synth-insns"] = n


def tearDownModule():
    print("\n--- allegrex test stats ---")
    for k in sorted(STATS):
        if not k.startswith("match-mn:"):
            print("%-28s %d" % (k, STATS[k]))
    mn = sorted(k[9:] for k in STATS if k.startswith("match-mn:"))
    print("distinct mnemonics diff-verified vs LLVM: %d" % len(mn))
    print(" ".join(mn))
    if FAILS:
        print("FAILS (first 20):")
        for f in FAILS[:20]:
            print(" ", f)


if __name__ == "__main__":
    unittest.main()
