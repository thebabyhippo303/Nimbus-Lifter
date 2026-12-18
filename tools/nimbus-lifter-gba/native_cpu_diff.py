#!/usr/bin/env python3
"""Development-only SkyEmu oracle comparison. Never linked into game artifacts.
Compare architectural ALU results, flags and next PC; timing is excluded.
"""
import os, pathlib, subprocess, tempfile
from agb_native_recomp import generate
AGB=(pathlib.Path(os.environ.get('NIMBUS_SOURCE_ROOT', pathlib.Path(__file__).resolve().parents[3])) / 'runtime') / 'nimbus-agb'
CPU=AGB.parent/'nimbus-cpu-agb'
def main():
 records=[]
 for kind in range(16):
  for immediate in (False,True):
   for shift in range(4):
    # r2 = r0 OP (r1 shifted by r3), or rotated immediate.
    low=(0x2000000 | (shift<<8) | 0xa5) if immediate else (0x310 | (shift<<5))
    op=0xe0102000|(kind<<21)|low
    records.append((0x8000000+len(records)*4,0,op))
 for kind in range(16):records.append((0x8000000+len(records)*4,1,0x4008|(kind<<6)))
 for kind in range(3):
  for amount in (0,1,15,31):records.append((0x8000000+len(records)*4,1,(kind<<11)|(amount<<6)|8))
 for op in (0xe0120190,0xe0323190,0xe0932190,0xe0d32190,0xe0b32190,0xe0f32190,0xe1a0200f,0xe1a0231f,0xe08f2311,0xe12fff10,0xea000007,0xebfffff8):records.append((0x8000000+len(records)*4,0,op))
 for op in (0x4478,0x4678,0x4687,0x4700,0xe007,0xf007,0xf807):records.append((0x8000000+len(records)*4,1,op))
 memory_start=len(records)
 for kind in range(8):records.append((0x8000000+len(records)*4,1,0x5088|(kind<<9)))
 for op in (0x6808,0x7808,0x8808,0x6008,0x7008,0x8008,0xc10f,0xc90f,0xb50f,0xbd0f):records.append((0x8000000+len(records)*4,1,op))
 for load in range(2):
  for byte in range(2):
   for up in range(2):
    for pre in range(2):
     for wb in range(2):
      op=0xe4010003|(load<<20)|(byte<<22)|(up<<23)|(pre<<24)|(wb<<21)
      records.append((0x8000000+len(records)*4,0,op))
 for kind in (1,2,3):
  for low in (0,1,2,3):records.append((0x8000000+len(records)*4,0,0xe1d10090|(kind<<5)|low))
 for pre in range(2):
  for up in range(2):
   for load in range(2):
    for base in (1,3):records.append((0x8000000+len(records)*4,0,0xe8200007|(pre<<24)|(up<<23)|(load<<20)|(base<<16)))
 records.append((0x8000000+len(records)*4,0,0xe8fd800f))
 text,errors=generate(records,block_size=16);assert not errors,errors
 arrays=','.join('{0x%x,%d,0x%x}'%r for r in records)
 harness=r'''
#include <stdbool.h>
#include <stdlib.h>
#define FORCE_INLINE inline
#define SB_LIKELY(x) (x)
#define SB_UNLIKELY(x) (x)
#define SB_BFE(v,b,n) (((v)>>(b))&((1u<<(n))-1))
#include "arm7.h"
#include "nimbus_agb_cpu.h"
extern NimbusAgbExit nimbus_agb_game_dispatch(NimbusAgbCpu*,const NimbusAgbCpuHost*,uint64_t);
struct Sample {uint32_t at,t,op;};static struct Sample samples[]={SAMPLES};
static uint32_t current_opcode;static unsigned char nmem[1024],rmem[1024];
static uint32_t ref_memory(uint32_t at,unsigned w){uint32_t value=0;at&=~(w-1u);for(unsigned i=0;i<w;i++)value|=(uint32_t)rmem[(at+i)&1023]<<(i*8);return value;}
static uint32_t ref_read(void*u,uint32_t at){(void)u;return ref_memory(at,4);}
static uint32_t ref_read16(void*u,uint32_t at){(void)u;return ref_memory(at,2);}
static uint8_t ref_read8(void*u,uint32_t at){(void)u;return ref_memory(at,1);}
static void ref_memory_write(uint32_t at,uint32_t value,unsigned w){at&=~(w-1u);for(unsigned i=0;i<w;i++)rmem[(at+i)&1023]=(unsigned char)(value>>(i*8));}
static void ref_write32(void*u,uint32_t at,uint32_t v){(void)u;ref_memory_write(at,v,4);}
static void ref_write16(void*u,uint32_t at,uint16_t v){(void)u;ref_memory_write(at,v,2);}
static void ref_write8(void*u,uint32_t at,uint8_t v){(void)u;ref_memory_write(at,v,1);}
static uint32_t ref_seq(void*u,uint32_t at,bool seq){(void)seq;return ref_read(u,at);}
static int read_bus(void*u,NimbusAgbCpu*c,uint32_t at,unsigned w,unsigned f,uint32_t*v){(void)u;(void)c;(void)at;(void)w;(void)f;if(f&NIMBUS_AGB_ACCESS_FETCH)*v=current_opcode;else{*v=0;for(unsigned i=0;i<w;i++)*v|=(uint32_t)nmem[(at+i)&1023]<<(i*8);}return 1;}
static int write_bus(void*u,NimbusAgbCpu*c,uint32_t at,unsigned w,unsigned f,uint32_t v){(void)u;(void)c;(void)at;(void)w;(void)f;for(unsigned i=0;i<w;i++)nmem[(at+i)&1023]=(unsigned char)(v>>(i*8));return 1;}
static void idle(void*u,NimbusAgbCpu*c,unsigned cycles){(void)u;c->cycles+=cycles;}
static uint32_t random_state=1;static uint32_t random32(void){random_state=random_state*1664525u+1013904223u;return random_state;}
int main(void){
 arm7_t initial=arm7_init(NULL);unsigned comparisons=0;
 for(unsigned sample=0;sample<sizeof samples/sizeof *samples;sample++)for(unsigned iteration=0;iteration<256;iteration++){
  struct Sample s=samples[sample];NimbusAgbCpu c;nimbus_agb_cpu_reset(&c);arm7_t ref=initial;
  for(unsigned i=0;i<15;i++)c.r[i]=ref.registers[i]=random32();
  // Exercise all low-byte shift boundaries, not just uniform random values.
  if(iteration<16)c.r[3]=ref.registers[3]=(uint32_t[]){0,1,2,15,16,31,32,33,63,64,127,128,255,256,257,0xffffffff}[iteration];
  if(sample>=MEMORY_START){
   for(unsigned i=0;i<1024;i++)nmem[i]=rmem[i]=(unsigned char)random32();
   c.r[1]=ref.registers[1]=0x2000080+(iteration&3);c.r[2]=ref.registers[2]=iteration&3;c.r[3]=ref.registers[3]=0x2000100;c.r[13]=ref.registers[13]=0x2000200;
  } else {c.r[0]&=~3u;ref.registers[0]=c.r[0];}
  c.cpsr=ref.registers[CPSR]=(random32()&0xf0000000u)|0x1f|(s.t<<5);
  if(s.op==0xe8fd800f){
   uint32_t saved=c.cpsr|32; if(!nimbus_agb_cpu_set_cpsr(&c,(c.cpsr&~63u)|NIMBUS_AGB_IRQ))return 3;
   c.spsr_irq=saved;ref.registers[SPSR_irq]=saved;ref.registers[CPSR]=c.cpsr;
   c.r[13]=ref.registers[R13_irq]=0x2000100;
  }
  c.r[15]=ref.registers[PC]=s.at;ref.prefetch_pc=s.at;ref.phased_op_id=0;ref.prefetch_opcode[0]=s.op;
  ref.read32_seq=ref_seq;ref.read16_seq=ref_seq;ref.read32=ref_read;ref.read16=ref_read16;ref.read8=ref_read8;ref.write32=ref_write32;ref.write16=ref_write16;ref.write8=ref_write8;current_opcode=s.op;
  NimbusAgbCpuHost h={0,read_bus,write_bus,idle,0,0,0};
  NimbusAgbExit exit=nimbus_agb_game_dispatch(&c,&h,1);if(exit!=NIMBUS_AGB_EXIT_DEADLINE)return 2;
  arm7_exec_instruction(&ref);while(ref.phased_op_id==ARM_PHASED_BLOCK_TRANSFER)arm7_exec_instruction(&ref);
  if(sample>=MEMORY_START && memcmp(nmem,rmem,1024)){fprintf(stderr,"memory mismatch at %08x t%u op%08x iteration%u\n",s.at,s.t,s.op,iteration);return 1;}
  if(ref.phased_op_id==ARM_PHASED_FILL_PIPE)ref.registers[PC]&=(ref.registers[CPSR]&32)?~1u:~3u;
  for(unsigned i=0;i<16;i++)if(c.r[i]!=arm7_reg_read(&ref,i)){
   fprintf(stderr,"register mismatch at %08x t%u op%08x iteration%u r%u own%08x ref%08x\n",s.at,s.t,s.op,iteration,i,c.r[i],arm7_reg_read(&ref,i));return 1;}
  if(c.cpsr!=ref.registers[CPSR]){fprintf(stderr,"flags mismatch at %08x t%u op%08x iteration%u own%08x ref%08x\n",s.at,s.t,s.op,iteration,c.cpsr,ref.registers[CPSR]);return 1;}
  comparisons++;
 }
 printf("PASS %u native ARM/Thumb architectural oracle comparisons (timing excluded)\n",comparisons);
}
'''.replace('SAMPLES',arrays).replace('MEMORY_START',str(memory_start))
 with tempfile.TemporaryDirectory() as tmp:
  tmp=pathlib.Path(tmp);(tmp/'generated.c').write_text(text);(tmp/'oracle.c').write_text(harness)
  subprocess.run(['cc','-std=c11','-O0','-w','-I',str(CPU/'include'),'-I',str(AGB/'third_party/skyemu'),str(tmp/'generated.c'),str(tmp/'oracle.c'),str(CPU/'src/nimbus_agb_cpu.c'),'-o',str(tmp/'check')],check=True)
  subprocess.run([str(tmp/'check')],check=True)
if __name__=='__main__':main()
