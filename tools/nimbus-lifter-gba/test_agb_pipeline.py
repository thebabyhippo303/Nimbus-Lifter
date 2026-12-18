#!/usr/bin/env python3
"""Owned bus-phase fixture; explicit costs, no device/emulator dependency."""
import os, pathlib,subprocess,tempfile,unittest
from agb_native_recomp import generate
CPU=(pathlib.Path(os.environ.get('NIMBUS_SOURCE_ROOT', pathlib.Path(__file__).resolve().parents[3])) / 'runtime')/'nimbus-cpu-agb'
class PipelineTests(unittest.TestCase):
 def test_fetch_data_branch_dma_and_ram_prefetch(self):
  rom=[0x2003,0x6008,0x680a,0xe003,0x46c0,0x46c0,0x46c0,0x46c0,0x46c0,0x46c0,0x46c0,0x46c0]
  records=[(0x8000000+i*2,1,op) for i,op in enumerate(rom)]
  records += [(0x3000000,1,0x6008),(0x3000002,1,0x2203),(0x3000002,1,0x2209),(0x3000004,1,0xe7fd),(0x300000a,1,0x4770)]
  text,errors=generate(records,pipeline=True,block_size=2);self.assertFalse(errors)
  source=r'''
#include "nimbus_agb_cpu.h"
#include <assert.h>
extern NimbusAgbExit nimbus_agb_game_dispatch(NimbusAgbCpu*,const NimbusAgbCpuHost*,uint64_t);
static uint16_t rom[]={ROM};static uint16_t ram[]={0x6008,0x2203,0xe7fd,0x46c0,0x46c0,0x4770,0x46c0,0x46c0};
static uint32_t data;static unsigned boundaries,limit,phase,idles;
static const uint32_t expected_at[]={0x8000000,0x8000002,0x8000004,0x2000000,0x8000006,0x2000000,0x8000008,0x800000a,0x8000010,0x8000012,0x8000014};
static const unsigned expected_flags[]={17,19,3,0,1,0,1,3,17,19,1};
static int checking=1;
static void bus_cost(NimbusAgbCpu*c,uint32_t at,unsigned flags){if(checking){assert(phase<sizeof expected_at/sizeof *expected_at);assert(at==expected_at[phase] && flags==expected_flags[phase]);}phase++;c->cycles+=(flags&NIMBUS_AGB_ACCESS_SEQUENTIAL)?1:2;}
static int read_bus(void*u,NimbusAgbCpu*c,uint32_t at,unsigned width,unsigned flags,uint32_t* value){
 (void)u;bus_cost(c,at,flags);
 if(at>=0x8000000 && at<0x8000000+sizeof rom){*value=rom[(at-0x8000000)/2];return 1;}
 if(at>=0x3000000 && at<0x3000000+sizeof ram){*value=ram[(at-0x3000000)/2];return 1;}
 if(at==0x2000000 && width==4){*value=data;return 1;}return 0;}
static int write_bus(void*u,NimbusAgbCpu*c,uint32_t at,unsigned width,unsigned flags,uint32_t value){
 (void)u;bus_cost(c,at,flags);assert(width==4);
 if(at==0x2000000){data=value;return 1;}
 if(at==0x3000000){ram[0]=(uint16_t)value;ram[1]=(uint16_t)(value>>16);return 1;}return 0;}
static void idle(void*u,NimbusAgbCpu*c,unsigned clocks){(void)u;idles+=clocks;c->cycles+=clocks;}
static NimbusAgbExit boundary(void*u,NimbusAgbCpu*c,uint64_t* deadline){(void)u;(void)c;(void)deadline;return ++boundaries==limit?NIMBUS_AGB_EXIT_EVENT:NIMBUS_AGB_EXIT_CONTINUE;}
static NimbusAgbExit control_target(void*u,NimbusAgbCpu*c){(void)u;return c->r[15]==0xffff1000?NIMBUS_AGB_EXIT_EVENT:NIMBUS_AGB_EXIT_CONTINUE;}
int main(void){NimbusAgbCpu c;NimbusAgbCpuHost h={0,read_bus,write_bus,idle,0,boundary,control_target};
 nimbus_agb_cpu_reset(&c);c.cpsr=0x3f;c.r[15]=0x8000000;c.r[1]=0x2000000;limit=4;
 assert(nimbus_agb_game_dispatch(&c,&h,100)==NIMBUS_AGB_EXIT_EVENT);
 assert(c.cycles==17 && data==3 && c.r[2]==3 && c.r[15]==0x8000010 && phase==10 && idles==1);
 // A host DMA bus steal breaks code sequentiality at the next instruction.
 c.fetch_sequential=0;boundaries=0;limit=1;
 assert(nimbus_agb_game_dispatch(&c,&h,100)==NIMBUS_AGB_EXIT_EVENT && c.cycles==19 && phase==11);
 // Self-modifying RAM must execute its already-prefetched old opcode, then
 // after a branch refill select the newly stored translated opcode variant.
 checking=0;nimbus_agb_cpu_reset(&c);c.cpsr=0x3f;c.r[15]=0x3000000;c.r[0]=0x22092209;c.r[1]=0x3000000;boundaries=0;limit=4;
 assert(nimbus_agb_game_dispatch(&c,&h,100)==NIMBUS_AGB_EXIT_EVENT && c.r[2]==9);
 // Native return token is intercepted before any unmapped target fetch.
 nimbus_agb_cpu_reset(&c);c.cpsr=0x3f;c.r[15]=0x300000a;c.r[14]=0xffff1000;boundaries=0;limit=4;
 assert(nimbus_agb_game_dispatch(&c,&h,100)==NIMBUS_AGB_EXIT_EVENT && c.r[15]==0xffff1000 && boundaries==0);
}
'''.replace('ROM',','.join(hex(x) for x in rom))
  with tempfile.TemporaryDirectory() as tmp:
   tmp=pathlib.Path(tmp);(tmp/'generated.c').write_text(text);(tmp/'fixture.c').write_text(source)
   subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I',str(CPU/'include'),str(tmp/'generated.c'),str(tmp/'fixture.c'),str(CPU/'src/nimbus_agb_cpu.c'),'-o',str(tmp/'check')],check=True)
   subprocess.run([str(tmp/'check')],check=True)
 def test_conditional_internal_cycles_and_taken_sequential_target(self):
  for thumb,ops,flags,expected_cycles,expected_reads,expected_idle,steps in [
      (1,[0xd0ff,0x46c0,0x46c0],0x40000000,5,5,0,1),
      (1,[0xd0ff,0x46c0,0x46c0],0,3,3,0,1),
      (0,[0xe5910000,0x05912000,0xe1a03003,0xe1a03003],0,6,5,1,2)]:
   width=2 if thumb else 4
   records=[(0x8000000+i*width,thumb,op) for i,op in enumerate(ops)]
   text,errors=generate(records,pipeline=True);self.assertFalse(errors)
   bytes_=b''.join(op.to_bytes(width,'little') for op in ops)
   source=r'''
#include "nimbus_agb_cpu.h"
#include <assert.h>
extern NimbusAgbExit nimbus_agb_game_dispatch(NimbusAgbCpu*,const NimbusAgbCpuHost*,uint64_t);
static const unsigned char rom[]={BYTES};static unsigned reads,idles,steps;
static int read_bus(void*u,NimbusAgbCpu*c,uint32_t at,unsigned w,unsigned f,uint32_t*v){(void)u;(void)f;c->cycles++;reads++;if(at==0x2000000){*v=7;return 1;}if(at<0x8000000 || at+w>0x8000000+sizeof rom)return 0;*v=0;for(unsigned i=0;i<w;i++)*v|=(uint32_t)rom[at-0x8000000+i]<<(i*8);return 1;}
static int write_bus(void*u,NimbusAgbCpu*c,uint32_t at,unsigned w,unsigned f,uint32_t v){(void)u;(void)c;(void)at;(void)w;(void)f;(void)v;return 0;}
static void idle(void*u,NimbusAgbCpu*c,unsigned n){(void)u;c->cycles+=n;idles+=n;}
static NimbusAgbExit boundary(void*u,NimbusAgbCpu*c,uint64_t*d){(void)u;(void)c;(void)d;return ++steps==STEPS?NIMBUS_AGB_EXIT_EVENT:NIMBUS_AGB_EXIT_CONTINUE;}
int main(void){NimbusAgbCpu c;nimbus_agb_cpu_reset(&c);c.cpsr=FLAGS|0x1f|(THUMB<<5);c.r[15]=0x8000000;c.r[1]=0x2000000;NimbusAgbCpuHost h={0,read_bus,write_bus,idle,0,boundary,0};assert(nimbus_agb_game_dispatch(&c,&h,100)==NIMBUS_AGB_EXIT_EVENT);assert(c.cycles==CYCLES && reads==READS && idles==IDLES);}
'''.replace('BYTES',','.join(str(x) for x in bytes_)).replace('STEPS',str(steps)).replace('FLAGS',str(flags)+'u').replace('THUMB',str(thumb)).replace('CYCLES',str(expected_cycles)).replace('READS',str(expected_reads)).replace('IDLES',str(expected_idle))
   with tempfile.TemporaryDirectory() as tmp:
    tmp=pathlib.Path(tmp);(tmp/'generated.c').write_text(text);(tmp/'fixture.c').write_text(source)
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I',str(CPU/'include'),str(tmp/'generated.c'),str(tmp/'fixture.c'),str(CPU/'src/nimbus_agb_cpu.c'),'-o',str(tmp/'check')],check=True)
    subprocess.run([str(tmp/'check')],check=True)
 def test_owned_cpu_bus_published_prefetch_vector(self):
  for opcode,steps,disabled,enabled in [(0x6008,2,7,4),(0x4088,1,5,2)]:
   text,errors=generate([(0x8000000,1,opcode),(0x8000002,1,0x46c0)],pipeline=True);self.assertFalse(errors)
   source=r'''
#include "nimbus_agb_cpu.h"
#include "nimbus_gba_bus.h"
#include <assert.h>
extern NimbusAgbExit nimbus_agb_game_dispatch(NimbusAgbCpu*,const NimbusAgbCpuHost*,uint64_t);
static NimbusGbaBusControl bus;static unsigned boundaries;static uint32_t stored;
static int read_bus(void*u,NimbusAgbCpu*c,uint32_t at,unsigned w,unsigned f,uint32_t*v){(void)u;uint32_t clocks;if((f&NIMBUS_AGB_ACCESS_REFILL) && !(f&NIMBUS_AGB_ACCESS_SEQUENTIAL))nimbus_gba_bus_break(&bus);if(nimbus_gba_bus_access(&bus,at,w,!!(f&2),!!(f&1),NIMBUS_GBA_BUS_CPU,&clocks)!=NIMBUS_GBA_BUS_OK)return 0;c->cycles+=clocks;*v=0x46c0;return 1;}
static int write_bus(void*u,NimbusAgbCpu*c,uint32_t at,unsigned w,unsigned f,uint32_t v){(void)u;uint32_t clocks;if((f&NIMBUS_AGB_ACCESS_REFILL) && !(f&NIMBUS_AGB_ACCESS_SEQUENTIAL))nimbus_gba_bus_break(&bus);if(nimbus_gba_bus_access(&bus,at,w,!!(f&2),0,NIMBUS_GBA_BUS_CPU,&clocks)!=NIMBUS_GBA_BUS_OK)return 0;c->cycles+=clocks;stored=v;return 1;}
static void idle(void*u,NimbusAgbCpu*c,unsigned n){(void)u;nimbus_gba_bus_internal(&bus,n,c->pipeline_valid>=2);c->cycles+=n;}
static NimbusAgbExit boundary(void*u,NimbusAgbCpu*c,uint64_t*d){(void)u;(void)c;(void)d;return ++boundaries==STEPS?NIMBUS_AGB_EXIT_EVENT:NIMBUS_AGB_EXIT_CONTINUE;}
int main(void){for(unsigned prefetch=0;prefetch<2;prefetch++){NimbusAgbCpu c;nimbus_agb_cpu_reset(&c);nimbus_gba_bus_init(&bus);nimbus_gba_bus_waitcnt(&bus,(uint16_t)(0x14|(prefetch?0x4000:0)),0xffff);uint32_t clocks;assert(nimbus_gba_bus_access(&bus,0x8000002,2,0,1,NIMBUS_GBA_BUS_CPU,&clocks)==NIMBUS_GBA_BUS_OK);c.cpsr=0x3f;c.r[15]=0x8000000;c.r[0]=7;c.r[1]=0x03000000;c.pipeline[0]=OPCODE;c.pipeline[1]=0x46c0;c.pipeline_valid=2;c.fetch_sequential=1;boundaries=0;NimbusAgbCpuHost h={0,read_bus,write_bus,idle,0,boundary,0};assert(nimbus_agb_game_dispatch(&c,&h,100)==NIMBUS_AGB_EXIT_EVENT);assert(c.cycles==(prefetch?ENABLED:DISABLED));}assert(!nimbus_gba_bus_phase_qualified());}
'''.replace('STEPS',str(steps)).replace('OPCODE',str(opcode)).replace('DISABLED',str(disabled)).replace('ENABLED',str(enabled))
   with tempfile.TemporaryDirectory() as tmp:
    tmp=pathlib.Path(tmp);(tmp/'generated.c').write_text(text);(tmp/'fixture.c').write_text(source)
    gbadev=CPU.parent/'nimbus-gbadev'
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I',str(CPU/'include'),'-I',str(gbadev/'include'),str(tmp/'generated.c'),str(tmp/'fixture.c'),str(CPU/'src/nimbus_agb_cpu.c'),str(gbadev/'src/nimbus_gba_bus.c'),'-o',str(tmp/'check')],check=True)
    subprocess.run([str(tmp/'check')],check=True)
if __name__=='__main__':unittest.main()
