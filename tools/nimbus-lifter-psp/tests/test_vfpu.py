# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import os
import random
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import allegrex as A                       # noqa: E402
from vfpu_table import VFPU_TABLE as T     # noqa: E402


def encode(entry, vals):
    mn, mask, val, fields = entry
    w = val
    for n, hi, lo in fields:
        w |= (vals[n] & ((1 << (hi - lo + 1)) - 1)) << lo
    return w


class Table(unittest.TestCase):
    def test_fields_cover_word(self):
        for mn, mask, val, fields in T:
            cov = mask
            for n, hi, lo in fields:
                m = ((1 << (hi - lo + 1)) - 1) << lo
                self.assertEqual(cov & m, 0, mn + " overlap " + n)
                cov |= m
            self.assertEqual(cov, 0xFFFFFFFF, mn)
            self.assertEqual(val & ~mask, 0, mn)

    def test_unambiguous(self):
        for a in range(len(T)):
            for b in range(a + 1, len(T)):
                m = T[a][1] & T[b][1]
                self.assertNotEqual((T[a][2] ^ T[b][2]) & m, 0,
                                    "%s vs %s" % (T[a][0], T[b][0]))

    def test_roundtrip_fields(self):
        rng = random.Random(7)
        n = 0
        for e in T:
            for _ in range(20):
                vals = {f: rng.getrandbits(hi - lo + 1) for f, hi, lo in e[3]}
                w = encode(e, vals)
                mn, got = A.lookup_vfpu(w)
                self.assertEqual(mn, e[0])
                self.assertEqual(got, vals)
                i = A.decode(w, 0x08804000)
                self.assertEqual(i.mnemonic, e[0])
                self.assertEqual(i.word, w)
                n += 1
        self.assertGreater(n, 5000)


class Regs(unittest.TestCase):
    def test_scalar(self):
        self.assertEqual(A.vreg(0, "v", 1), ("S000", [0], True))
        # bits 6..5 row, 4..2 matrix, 1..0 column
        nm, el, ok = A.vreg((2 << 5) | (3 << 2) | 1, "v", 1)
        self.assertEqual(nm, "S312")
        self.assertEqual(el, [3 * 16 + 1 * 4 + 2])

    def test_vectors(self):
        self.assertEqual(A.vreg(0, "v", 4), ("C000", [0, 1, 2, 3], True))
        self.assertEqual(A.vreg(0x20, "v", 4)[0], "R000")
        self.assertEqual(A.vreg(0x20, "v", 4)[1], [0, 4, 8, 12])
        self.assertEqual(A.vreg(1, "v", 4)[0], "C010")
        self.assertEqual(A.vreg(0x40, "v", 2), ("C002", [2, 3], True))
        self.assertEqual(A.vreg(0x40, "v", 3), ("C001", [1, 2, 3], True))
        self.assertFalse(A.vreg(0x40, "v", 4)[2])   # quad needs start 0
        self.assertEqual(A.vreg(0x61, "v", 2)[0], "R021")

    def test_matrices(self):
        nm, el, ok = A.vreg(4 << 2, "m", 4)
        self.assertEqual((nm, ok), ("M400", True))
        self.assertEqual(el, [64 + i for i in range(16)])
        self.assertEqual(A.vreg(0x20, "m", 4)[0], "E000")
        self.assertTrue(A.vreg(2, "m", 2)[2])
        self.assertFalse(A.vreg(1, "m", 2)[2])     # 2x2 needs even column
        self.assertFalse(A.vreg(2, "m", 3)[2])     # 3x3 needs column 0/1
        self.assertFalse(A.vreg(1, "m", 4)[2])


class Real(unittest.TestCase):
    """Words observed in the real binary (32-bit words only)."""

    def test_forms(self):
        V = [
            (0xD8A10000, "lv.q C010, 0($5)"),
            (0x66008184, "vhdp.q S100, C010, C000"),
            (0xE8C4FFF0, "sv.s S100, -16($6)"),
            (0xF8A00002, "sv.q C000, 0($5), wb"),
            (0xF8A10012, "sv.q C010, 16($5), wb"),
            (0xDE00083F, "vpfxd 0x83f"),
            (0xFFFF0000, "vnop"),
        ]
        for w, t in V:
            i = A.decode(w, 0x08804000)
            self.assertEqual(i.text, t, hex(w))
            self.assertEqual(i.kind, "vfpu")

    def test_mem_attrs(self):
        i = A.decode(0xD8A10000, 0)
        self.assertTrue(i.is_load)
        self.assertEqual(i.mem_size, 16)
        self.assertEqual(i.rs, 5)
        self.assertIn("r5", i.reads)
        i = A.decode(0xF8A10012, 0)
        self.assertTrue(i.is_store)
        self.assertEqual(i.extra["vfpu"]["wb"], 1)

    def test_prefix(self):
        p = A.decode(0xDE00083F, 0).extra["vfpu"]["prefix"]
        self.assertEqual(p["sat"], [3, 3, 3, 0])
        self.assertEqual(p["mask"], [0, 0, 0, 1])
        p = A.decode(0xDC002020, 0).extra["vfpu"]["prefix"]
        self.assertEqual(p["cst"], [0, 1, 0, 0])
        self.assertEqual(p["swz"], [0, 0, 2, 0])
        self.assertEqual(p["spare"], 0)

    def test_branch(self):
        w = 0x49000000 | 0x0004          # bvf 0, pc+4+16
        i = A.decode(w, 0x1000)
        self.assertEqual((i.mnemonic, i.kind, i.target), ("bvf", "branch", 0x1014))
        self.assertTrue(i.delay_slot and not i.likely)
        j = A.decode(0x49000000 | 0x0004 | (3 << 16) | (2 << 16), 0x1000)
        self.assertEqual(j.mnemonic, "bvtl")
        self.assertTrue(j.likely)

    def test_ctrl(self):
        i = A.decode(0x48600000 | (12 << 16) | 4, 0)
        self.assertEqual((i.mnemonic, i.extra["vfpu"]["ccreg"]), ("mfvc", 4))
        i = A.decode(0x48E00000 | (4 << 16) | 131, 0)
        self.assertEqual(i.mnemonic, "mtvc")
        self.assertIn("vc131", i.writes)

    def test_rw_sets(self):
        i = A.decode(0x66008184, 0)       # vhdp.q S100,C010,C000
        self.assertEqual(i.mnemonic, "vhdp.q")
        self.assertEqual(i.writes - {"pfxs", "pfxt", "pfxd"}, {"v16"})


if __name__ == "__main__":
    unittest.main()
