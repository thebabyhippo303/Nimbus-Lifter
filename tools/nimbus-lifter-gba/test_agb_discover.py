#!/usr/bin/env python3
import struct, unittest, tempfile, pathlib, subprocess, sys, json
from agb_discover import discover, BASE
class DiscoveryTests(unittest.TestCase):
 def test_arm_branch_literal_bx_thumb_call(self):
  rom=bytearray(128)
  # reset B +0x10; LDR r0,[pc,#0]; BX r0; literal Thumb entry
  struct.pack_into('<IIII',rom,0,0xea000002,0,0,0)
  struct.pack_into('<III',rom,16,0xe59f0000,0xe12fff10,BASE+33)
  # Thumb BL target +0x40, BX lr; target BX lr. BL is TWO records.
  struct.pack_into('<HHH',rom,32,0xf000,0xf80e,0x4770)
  struct.pack_into('<H',rom,64,0x4770)
  r,a=discover(bytes(rom),pointer_scan=False)
  for pair in ((BASE,0),(BASE+16,0),(BASE+20,0),(BASE+32,1),(BASE+34,1),(BASE+36,1),(BASE+64,1)):
   self.assertIn(pair,r)
  self.assertNotIn((BASE+24,0),r) # literal is data, not fallthrough
  self.assertTrue(a['unresolved_indirect'])
 def test_pointer_table(self):
  rom=bytearray(64);struct.pack_into('<I',rom,0,0xe12fff1e)
  struct.pack_into('<II',rom,8,BASE+33,BASE+41)
  struct.pack_into('<H',rom,32,0x4770);struct.pack_into('<H',rom,40,0x4770)
  r,a=discover(bytes(rom));self.assertIn((BASE+32,1),r);self.assertIn((BASE+40,1),r)
  self.assertFalse(a['complete'])
 def test_rom_copied_ram_variants(self):
  rom=bytearray(64);struct.pack_into('<I',rom,0,0xe12fff1e)
  struct.pack_into('<HH',rom,32,0x2001,0x4770);struct.pack_into('<HH',rom,40,0x2002,0x4770)
  r,a=discover(bytes(rom),[(0x03000000,1)],False,mappings=[(0x03000000,bytes(rom[32:36]))])
  self.assertEqual(r[(0x03000000,1)],0x2001)
  with tempfile.TemporaryDirectory() as tmp:
   tmp=pathlib.Path(tmp);(tmp/'rom.gba').write_bytes(rom)
   subprocess.run([sys.executable,str(pathlib.Path(__file__).with_name('agb_discover.py')),str(tmp/'rom.gba'),str(tmp/'code.cov'),'--audit',str(tmp/'audit.json'),'--no-pointer-scan','--ram-copy','08000020:03000000:4:1','--ram-copy','08000028:03000000:4:1'],check=True,stdout=subprocess.PIPE)
   code=(tmp/'code.cov').read_text();self.assertIn('03000000 1 00002001',code);self.assertIn('03000000 1 00002002',code)
   audit=json.loads((tmp/'audit.json').read_text());self.assertEqual(len(audit['ram_variants']),2);self.assertFalse(audit['complete'])
 def test_indexed_ldr_clears_stale_literal_before_bx(self):
  rom=bytearray(64)
  # reset B +0x0c (Thumb veneer via BX); Thumb @0x10: ldr r1,[pc,#8] (=BASE+0x20 table); ldr r1,[r1,r0]; bx r1
  struct.pack_into('<IIII',rom,0,0xe59f0000,0xe12fff10,BASE+0x11,0)
  struct.pack_into('<HHHH',rom,0x10,0x4902,0x5809,0x4708,0)
  struct.pack_into('<I',rom,0x1c,BASE+0x20)
  struct.pack_into('<I',rom,0x20,0x03002bdd) # data word (even address BASE+0x20 must NOT be seeded as ARM code)
  r,a=discover(bytes(rom),pointer_scan=False)
  self.assertNotIn((BASE+0x20,0),r)
  self.assertTrue(any(u['address']=='%08x'%(BASE+0x14) for u in a['unresolved_indirect']))
 def test_lz77_image_and_ram_seed_check(self):
  # ASOE78 (Tiny Chao Garden): code the game unpacks (BIOS LZ77) and copies on into IWRAM; a trace entry of another program at the
  # same address must not seed this copy when --ram-seed-check is given.
  code=struct.pack('<HH',0x2001,0x4770)
  lz=bytes([0x10,len(code),0,0,0x00])+code   # header (type 0x10, size), one flag byte of literals
  rom=bytearray(64);struct.pack_into('<I',rom,0,0xe12fff1e);rom[32:32+len(lz)]=lz
  with tempfile.TemporaryDirectory() as tmp:
   tmp=pathlib.Path(tmp);(tmp/'rom.gba').write_bytes(rom)
   (tmp/'trace.txt').write_text('# ADDR T OPCODE COUNT ENTRY\n03000000 0 e12fff1e 1 1\n')
   tool=str(pathlib.Path(__file__).with_name('agb_discover.py'))
   base=[sys.executable,tool,str(tmp/'rom.gba'),str(tmp/'code.cov'),'--audit',str(tmp/'audit.json'),'--no-pointer-scan','--trace',str(tmp/'trace.txt'),'--lz77','08000020:02000000','--ram-copy','02000000:03000000:4:1']
   subprocess.run(base,check=True,stdout=subprocess.PIPE)
   cov=(tmp/'code.cov').read_text();self.assertIn('03000000 1 00002001',cov);self.assertIn('03000000 0 ',cov)   # the ARM trace entry decoded the Thumb bytes
   audit=json.loads((tmp/'audit.json').read_text());self.assertEqual(audit['lz77_images'][0]['length'],4)
   subprocess.run(base+['--ram-seed-check'],check=True,stdout=subprocess.PIPE)
   cov=(tmp/'code.cov').read_text();self.assertIn('03000000 1 00002001',cov);self.assertNotIn('03000000 0 ',cov)
 def test_literal_entries_stored_callbacks(self):
  # B8KE01: object-state callbacks are reached only through a literal the code stores (ldr r0,=cb; str r0,[r1]). With --literal-entries an odd
  # ROM literal on a Thumb push-lr is seeded, and again from the code it finds (round 2); an odd literal on other code is not; without the
  # switch the output is the old one.
  rom=bytearray(0x80)
  struct.pack_into('<III',rom,0,0xe59f0000,0xe12fff10,BASE+0x21)        # reset: ldr r0,=thumb 0x20; bx r0
  struct.pack_into('<HHHH',rom,0x20,0x4802,0x4903,0x6008,0x4770)        # ldr r0,[pc,#8]; ldr r1,[pc,#12]; str r0,[r1]; bx lr
  struct.pack_into('<II',rom,0x2c,BASE+0x41,BASE+0x51)                  # the stored callback; an odd literal on 'movs r0,#1'
  struct.pack_into('<HHH',rom,0x40,0xb500,0x4801,0xbd00);struct.pack_into('<I',rom,0x48,BASE+0x61)   # callback: push {lr}; ldr r0,=cb2; pop {pc}
  struct.pack_into('<HH',rom,0x50,0x2001,0x4770);struct.pack_into('<HH',rom,0x60,0xb500,0xbd00)
  with tempfile.TemporaryDirectory() as tmp:
   tmp=pathlib.Path(tmp);(tmp/'rom.gba').write_bytes(rom);tool=str(pathlib.Path(__file__).with_name('agb_discover.py'))
   base=[sys.executable,tool,str(tmp/'rom.gba'),str(tmp/'code.cov'),'--audit',str(tmp/'audit.json'),'--no-pointer-scan']
   subprocess.run(base,check=True,stdout=subprocess.PIPE);off=(tmp/'code.cov').read_text();off_audit=json.loads((tmp/'audit.json').read_text())
   self.assertNotIn('08000040 1',off);self.assertNotIn('literal_callback_seeds',off_audit)
   subprocess.run(base+['--literal-entries'],check=True,stdout=subprocess.PIPE);on=(tmp/'code.cov').read_text();audit=json.loads((tmp/'audit.json').read_text())
   self.assertIn('08000040 1 0000b500',on);self.assertIn('08000060 1 0000b500',on);self.assertNotIn('08000050 1',on)
   self.assertEqual(audit['literal_callback_seeds'],[{'address':'08000040','literal':'0800002c','round':1},{'address':'08000060','literal':'08000048','round':2}])
   self.assertTrue(any('literal-callback:0800002c' in s['reasons'] for s in audit['seeds']))
 def test_literal_entries_rule_flow_stops_at_refused_instruction(self):
  # Tern's review (radio gba #188): a seed only a rule found must not be able to fail a build. 0x4784 decodes in Capstone ('blxns') but the
  # emitter refuses it; in a literal-callback flow it is not recorded, the flow stops and the stop is in the audit.
  rom=bytearray(0x80)
  struct.pack_into('<III',rom,0,0xe59f0000,0xe12fff10,BASE+0x21)
  struct.pack_into('<HHHH',rom,0x20,0x4802,0x4903,0x6008,0x4770);struct.pack_into('<II',rom,0x2c,BASE+0x41,BASE+0x70)
  struct.pack_into('<HHH',rom,0x40,0xb500,0x4784,0xbd00)
  with tempfile.TemporaryDirectory() as tmp:
   tmp=pathlib.Path(tmp);(tmp/'rom.gba').write_bytes(rom);tool=str(pathlib.Path(__file__).with_name('agb_discover.py'))
   subprocess.run([sys.executable,'-I',tool,str(tmp/'rom.gba'),str(tmp/'code.cov'),'--audit',str(tmp/'audit.json'),'--no-pointer-scan','--literal-entries'],check=True,stdout=subprocess.PIPE)
   cov=(tmp/'code.cov').read_text();audit=json.loads((tmp/'audit.json').read_text())
   self.assertIn('08000040 1 0000b500',cov);self.assertNotIn('08000042 1',cov)
   self.assertEqual(audit['rule_seed_stops'],[{'address':'08000042','thumb':1,'opcode':'4784'}])
 def test_rule_seeds_tables_switches_lr_returns(self):
  # The TriBA recipe (owner gba #197): a compiler switch table, a Thumb function-pointer table and an ARM lr-call return site, each found
  # only with its rule.
  rom=bytearray(0x100)
  struct.pack_into('<IIII',rom,0,0xeb00002e,0xe59f0000,0xe12fff10,BASE+0x21)            # bl 0xc0; ldr r0,=thumb 0x20; bx r0
  struct.pack_into('<8H',rom,0x20,0x2801,0xd900,0x4770,0x0080,0x4902,0x1840,0x6800,0x4687)   # cmp r0,#1; bls; bx lr; lsls; ldr r1,=table; adds; ldr; mov pc,r0
  struct.pack_into('<III',rom,0x34,BASE+0x38,BASE+0x40,BASE+0x44)                         # table base literal; the 2 case targets (even)
  struct.pack_into('<HHHH',rom,0x40,0x2001,0x4770,0x2002,0x4770)
  struct.pack_into('<III',rom,0x80,BASE+0xa1,BASE+0xa9,BASE+0xb1)                         # a table of 3 Thumb function pointers (data)
  struct.pack_into('<HH',rom,0xa0,0xb500,0xbd00);struct.pack_into('<HH',rom,0xa8,0x2003,0x4770);struct.pack_into('<HH',rom,0xb0,0x2004,0x4770)
  struct.pack_into('<IIII',rom,0xc0,0xe1a0e00f,0xe12fff11,0xe3a00005,0xe12fff1e)          # mov lr,pc; bx r1; (return site) mov r0,#5; bx lr
  with tempfile.TemporaryDirectory() as tmp:
   tmp=pathlib.Path(tmp);(tmp/'rom.gba').write_bytes(rom);tool=str(pathlib.Path(__file__).with_name('agb_discover.py'))
   base=[sys.executable,'-I',tool,str(tmp/'rom.gba'),str(tmp/'code.cov'),'--audit',str(tmp/'audit.json'),'--no-pointer-scan']
   subprocess.run(base,check=True,stdout=subprocess.PIPE);off=(tmp/'code.cov').read_text()
   for line in ('08000040 1','08000044 1','080000a0 1','080000a8 1','080000b0 1','080000c8 0'):self.assertNotIn(line,off)
   subprocess.run(base+['--rule-seeds','tables,switches,lr-returns'],check=True,stdout=subprocess.PIPE);on=(tmp/'code.cov').read_text();audit=json.loads((tmp/'audit.json').read_text())
   for line in ('08000040 1 00002001','08000044 1 00002002','080000a0 1 0000b500','080000a8 1 00002003','080000b0 1 00002004','080000c8 0 e3a00005'):self.assertIn(line,on)
   self.assertEqual(audit['rule_seed_counts'],{'lr-returns':1,'switches':2,'tables':3})
   self.assertEqual(audit['switch_sites_without_bound'],[])
 def test_rule_seeds_leaf_callbacks(self):
  # B8KE01 08029cb8: a stored callback that is a leaf (no push), right after the caller's return and literal pool; seeded only with
  # leaf-callbacks. An odd literal into the middle of other code is not.
  rom=bytearray(0x80)
  struct.pack_into('<III',rom,0,0xe59f0000,0xe12fff10,BASE+0x21)
  struct.pack_into('<HHHH',rom,0x20,0x4802,0x4903,0x6008,0x4770);struct.pack_into('<II',rom,0x2c,BASE+0x35,BASE+0x43)   # ldr r0,=leaf; ldr r1,=mid; str; bx lr
  struct.pack_into('<HH',rom,0x34,0x2001,0x4770)                                       # the leaf: movs r0,#1; bx lr (after the pool at 0x2c-0x33)
  struct.pack_into('<HHH',rom,0x40,0x2002,0x2003,0x4770)                               # 0x42 is the middle of a function: not after a return
  with tempfile.TemporaryDirectory() as tmp:
   tmp=pathlib.Path(tmp);(tmp/'rom.gba').write_bytes(rom);tool=str(pathlib.Path(__file__).with_name('agb_discover.py'))
   base=[sys.executable,'-I',tool,str(tmp/'rom.gba'),str(tmp/'code.cov'),'--audit',str(tmp/'audit.json'),'--no-pointer-scan']
   subprocess.run(base+['--rule-seeds','callbacks'],check=True,stdout=subprocess.PIPE);self.assertNotIn('08000034 1',(tmp/'code.cov').read_text())
   subprocess.run(base+['--rule-seeds','callbacks,leaf-callbacks'],check=True,stdout=subprocess.PIPE);on=(tmp/'code.cov').read_text()
   self.assertIn('08000034 1 00002001',on);self.assertNotIn('08000042 1',on)
   self.assertEqual(json.loads((tmp/'audit.json').read_text())['rule_seed_counts'],{'callbacks':0,'leaf-callbacks':1})
 def test_rule_seeds_pointers(self):
  # B8KE01 0811938c: a function pointer in a struct array (not consecutive, not in a literal pool): seeded only with 'pointers'; a word
  # pointing at code that is not a push-lr is not.
  rom=bytearray(0x80)
  struct.pack_into('<I',rom,0,0xe12fff1e)
  struct.pack_into('<IIII',rom,0x40,0x12345678,BASE+0x61,0x00000010,BASE+0x69)            # a record: data, a callback, data, a non-function
  struct.pack_into('<HH',rom,0x60,0xb500,0xbd00);struct.pack_into('<HH',rom,0x68,0x2001,0x4770)
  with tempfile.TemporaryDirectory() as tmp:
   tmp=pathlib.Path(tmp);(tmp/'rom.gba').write_bytes(rom);tool=str(pathlib.Path(__file__).with_name('agb_discover.py'))
   base=[sys.executable,'-I',tool,str(tmp/'rom.gba'),str(tmp/'code.cov'),'--audit',str(tmp/'audit.json'),'--no-pointer-scan']
   subprocess.run(base+['--rule-seeds','tables'],check=True,stdout=subprocess.PIPE);self.assertNotIn('08000060 1',(tmp/'code.cov').read_text())
   subprocess.run(base+['--rule-seeds','pointers'],check=True,stdout=subprocess.PIPE);on=(tmp/'code.cov').read_text()
   self.assertIn('08000060 1 0000b500',on);self.assertNotIn('08000068 1',on)
 def test_rule_seeds_leaf_pointers(self):
  # B8KE01 0811ba10: a leaf (no push) referenced only by a record word; it sits right after another function's return.
  rom=bytearray(0x80)
  struct.pack_into('<I',rom,0,0xe12fff1e)
  struct.pack_into('<II',rom,0x40,0x12345678,BASE+0x63)
  struct.pack_into('<HHH',rom,0x60,0x4770,0x2001,0x4770)                                 # bx lr | leaf: movs r0,#1; bx lr
  with tempfile.TemporaryDirectory() as tmp:
   tmp=pathlib.Path(tmp);(tmp/'rom.gba').write_bytes(rom);tool=str(pathlib.Path(__file__).with_name('agb_discover.py'))
   base=[sys.executable,'-I',tool,str(tmp/'rom.gba'),str(tmp/'code.cov'),'--audit',str(tmp/'audit.json'),'--no-pointer-scan']
   subprocess.run(base+['--rule-seeds','pointers'],check=True,stdout=subprocess.PIPE);self.assertNotIn('08000062 1',(tmp/'code.cov').read_text())
   subprocess.run(base+['--rule-seeds','leaf-pointers'],check=True,stdout=subprocess.PIPE);self.assertIn('08000062 1 00002001',(tmp/'code.cov').read_text())
 def test_rule_seeds_switch_with_bl_default(self):
  # B8KE01 08134eac & B3SE78 08026bae: GCC emits a 4-byte Thumb BL for a far default case between cmp/bls and the table load;
  # walking back 2 bytes at a time must skip the 0xf000..0xffff BL halves instead of stopping before cmp.
  rom=bytearray(0x100)
  struct.pack_into('<III',rom,0,0xe59f0000,0xe12fff10,BASE+0x21)
  struct.pack_into('<9H',rom,0x20,0x2801,0xd901,0xf000,0xf820,0x0080,0x4902,0x1840,0x6800,0x4687)  # cmp r0,#1; bls; bl +0x44; lsls; ldr r1,=tbl; adds; ldr; mov pc,r0
  struct.pack_into('<III',rom,0x34,BASE+0x38,BASE+0x40,BASE+0x44)
  struct.pack_into('<HHHH',rom,0x40,0x2001,0x4770,0x2002,0x4770)
  with tempfile.TemporaryDirectory() as tmp:
   tmp=pathlib.Path(tmp);(tmp/'rom.gba').write_bytes(rom);tool=str(pathlib.Path(__file__).with_name('agb_discover.py'))
   subprocess.run([sys.executable,'-I',tool,str(tmp/'rom.gba'),str(tmp/'code.cov'),'--audit',str(tmp/'audit.json'),'--no-pointer-scan','--rule-seeds','switches'],check=True,stdout=subprocess.PIPE)
   on=(tmp/'code.cov').read_text();audit=json.loads((tmp/'audit.json').read_text())
   self.assertIn('08000040 1 00002001',on);self.assertIn('08000044 1 00002002',on)
   self.assertEqual(audit['rule_seed_counts'],{'switches':2});self.assertEqual(audit['switch_sites_without_bound'],[])
 def test_rule_flow_checks_second_half_of_thumb4(self):
  # A7KE01 08630520: Capstone decodes 0xf1fa 0xdee7 as a 4-byte Thumb-2 instruction; the first half 0xf1fa looks like BL-hi to the
  # emitter while the second half 0xdee7 is an undefined Thumb condition. A rule-only flow must check both halves and stop cleanly.
  rom=bytearray(0x80)
  struct.pack_into('<I',rom,0,0xe12fff1e)
  struct.pack_into('<I',rom,0x40,BASE+0x61)
  struct.pack_into('<HHH',rom,0x60,0xb500,0xf1fa,0xdee7)
  with tempfile.TemporaryDirectory() as tmp:
   tmp=pathlib.Path(tmp);(tmp/'rom.gba').write_bytes(rom);tool=str(pathlib.Path(__file__).with_name('agb_discover.py'))
   subprocess.run([sys.executable,'-I',tool,str(tmp/'rom.gba'),str(tmp/'code.cov'),'--audit',str(tmp/'audit.json'),'--no-pointer-scan','--rule-seeds','pointers'],check=True,stdout=subprocess.PIPE)
   cov=(tmp/'code.cov').read_text();audit=json.loads((tmp/'audit.json').read_text())
   self.assertIn('08000060 1 0000b500',cov);self.assertNotIn('08000064 1',cov)
   self.assertEqual(audit['rule_seed_stops'],[{'address':'08000062','thumb':1,'opcode':'f1fa'}])
if __name__=='__main__':unittest.main()
