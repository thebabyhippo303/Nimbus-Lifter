#!/usr/bin/env python3
"""Owned CPU+bus reproduction of a bounded hardware timing matrix.
Expected numerical timing facts (license: fixtures/mgba_timing_subset.LICENSE): mgba-emu/suite, src/timing.c (MIT),
https://raw.githubusercontent.com/mgba-emu/suite/master/src/timing.c
This is a subset reproduction, not a claim to pass the complete suite or to
qualify peripheral/DMA/prefetch boundary behavior. No emulator is linked.
"""
import os, pathlib,subprocess,tempfile
from agb_native_recomp import generate
ROOT=(pathlib.Path(os.environ.get('NIMBUS_SOURCE_ROOT', pathlib.Path(__file__).resolve().parents[3])) / 'runtime')
# name, ARM sequence, Thumb sequence, multiplier, ROM-data flag, hardware clocks
VECTORS=[
 ('bpc',[0xea000000,0xe1a00000,0xe1a00000],[0xe000,0x46c0,0x46c0],1,0,[26,26,25,25,19,19,18,18,24,4,14,14,13,13,11,11,10,10,12,4]),
 ('nop',[0xe1a00000],[0x46c0],1,0,[6,6,6,6,4,4,4,4,6,1,3,3,3,3,2,2,2,2,3,1]),
 ('nop2',[0xe1a00000]*2,[0x46c0]*2,1,0,[12,12,12,12,8,8,8,8,12,2,6,6,6,6,4,4,4,4,6,2]),
 ('ldrhRAM',[0xe1dd20b0],[0x881a],1,0,[10,6,9,6,9,4,8,4,8,3,7,3,6,3,7,3,6,3,5,3]),
 ('ldrRAMnop',[0xe59d2000,0xe1a00000],[0x9a00,0x46c0],1,0,[16,12,15,12,13,8,12,8,14,4,10,6,9,6,9,4,8,4,8,4]),
 ('nopldrRAM',[0xe1a00000,0xe59d2000],[0x46c0,0x9a00],1,0,[16,12,15,12,13,8,12,8,14,4,10,6,9,6,9,5,8,5,8,4]),
 ('ldrhROM',[0xe1d120b0],[0x880a],1,1,[14,14,12,12,13,13,11,11,12,7,11,11,9,9,11,11,9,9,9,7]),
 ('ldrhROMnop',[0xe1d120b0,0xe1a00000],[0x880a,0x46c0],1,1,[20,20,18,18,17,17,15,15,18,8,14,14,12,12,13,13,11,11,12,8]),
 ('ldrROM',[0xe5912000],[0x680a],1,1,[17,17,15,15,15,15,13,13,15,10,14,14,12,12,13,13,11,11,12,10]),
 ('strhRAM',[0xe1cd30b0],[0x8023],1,0,[9,6,8,6,8,4,7,4,7,2,6,3,5,3,6,2,5,2,4,2]),
 ('strhRAMnop',[0xe1cd30b0,0xe1a00000],[0x8023,0x46c0],1,0,[15,12,14,12,12,8,11,8,13,3,9,6,8,6,8,4,7,4,7,3]),
 ('nopstrhRAM',[0xe1a00000,0xe1cd30b0],[0x46c0,0x8023],1,0,[15,12,14,12,12,8,11,8,13,3,9,6,8,6,8,4,7,4,7,3]),
 ('ldrRAM2',[0xe59d2000]*2,[0x9a00]*2,1,0,[20,12,18,12,18,8,16,8,16,6,14,6,12,6,14,6,12,6,10,6]),
 ('strRAM2',[0xe58d3000]*2,[0x9300]*2,1,0,[18,12,16,12,16,8,14,8,14,4,12,6,10,6,12,4,10,4,8,4]),
 ('ldmia2',[0xe89d000c],None,1,0,[11,6,10,6,10,4,9,4,9,4]),
 ('stmia6',[0xe88d00fc],None,1,0,[14,7,13,7,13,7,12,7,12,7]),
 ('mul0',[0xe0020190],[0x4348],0,0,[9,6,8,6,8,4,7,4,7,2,6,3,5,3,6,2,5,2,4,2]),
 ('mul2',[0xe0020190],[0x4348],0x5678,0,[10,6,9,6,9,4,8,4,8,3,7,3,6,3,7,3,6,3,5,3]),
 ('mul4',[0xe0020190],[0x4348],0x12345678,0,[12,6,11,6,11,5,10,5,10,5,9,5,8,5,9,5,8,5,7,5]),
]

def main():
 records=[];cases=[]
 for index,(name,arm,thumb,rs,romdata,expected) in enumerate(VECTORS):
  for t,ops in enumerate((arm,thumb)):
   if ops is None:continue
   for region in range(3):
    base=(0x08010000,0x02010000,0x03001000)[region]+index*0x40+t*0x10
    for i,op in enumerate(ops):records.append((base+i*(2 if t else 4),t,op))
    cases.append((name,base,t,region,2 if name=='bpc' else len(ops),ops[0],ops[1] if len(ops)>1 else (0x46c0 if t else 0xe1a00000),rs,romdata,expected[t*10:t*10+10]))
 text,errors=generate(records,pipeline=True,block_size=16);assert not errors,errors
 rows=[]
 for name,pc,t,region,count,a,b,rs,romdata,expected in cases:
  rows.append('{"%s",0x%x,%d,%d,%d,0x%x,0x%x,0x%x,%d,{%s}}'%(name,pc,t,region,count,a,b,rs,romdata,','.join(str(x) for x in expected)))
 source=r'''
#include "nimbus_agb_cpu.h"
#include "nimbus_gba_bus.h"
#include <stdio.h>
#include <assert.h>
extern NimbusAgbExit nimbus_agb_game_dispatch(NimbusAgbCpu*,const NimbusAgbCpuHost*,uint64_t);
struct Case{const char* name;uint32_t pc,t,region,count,op0,op1,rs,romdata,expected[10];};
static const struct Case cases[]={CASES};static const struct Case* current;
static NimbusGbaBusControl bus;static unsigned completed;
static int access(NimbusAgbCpu*c,uint32_t at,unsigned w,unsigned f){uint32_t cycles;if((f&NIMBUS_AGB_ACCESS_REFILL) && !(f&NIMBUS_AGB_ACCESS_SEQUENTIAL))nimbus_gba_bus_break(&bus);if(nimbus_gba_bus_access(&bus,at,w,!!(f&2),!!(f&1),NIMBUS_GBA_BUS_CPU,&cycles)!=NIMBUS_GBA_BUS_OK)return 0;c->cycles+=cycles;return 1;}
static int read_bus(void*u,NimbusAgbCpu*c,uint32_t at,unsigned w,unsigned f,uint32_t*v){(void)u;if(!access(c,at,w,f))return 0;*v=(f&1)?(current->t?0x46c0:0xe1a00000):7;return 1;}
static int write_bus(void*u,NimbusAgbCpu*c,uint32_t at,unsigned w,unsigned f,uint32_t v){(void)u;(void)v;return access(c,at,w,f);}
static void idle(void*u,NimbusAgbCpu*c,unsigned n){(void)u;nimbus_gba_bus_internal(&bus,n,c->pipeline_valid>=2);c->cycles+=n;}
static NimbusAgbExit boundary(void*u,NimbusAgbCpu*c,uint64_t*d){(void)u;(void)c;(void)d;return ++completed==current->count?NIMBUS_AGB_EXIT_EVENT:NIMBUS_AGB_EXIT_CONTINUE;}
int main(void){unsigned passed=0,failed=0;const unsigned configs[]={0,0x4000,4,0x4004,0x10,0x4010,0x14,0x4014,0,0};
 for(unsigned i=0;i<sizeof cases/sizeof *cases;i++){current=&cases[i];unsigned begin=current->region?current->region+7:0,end=current->region?begin+1:8;
 for(unsigned cfg=begin;cfg<end;cfg++){NimbusAgbCpu c;nimbus_agb_cpu_reset(&c);nimbus_gba_bus_init(&bus);nimbus_gba_bus_waitcnt(&bus,(uint16_t)configs[cfg],0xffff);uint32_t ignored;unsigned width=current->t?2:4;
 assert(nimbus_gba_bus_access(&bus,current->pc+width,width,0,1,NIMBUS_GBA_BUS_CPU,&ignored)==NIMBUS_GBA_BUS_OK);
 c.cpsr=0x1f|(current->t<<5);c.r[15]=current->pc;c.r[0]=0xff;c.r[1]=current->romdata?0x08000000:current->rs;c.r[3]=c.r[4]=c.r[13]=0x03007000;
 c.pipeline[0]=current->op0;c.pipeline[1]=current->op1;c.pipeline_valid=2;c.fetch_sequential=1;completed=0;
 NimbusAgbCpuHost h={0,read_bus,write_bus,idle,0,boundary,0};NimbusAgbExit exit=nimbus_agb_game_dispatch(&c,&h,10000);
 if(exit!=NIMBUS_AGB_EXIT_EVENT || c.cycles!=current->expected[cfg]){fprintf(stderr,"phase mismatch %s t%u region%u WAIT%04x expected%u actual%llu exit%u\n",current->name,current->t,current->region,configs[cfg],current->expected[cfg],(unsigned long long)c.cycles,exit);failed++;}else passed++;
 }}printf("native hardware timing subset: %u/%u matched; complete-suite/hardware qualification remains false\n",passed,passed+failed);return failed?1:0;}
'''.replace('CASES',','.join(rows))
 with tempfile.TemporaryDirectory() as tmp:
  tmp=pathlib.Path(tmp);(tmp/'generated.c').write_text(text);(tmp/'matrix.c').write_text(source)
  subprocess.run(['cc','-std=c11','-O0','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I',str(ROOT/'nimbus-cpu-agb/include'),'-I',str(ROOT/'nimbus-gbadev/include'),str(tmp/'generated.c'),str(tmp/'matrix.c'),str(ROOT/'nimbus-cpu-agb/src/nimbus_agb_cpu.c'),str(ROOT/'nimbus-gbadev/src/nimbus_gba_bus.c'),'-o',str(tmp/'matrix')],check=True)
  subprocess.run([str(tmp/'matrix')],check=True)
if __name__=='__main__':main()
