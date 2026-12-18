# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import struct
import unittest
from recomp.frontend.discover import discover
from recomp.frontend.dol import Image,Section
from recomp.frontend.ranges import FunctionRange


def mtspr(rs,spr):
    encoded=((spr&31)<<5)|(spr>>5)
    return (31<<26)|(rs<<21)|(encoded<<11)|(467<<1)


def lwzx(rd,ra,rb):
    return (31<<26)|(rd<<21)|(ra<<16)|(rb<<11)|(23<<1)


def immediate(primary,d,a,value):
    return (primary<<26)|(d<<21)|(a<<16)|(value&65535)


def extended(xo,d,a,b=0):
    return (31<<26)|(d<<21)|(a<<16)|(b<<11)|(xo<<1)


class DiscoveryTests(unittest.TestCase):
    def pointer_evidence(self,words,start=0x80050000):
        target=start+64
        words=[*words,*([0]*(16-len(words))),0x38600001,0x4E800020]
        code=struct.pack('>'+str(len(words))+'I',*words)
        found=discover(Image((Section(0,start,code,True),),start),60)
        return found.evidence.get(target,{}).get('reasons',[])

    def switch_evidence(self,words,table=0x80040000):
        start=0x80032000;target=start+4*len(words)
        words=[*words,0x38600001,0x4E800020,0x38600002,0x4E800020]
        code=struct.pack('>'+str(len(words))+'I',*words)
        data=struct.pack('>2I',target,target+8)
        image=Image((Section(0,start,code,True),Section(7,table,data,False)),start)
        found=discover(image,60)
        return found.evidence.get(target,{}).get('reasons',[])

    def test_logical_immediates_use_rs_source_and_ra_destination(self):
        for words in (
            [immediate(15,3,0,0x8005),immediate(24,3,4,64)],
            [immediate(14,3,0,64),immediate(25,3,4,0x8005)],
            [immediate(15,3,0,0x8005),immediate(24,3,4,0),immediate(24,4,5,64)],
        ):
            with self.subTest(words=words):
                self.assertIn('code_pointer',self.pointer_evidence(words))

    def test_logical_write_preserves_distinct_source_fact(self):
        words=[immediate(15,3,0,0x8005),extended(316,3,4,5),immediate(24,3,6,64)]
        self.assertIn('code_pointer',self.pointer_evidence(words))

    def test_constant_computation_reads_aliased_source_before_clobbering(self):
        for finish in (immediate(14,3,3,64),immediate(24,3,3,64)):
            with self.subTest(finish=hex(finish)):
                self.assertIn('code_pointer',self.pointer_evidence([
                    immediate(15,3,0,0x8005),finish]))

    def test_logical_shift_rotate_and_update_writes_clobber_destination(self):
        clobbers=[immediate(26,4,3,1),extended(316,4,3,5),extended(24,4,3,5),
                  *((primary<<26)|(4<<21)|(3<<16)|(1<<11)|(31<<1)
                    for primary in (20,21,23)),
                  immediate(37,4,3,4),extended(183,4,3,5),
                  immediate(33,4,3,4),extended(55,4,3,5),
                  immediate(53,4,3,4),extended(567,4,3,5),
                  immediate(57,4,3,4),immediate(61,4,3,4),
                  (4<<26)|(4<<21)|(3<<16)|(5<<11)|(38<<1)]
        for clobber in clobbers:
            with self.subTest(clobber=hex(clobber)):
                words=[immediate(15,3,0,0x8005),clobber,immediate(24,3,5,64)]
                self.assertNotIn('code_pointer',self.pointer_evidence(words))

    def test_multiword_and_string_loads_clobber_all_written_registers(self):
        for clobber in (immediate(46,2,6,0),extended(597,2,6,8),
                        extended(597,31,6,20),extended(597,31,6,0),extended(533,2,6,7)):
            with self.subTest(clobber=hex(clobber)):
                words=[immediate(15,3,0,0x8005),clobber,immediate(24,3,5,64)]
                self.assertNotIn('code_pointer',self.pointer_evidence(words))

    def test_multiword_string_and_float_operations_preserve_unwritten_gprs(self):
        for operation in (immediate(46,4,6,0),extended(597,2,6,4),
                          extended(597,31,6,12),extended(725,3,6,8),
                          immediate(36,3,6,0),immediate(48,3,6,0)):
            with self.subTest(operation=hex(operation)):
                words=[immediate(15,3,0,0x8005),operation,immediate(24,3,5,64)]
                self.assertIn('code_pointer',self.pointer_evidence(words))

    def test_embedded_and_unknown_words_discard_constant_facts(self):
        for word in (0,1,0x04000000):
            with self.subTest(word=hex(word)):
                words=[immediate(15,3,0,0x8005),word,immediate(24,3,4,64)]
                self.assertNotIn('code_pointer',self.pointer_evidence(words))

    def test_direct_branch_join_discards_linear_predecessor_constant(self):
        words=[0x41820008,immediate(15,3,0,0x8005),immediate(24,3,4,64)]
        self.assertNotIn('code_pointer',self.pointer_evidence(words))

    def test_zero_base_addi_ignores_r0_and_tracks_absolute_immediate(self):
        words=[immediate(15,0,0,0x8005),immediate(14,3,0,64)]
        self.assertNotIn('code_pointer',self.pointer_evidence(words))
        self.assertIn('code_pointer',self.pointer_evidence([immediate(14,3,0,0x1040)],0x1000))

    def test_update_base_zero_clobbers_actual_r0(self):
        words=[immediate(15,0,0,0x8005),immediate(37,4,0,4),immediate(24,0,3,64)]
        self.assertNotIn('code_pointer',self.pointer_evidence(words))

    def test_zero_base_loads_ignore_tracked_r0(self):
        for load in (immediate(32,4,0,0),lwzx(4,0,5)):
            with self.subTest(load=hex(load)):
                words=[immediate(15,0,0,0x8004),load,mtspr(4,9),0x4E800420]
                self.assertIn('data_pointer',self.switch_evidence(words))

    def test_table_load_reads_aliased_base_before_clobbering(self):
        for load in (immediate(32,3,3,0),lwzx(3,3,5)):
            with self.subTest(load=hex(load)):
                words=[immediate(15,3,0,0x8004),load,mtspr(3,9),0x4E800420]
                self.assertNotIn('data_pointer',self.switch_evidence(words))

    def test_update_load_alias_does_not_retain_loaded_table_fact(self):
        words=[immediate(15,3,0,0x8004),extended(55,3,3,5),mtspr(3,9),0x4E800420]
        self.assertIn('data_pointer',self.switch_evidence(words))

    def test_overwriting_ctr_discards_pending_table_fact(self):
        words=[immediate(15,3,0,0x8004),lwzx(4,3,5),mtspr(4,9),
               mtspr(6,9),0x4E800420]
        self.assertIn('data_pointer',self.switch_evidence(words))

    def test_linked_indirect_call_does_not_consume_callback_table_seeds(self):
        words=[immediate(15,3,0,0x8004),lwzx(4,3,5),mtspr(4,9),
               0x4E800421,0x4E800020]
        self.assertIn('data_pointer',self.switch_evidence(words))

    def test_unlinked_indirect_table_outside_strong_function_interval_is_not_local(self):
        start=0x80032000;table=0x80040000
        # The direct call establishes a separate function at +24. A later
        # indirect tail call uses its table, not a switch inside the caller.
        words=[0x48000019,immediate(15,3,0,0x8004),lwzx(4,3,5),mtspr(4,9),
               0x4E800420,0x4E800020,0x38600001,0x4E800020,0x38600002,0x4E800020]
        image=Image((Section(0,start,struct.pack('>10I',*words),True),
                     Section(7,table,struct.pack('>2I',start+24,start+32),False)),start)
        found=discover(image,60)
        for target in (start+24,start+32):
            self.assertIn('data_pointer',found.evidence[target]['reasons'])

    def test_clean_pointer_entry_looks_through_nop_padding_after_return(self):
        words=[immediate(15,3,0,0x8005),immediate(24,3,4,64),
               *([0]*12),0x4E800020,0x60000000]
        self.assertIn('code_pointer',self.pointer_evidence(words))

    def test_nop_after_ordinary_instruction_is_not_a_clean_pointer_entry(self):
        words=[immediate(15,3,0,0x8005),immediate(24,3,4,64),
               *([0]*12),0x38600001,0x60000000]
        self.assertNotIn('code_pointer',self.pointer_evidence(words))

    def test_overwriting_loaded_table_register_discards_table_fact(self):
        for clobber in (immediate(15,4,0,0),immediate(14,4,0,0),
                        immediate(24,3,4,0),extended(316,6,4,7),
                        immediate(46,2,6,0),extended(597,2,6,12)):
            with self.subTest(clobber=hex(clobber)):
                words=[immediate(15,3,0,0x8004),lwzx(4,3,5),clobber,
                       mtspr(4,9),0x4E800420]
                self.assertIn('data_pointer',self.switch_evidence(words))

    def test_seeds_and_complete_tiling(self):
        start=0x80010000
        # call +24; return; padding; address construction +32; return; two leaves
        words=[0x48000019,0x4E800020,0,0x3C608001,0x38630020,0x4E800020,
               0x38600001,0x4E800020,0x38600002,0x4E800020]
        image=Image((Section(0,start,struct.pack('>10I',*words),True),
                     Section(7,0x80020000,(start+32).to_bytes(4,'big'),False)),start)
        found=discover(image)
        self.assertEqual(sum(r.end-r.start for r in found.ranges),40)
        self.assertEqual(found.ranges[0].start,start)
        self.assertEqual(found.ranges[-1].end,start+40)
        self.assertEqual([r.start for r in found.ranges],
                         [start,start+12,start+24,start+32])
        self.assertIn('linked_branch',found.evidence[start+24]['reasons'])
        self.assertIn('code_pointer',found.evidence[start+32]['reasons'])
        self.assertIn('data_pointer',found.evidence[start+32]['reasons'])
        truth=[FunctionRange(start,start+24),FunctionRange(start+24,start+32),FunctionRange(start+32,start+40)]
        self.assertEqual(found.report(truth)['truth']['recall'],1)
        high=discover(image,90)
        self.assertEqual([r.start for r in high.ranges],[start,start+24])

    def test_reachable_conditional_arm_prevents_false_after_return_split(self):
        start=0x80030000
        # The branch reaches the later block after an early return. The second
        # return belongs to the same function; only the following body is new.
        words=[0x4182000C,0x4E800020,0x38600000,0x38600001,
               0x4E800020,0x38600002,0x4E800020]
        image=Image((Section(0,start,struct.pack('>7I',*words),True),),start)
        found=discover(image)
        self.assertEqual([r.start for r in found.ranges],[start,start+20])
        self.assertNotIn('after_terminator',found.evidence[start+8]['reasons']
                         if start+8 in found.evidence else [])
        self.assertIn('after_terminator',found.evidence[start+20]['reasons'])

    def test_internal_unconditional_branch_target_stays_inside_function(self):
        start=0x80031000
        # b +8 jumps around one instruction to a local return block. The next
        # function begins after that reachable block.
        words=[0x48000008,0x38600000,0x38600001,0x4E800020,
               0x38600002,0x4E800020]
        image=Image((Section(0,start,struct.pack('>6I',*words),True),),start)
        found=discover(image)
        self.assertEqual([r.start for r in found.ranges],[start,start+16])

    def test_after_terminator_skips_nop_padding_to_a_return_only_function(self):
        start=0x80031000
        words=[0x4C000064,0x60000000,0x4E800020,0x38600001,0x4E800020]
        image=Image((Section(0,start,struct.pack('>5I',*words),True),),start)
        found=discover(image)
        self.assertEqual([r.start for r in found.ranges],[start,start+8,start+12])
        self.assertNotIn(start+4,found.evidence)
        self.assertIn('after_terminator',found.evidence[start+8]['reasons'])

    def test_switch_table_entries_are_not_function_seeds(self):
        start=0x80032000
        table=0x80040000
        words=[0x3C608004,0x38630000,lwzx(4,3,5),mtspr(4,9),0x4E800420,
               0x38600001,0x4E800020,0x38600002,0x4E800020,
               0x38600003,0x4E800020]
        code=struct.pack('>'+str(len(words))+'I',*words)
        data=struct.pack('>2I',start+20,start+28)
        image=Image((Section(0,start,code,True),Section(7,table,data,False)),start)
        found=discover(image)
        starts=[r.start for r in found.ranges]
        self.assertIn(start,starts)
        self.assertIn(start+36,starts)
        self.assertNotIn(start+20,starts)
        self.assertNotIn(start+28,starts)
        self.assertIn('after_terminator',found.evidence[start+36]['reasons'])
