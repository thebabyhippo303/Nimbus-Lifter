# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import struct
import unittest
from recomp.backend.cprint import emit
from recomp.frontend.dol import Image, Section
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from recomp.ir.effects import runtime_table
from recomp.passes.schle import HookPolicy, ScHleBlocked, schle, sites


def lifted(words):
    base=0x80001000
    image=Image((Section(0,base,struct.pack('>'+str(len(words))+'I',*words),True),),base)
    return build(image,FunctionRange(base,base+4*len(words)))


class ScHleTests(unittest.TestCase):
    def test_canonical_pair_and_tail_are_discovered(self):
        pair=lifted([0x44000002,0x4E800020])
        self.assertEqual([(s.address,s.resume) for s in sites(pair)],[(0x80001000,0x80001004)])
        tail=lifted([0x60000000,0x44000002,0x4E800020])
        self.assertFalse(sites(tail))

    def test_only_canonical_unconditional_unlinked_return(self):
        for words in ([0x44000002,0x4E800021], [0x44000002,0x4D820020],
                      [0x44000002,0x60000000,0x4E800020], [0x44000002],
                      [0x4C000064,0x4E800020]):
            with self.subTest(words=words):self.assertFalse(sites(lifted(words)))

    def test_disabled_output_and_exception_path_are_unchanged(self):
        fn=lifted([0x44000002,0x4E800020]);before=emit(fn,'fixed')[0]
        after=schle(fn,runtime_table())
        self.assertIs(after,fn);self.assertEqual(emit(after,'fixed')[0],before)
        self.assertIn('nimbus_ppc_system_call_exception',before)
        self.assertNotIn('sagas_sc_hle',before)

    def test_unqualified_and_bool_only_activation_fail_closed(self):
        fn=lifted([0x44000002,0x4E800020])
        with self.assertRaisesRegex(ScHleBlocked,'qualified H6'):
            schle(fn,runtime_table(),policy=HookPolicy(requested=True))
        with self.assertRaisesRegex(ScHleBlocked,'No owner-qualified'):
            schle(fn,runtime_table(),policy=HookPolicy(requested=True,registry_qualified=True,abi='bool-only'))
        with self.assertRaisesRegex(ScHleBlocked,'No owner-qualified'):
            schle(fn,runtime_table(),policy=HookPolicy(True,True,abi='invented-completion-token'))

    def test_qualified_tristate_shape_preserves_original_fallback_and_charges(self):
        fn=lifted([0x44000002,0x4E800020]);effects=runtime_table(sc_hle=True)
        result=schle(fn,effects,policy=HookPolicy(True,True))
        self.assertEqual(result.instructions[0].nodes[1].args[1],tuple(fn.instructions[0].nodes))
        self.assertEqual([r.cost for r in result.instructions],[r.cost for r in fn.instructions])
        self.assertEqual(result.instructions[1],fn.instructions[1])
        text=emit(result,'fixed')[0]
        self.assertIn('nimbus_sc_hle_try(cpu, 0x80001000u)',text)
        self.assertIn('!= (1)',text)
        self.assertIn('nimbus_ppc_system_call_exception',text)
        self.assertEqual(len(fn.instructions[0].nodes),2)

    def test_no_site_does_not_request_host_authority(self):
        fn=lifted([0x60000000,0x4E800020])
        self.assertIs(schle(fn,runtime_table(),policy=HookPolicy(True,True)),fn)


if __name__=='__main__':unittest.main()
