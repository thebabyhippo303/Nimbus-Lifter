#!/usr/bin/env python3
"""Compile/run owned C semantics. No reference interpreter is linked."""
import os, pathlib, subprocess, tempfile, unittest
from agb_native_recomp import generate
ROOT=(pathlib.Path(os.environ.get('NIMBUS_SOURCE_ROOT', pathlib.Path(__file__).resolve().parents[3])) / 'runtime')/'nimbus-cpu-agb'
class NativeEmitterTests(unittest.TestCase):
 def test_reject_unsupported_without_output(self):
  text,errors=generate([(0x8000000,0,0xe6000010)])
  self.assertIsNone(text);self.assertEqual(len(errors),1)
 def test_candidate_native_trap_is_explicit(self):
  key=(0x08000000,0,0xe6000010)
  text,errors=generate([key],trap_candidates=[key])
  self.assertIsNotNone(text);self.assertEqual(len(errors),1);self.assertTrue(errors[0]['native_trap'])
  self.assertIn('explicit unclassified candidate trap',text);self.assertIn('return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;',text)
 def test_native_thumb_execution(self):
  # MOV r0,5; MOV r1,3; ADD r0,r0,r1; SUB r0,1;
  # STR r0,[r2]; LDR r3,[r2]; CMP r3,7; BNE fail; SWI 6.
  ops=[0x2005,0x2103,0x1840,0x3801,0x6010,0x6813,0x2b07,0xd100,0xdf06]
  text,errors=generate([(0x8000000+i*2,1,op) for i,op in enumerate(ops)],game_id="AZJE;dev",block_size=2)
  self.assertFalse(errors)
  source='''
#include "nimbus_agb_program.h"
#include <assert.h>
#include <string.h>
#include <stdint.h>
extern NimbusAgbExit nimbus_agb_game_dispatch(NimbusAgbCpu*,const NimbusAgbCpuHost*,uint64_t);
static uint16_t ops[]={OPS};static uint32_t memory;static int boundary_mode,boundary_calls;
static NimbusAgbExit boundary(void*u,NimbusAgbCpu*c,uint64_t*deadline){(void)u;if(boundary_mode==1)*deadline=c->cycles;if(boundary_mode==3 && ++boundary_calls==1)*deadline=c->cycles+2;return boundary_mode==2?NIMBUS_AGB_EXIT_EVENT:NIMBUS_AGB_EXIT_CONTINUE;}
static int read_bus(void*u,NimbusAgbCpu*c,uint32_t at,unsigned w,unsigned f,uint32_t*v){
 (void)u;(void)c;(void)w;(void)f;
 if(at>=0x8000000 && at<0x8000000+sizeof ops){*v=ops[(at-0x8000000)/2];return 1;}
 if(at==0x2000000){*v=memory;return 1;}return 0;}
static int write_bus(void*u,NimbusAgbCpu*c,uint32_t at,unsigned w,unsigned f,uint32_t v){
 (void)u;(void)c;(void)w;(void)f;if(at!=0x2000000)return 0;memory=v;return 1;}
static void idle(void*u,NimbusAgbCpu*c,unsigned clocks){(void)u;c->cycles+=clocks;}
static NimbusAgbExit swi(void*u,NimbusAgbCpu*c,unsigned n){(void)u;(void)c;assert(n==6);return NIMBUS_AGB_EXIT_EVENT;}
int main(void){
 const NimbusAgbProgram* p=nimbus_agb_game_program();
 assert(p->abi_version==NIMBUS_AGB_PROGRAM_ABI && p->struct_size==sizeof *p && !p->qualification_flags && !p->pipeline_development);
 assert(!strcmp(p->game_id,"AZJE;dev") && !p->rom_sha256[0] && p->code_range_count==1 && p->code_ranges[0].length==18 && !p->ram_variant_count);
 NimbusAgbCpu c;nimbus_agb_cpu_reset(&c);c.cpsr=0x3f;c.r[15]=0x8000000;c.r[2]=0x2000000;
 NimbusAgbCpuHost h={0,read_bus,write_bus,idle,swi,0,0};
 assert(nimbus_agb_game_dispatch(&c,&h,100)==NIMBUS_AGB_EXIT_EVENT);
 assert(c.r[0]==7 && c.r[3]==7 && memory==7 && c.r[15]==0x8000012);
 c.r[15]=0x8000080;assert(nimbus_agb_game_dispatch(&c,&h,100)==NIMBUS_AGB_EXIT_MISSING_TRANSLATION);
 c.r[15]=0x8000000;ops[0]^=1;assert(nimbus_agb_game_dispatch(&c,&h,100)==NIMBUS_AGB_EXIT_MISSING_TRANSLATION);
 ops[0]^=1;c.r[15]=0x8000000;c.r[1]=0;boundary_mode=1;h.boundary=boundary;
 assert(nimbus_agb_game_dispatch(&c,&h,100)==NIMBUS_AGB_EXIT_DEADLINE && c.r[15]==0x8000002 && c.r[1]==0);
 c.r[15]=0x8000000;boundary_mode=3;boundary_calls=0;assert(nimbus_agb_game_dispatch(&c,&h,100)==NIMBUS_AGB_EXIT_DEADLINE && c.r[15]==0x8000006 && c.r[0]==8);
 c.r[15]=0x8000000;boundary_mode=2;assert(nimbus_agb_game_dispatch(&c,&h,100)==NIMBUS_AGB_EXIT_EVENT && c.r[15]==0x8000002);
}
'''.replace('OPS',','.join(hex(x) for x in ops))
  with tempfile.TemporaryDirectory() as tmp:
   tmp=pathlib.Path(tmp);(tmp/'generated.c').write_text(text);(tmp/'fixture.c').write_text(source)
   subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I',str(ROOT/'include'),str(tmp/'generated.c'),str(tmp/'fixture.c'),str(ROOT/'src/nimbus_agb_cpu.c'),'-o',str(tmp/'check')],check=True)
   subprocess.run([str(tmp/'check')],check=True)
 def test_arm_flags_unaligned_and_block_transfers(self):
  ops=[0xe3a00005,0xe3a01003,0xe0802001,0xe2523008,0xe0c04001,
       0xe5852000,0xe5956001,0xe1d570d1,0xe1d580b1,0xe1d590f5,
       0xe8aa001f,0xe93a001f,0xef060000]
  text,errors=generate([(0x8000000+i*4,0,op) for i,op in enumerate(ops)])
  self.assertFalse(errors)
  source='''#include "nimbus_agb_cpu.h"
#include <assert.h>
#include <string.h>
extern NimbusAgbExit nimbus_agb_game_dispatch(NimbusAgbCpu*,const NimbusAgbCpuHost*,uint64_t);
static uint32_t ops[]={OPS};static unsigned char mem[256];
static int read_bus(void*u,NimbusAgbCpu*c,uint32_t at,unsigned w,unsigned f,uint32_t*v){
 (void)u;(void)c;(void)f;
 if(at>=0x8000000 && at<0x8000000+sizeof ops){*v=ops[(at-0x8000000)/4];return 1;}
 if(at<0x2000000 || at>0x2000000+sizeof mem-w)return 0;
 assert(!(at&(w-1)));*v=0;for(unsigned i=0;i<w;i++)*v|=(uint32_t)mem[at-0x2000000+i]<<(i*8);return 1;}
static int write_bus(void*u,NimbusAgbCpu*c,uint32_t at,unsigned w,unsigned f,uint32_t v){
 (void)u;(void)c;(void)f;if(at<0x2000000 || at>0x2000000+sizeof mem-w)return 0;
 assert(!(at&(w-1)));for(unsigned i=0;i<w;i++)mem[at-0x2000000+i]=(unsigned char)(v>>(i*8));return 1;}
static void idle(void*u,NimbusAgbCpu*c,unsigned clocks){(void)u;c->cycles+=clocks;}
static NimbusAgbExit swi(void*u,NimbusAgbCpu*c,unsigned n){(void)u;(void)c;assert(n==6);return NIMBUS_AGB_EXIT_EVENT;}
int main(void){NimbusAgbCpu c;nimbus_agb_cpu_reset(&c);c.cpsr=0x1f;c.r[15]=0x8000000;c.r[5]=0x2000000;c.r[10]=0x2000040;mem[4]=0xff;mem[5]=0x80;
 NimbusAgbCpuHost h={0,read_bus,write_bus,idle,swi,0,0};
 assert(nimbus_agb_game_dispatch(&c,&h,100)==NIMBUS_AGB_EXIT_EVENT);
 assert(c.r[0]==5 && c.r[1]==3 && c.r[2]==8 && c.r[3]==0 && c.r[4]==2);
 assert(c.r[6]==0x08000000 && c.r[7]==0 && c.r[8]==0x08000000 && c.r[9]==0xffffff80);
 assert(c.r[10]==0x2000040 && (c.cpsr&0xf0000000)==0x60000000);
}
'''.replace('OPS',','.join(hex(x) for x in ops))
  with tempfile.TemporaryDirectory() as tmp:
   tmp=pathlib.Path(tmp);(tmp/'generated.c').write_text(text);(tmp/'fixture.c').write_text(source)
   subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I',str(ROOT/'include'),str(tmp/'generated.c'),str(tmp/'fixture.c'),str(ROOT/'src/nimbus_agb_cpu.c'),'-o',str(tmp/'check')],check=True)
   subprocess.run([str(tmp/'check')],check=True)
if __name__=='__main__':unittest.main()
