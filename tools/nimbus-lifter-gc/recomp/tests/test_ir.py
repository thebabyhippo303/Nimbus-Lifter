# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import unittest
from recomp.frontend import dol
from recomp.frontend.decode import TABLE,decode
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from recomp.ir.verify import verify
from recomp.ir.cfg import analyse
from recomp.backend.cprint import emit
from test_frontend import image_bytes


class IRTests(unittest.TestCase):
    def test_every_opcode_lowers(self):
        for row in TABLE:
            for mode in (0,1,1024,1025):
                word=row.bits | (mode & (1 if row.record else 0)) | (mode & (1024 if row.overflow else 0))
                with self.subTest(name=row.name,mode=mode):
                    image=dol.load(image_bytes((word,0x4E800020)))
                    fn=build(image,FunctionRange(image.entry,image.entry+8))
                    verify(fn)
                    text,_=emit(fn,'test')
                    self.assertIn('func_80001000',text)
    def test_cfg_block_charges(self):
        # addi; conditional back-edge; blr. The loop head costs two cycles.
        instructions=[decode(w,0x80001000+4*i) for i,w in enumerate((0x38630001,0x4200FFFC,0x4E800020))]
        costs,returns,loops,transparent=analyse(instructions)
        self.assertEqual(costs,{0x80001000:2,0x80001008:1})
        self.assertEqual(returns,())
        self.assertEqual(loops,frozenset((0x80001004,)))
        self.assertEqual(transparent,frozenset((0x80001000,0x80001004)))
    def test_timebase_prevents_direct_loop(self):
        instructions=[decode(w,0x80001000+4*i) for i,w in enumerate((0x7C6C42E6,0x4200FFFC,0x4E800020))]
        self.assertEqual(analyse(instructions)[2],frozenset())


if __name__=='__main__':unittest.main()
