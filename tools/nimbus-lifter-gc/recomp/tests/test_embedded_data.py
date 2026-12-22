# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import contextlib
import io
import unittest
from recomp.backend import chain_print
from recomp.frontend import dol
from recomp.frontend.decode import decode
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from test_frontend import image_bytes

LI,BLR,CONSTANT=0x38600001,0x4E800020,0xFFFFAE40   # a read-only halfword pair, not an instruction


class EmbeddedDataTests(unittest.TestCase):
    def image(self,*words):
        image=dol.load(image_bytes(words))
        return image,FunctionRange(image.entry,image.entry+4*len(words))
    def test_the_constant_is_not_an_instruction(self):
        ins=decode(CONSTANT,0)
        self.assertEqual(ins.name,'unknown');self.assertFalse(ins.embedded)
    def test_unreached_constant_is_data_that_traps(self):
        image,region=self.image(LI,BLR,CONSTANT)
        self.assertEqual(chain_print.check_entries(image,(region,)),2)
        text=chain_print.emit(build(image,region,native_system=True,unknown_is_data=True))
        body=text.split(f'label_{image.entry+8:08X}:')[1]
        self.assertIn('0xFFFFAE40',body);self.assertIn('__builtin_trap();',body)
        self.assertEqual(text.count('__builtin_trap();'),1)
    def test_reached_constant_still_fails_the_lift(self):
        image,region=self.image(LI,CONSTANT,BLR)
        with self.assertRaisesRegex(ValueError,'unknown PowerPC opcode at 80001004'):
            chain_print.check_entries(image,(region,))
    def test_reached_zero_word_is_a_halt(self):
        image,region=self.image(LI,0,BLR)
        with contextlib.redirect_stderr(io.StringIO()) as log:
            self.assertEqual(chain_print.check_entries(image,(region,)),2)   # the walk ends at the zero word
        self.assertIn('80001004',log.getvalue())
        text=chain_print.emit(build(image,region,native_system=True,unknown_is_data=True))
        self.assertIn('__builtin_trap();',text.split('label_80001004:')[1].split('label_80001008:')[0])
        with contextlib.redirect_stderr(io.StringIO()) as listed:          # listing it changes nothing but the note
            self.assertEqual(chain_print.check_entries(image,(region,),['80001004:00000000']),2)
        self.assertEqual(listed.getvalue(),'')
        with self.assertRaisesRegex(ValueError,'holds 00000000'):
            chain_print.check_entries(image,(region,),['80001004:FFFFAE40'])
    def test_reached_word_without_an_opcode_is_a_halt(self):
        for word in (2,0x16000000,0xF8000001):                              # opcode 0 as an assertion, 5, and a 64-bit store
            image,region=self.image(LI,word,BLR)
            with contextlib.redirect_stderr(io.StringIO()) as log:
                self.assertEqual(chain_print.check_entries(image,(region,)),2)
            self.assertIn(f'80001004:{word:08X}',log.getvalue())
            text=chain_print.emit(build(image,region,native_system=True,unknown_is_data=True))
            self.assertIn('__builtin_trap();',text.split('label_80001004:')[1].split('label_80001008:')[0])
    def test_other_callers_keep_the_refusal(self):
        image,region=self.image(LI,BLR,CONSTANT)
        with self.assertRaisesRegex(ValueError,'unsupported PowerPC instruction'):
            chain_print.emit(build(image,region,native_system=True))


if __name__=='__main__':unittest.main()
