/* Development-only BIOS result oracle. Loads a caller-supplied private BIOS at
 * runtime; no BIOS bytes or derived guest machine code are embedded or shipped.
 * This file is never part of the native runtime library or game artifacts. */
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#define FORCE_INLINE inline
#define SB_LIKELY(x) (x)
#define SB_UNLIKELY(x) (x)
#define SB_BFE(v,b,n) (((v)>>(b))&((1u<<(n))-1))
#include "arm7.h"
#include "nimbus_agb_bios.h"
#include "nimbus_agb_firmware.h"
static unsigned char bios[16384], ram[0x40000], iwram[0x8000];
static uint32_t swi_instruction;
/* --probe SERVICE R0 R1 R2 (Marrow/OPUSB, B8KE01 link: CpuSet with source ffffffff): run that one call on the caller's BIOS and log every
 * memory access outside the BIOS; an unmapped read is logged and answers 0 instead of stopping, an unmapped write is logged and dropped. */
static int probe_mode;static unsigned probe_reads,probe_writes;
static unsigned char* memory(uint32_t address) {
 if(address<sizeof bios)return bios+address;
 if((address>>24)==2)return ram+(address&0x3ffff);
 if((address>>24)==3)return iwram+(address&0x7fff);
 return NULL;
}
static uint32_t read_mem(void* user,uint32_t address,unsigned width) {
 (void)user;uint32_t value=0;address&=~(width-1u);
 if(address>=0x8000000 && address<0x8000004)return (swi_instruction>>((address-0x8000000)*8)) & (width==4?~0u:((1u<<(width*8))-1));
 if(address>=0x8000004 && address<0x8000010)return 0xe1a00000;
 if(probe_mode && address>=sizeof bios && probe_reads++<64)printf("probe read%u %08x",width*8,address);
 for(unsigned i=0;i<width;i++){unsigned char* p=memory(address+i);if(!p){if(probe_mode){if(probe_reads<=64)printf(" (unmapped, answered 0)\n");return 0;}fprintf(stderr,"unmapped oracle read %08x\n",address+i);exit(2);}value|=(uint32_t)*p<<(i*8);}
 if(probe_mode && address>=sizeof bios && probe_reads<=64)printf(" = %0*x\n",width*2,value);
 return value;
}
static uint32_t read32(void*u,uint32_t a){return read_mem(u,a,4);}
static uint32_t read16(void*u,uint32_t a){return read_mem(u,a,2);}
static uint8_t read8(void*u,uint32_t a){return (uint8_t)read_mem(u,a,1);}
static uint32_t seq32(void*u,uint32_t a,bool s){(void)s;return read32(u,a);}
static uint32_t seq16(void*u,uint32_t a,bool s){(void)s;return read16(u,a);}
static void write_mem(void*u,uint32_t a,uint32_t value,unsigned width){(void)u;a&=~(width-1u);if(probe_mode){if(probe_writes++<64)printf("probe write%u %08x = %0*x%s\n",width*8,a,width*2,value&(width==4?~0u:((1u<<(width*8))-1)),memory(a)&&a>=sizeof bios?"":" (unmapped, dropped)");if(!memory(a)||a<sizeof bios)return;}for(unsigned i=0;i<width;i++){unsigned char*p=memory(a+i);if(!p || a+i<sizeof bios){fprintf(stderr,"unmapped oracle write %08x\n",a+i);exit(2);}*p=(unsigned char)(value>>(i*8));}}
static void write32(void*u,uint32_t a,uint32_t v){write_mem(u,a,v,4);}
static void write16(void*u,uint32_t a,uint16_t v){write_mem(u,a,v,2);}
static void write8(void*u,uint32_t a,uint8_t v){write_mem(u,a,v,1);}
static arm7_t initial;
static uint32_t random_state=1;
static uint32_t random32(void){random_state=random_state*1664525u+1013904223u;return random_state;}
static int check(unsigned service,uint32_t x,uint32_t y) {
 arm7_t cpu=initial;cpu.registers[0]=x;cpu.registers[1]=y;swi_instruction=0xef000000|(service<<16);
 uint32_t r[16]={x,y};NimbusAgbBiosResult result=nimbus_agb_bios_call(service,r,NULL);
 if(result!=NIMBUS_AGB_BIOS_OK)return 0;
 unsigned steps=0;
 do {arm7_exec_instruction(&cpu);if(++steps>100000){fprintf(stderr,"BIOS timed out service%u\n",service);return 0;}}while(cpu.registers[PC]!=0x8000004);
 if(getenv("NIMBUS_BIOS_PROBE")){static unsigned shown[16];if(service<16 && shown[service]++<4)fprintf(stderr,"probe SWI%02x x%08x y%08x r0%08x r1%08x r3%08x\n",service,x,y,arm7_reg_read(&cpu,0),arm7_reg_read(&cpu,1),arm7_reg_read(&cpu,3));}
 if(r[0]!=arm7_reg_read(&cpu,0) || ((service==6 || service==7) && (r[1]!=arm7_reg_read(&cpu,1) || r[3]!=arm7_reg_read(&cpu,3)))) {
  fprintf(stderr,"BIOS mismatch SWI%02x x=%08x y=%08x native=%08x BIOS=%08x\n",service,x,y,r[0],arm7_reg_read(&cpu,0));return 0;
 }
 return 1;
}
static int native_read(void*u,uint32_t at,unsigned width,uint32_t* value) {
 (void)u;*value=0;
 for(unsigned i=0;i<width;i++){unsigned char*p=memory(at+i);if(!p)return 0;*value|=(uint32_t)*p<<(i*8);}return 1;
}
static int native_write(void*u,uint32_t at,unsigned width,uint32_t value) {
 (void)u;for(unsigned i=0;i<width;i++){unsigned char*p=memory(at+i);if(!p || at+i<sizeof bios)return 0;*p=(unsigned char)(value>>(i*8));}return 1;
}
static unsigned memory_source_offset,memory_destination_offset;
static int check_memory(unsigned service,uint32_t control) {
 const uint32_t destination=0x02001000+memory_destination_offset;unsigned char expected[256];
 uint32_t r[16]={0x02000000+memory_source_offset,destination,control,8};NimbusAgbBiosBus bus={0,native_read,native_write};
 memset(ram+0x1000,0x66,256);
 NimbusAgbBiosResult result=nimbus_agb_bios_call(service,r,&bus);
 if(result!=NIMBUS_AGB_BIOS_OK){fprintf(stderr,"native memory service rejected SWI%02x result%u\n",service,result);return 0;}
 memcpy(expected,ram+0x1000,256);memset(ram+0x1000,0x66,256);
 arm7_t cpu=initial;cpu.registers[0]=0x02000000+memory_source_offset;cpu.registers[1]=destination;cpu.registers[2]=control;cpu.registers[3]=8;swi_instruction=0xef000000|(service<<16);
 unsigned steps=0;
 do {arm7_exec_instruction(&cpu);if(++steps>100000){fprintf(stderr,"BIOS timed out memory service%u\n",service);return 0;}}while(cpu.registers[PC]!=0x8000004);
 if(getenv("NIMBUS_BIOS_PROBE")){static unsigned shown[32];if(service<32 && shown[service]++<2)fprintf(stderr,"probe memory SWI%02x control%08x r0%08x r1%08x r3%08x\n",service,control,arm7_reg_read(&cpu,0),arm7_reg_read(&cpu,1),arm7_reg_read(&cpu,3));}
 if(memcmp(expected,ram+0x1000,256)) {for(unsigned i=0;i<256;i++)if(expected[i]!=ram[0x1000+i]){fprintf(stderr,"memory mismatch SWI%02x offset%u native%02x BIOS%02x\n",service,i,expected[i],ram[0x1000+i]);break;}return 0;}
 return 1;
}
static int firmware_read(void*u,NimbusAgbCpu*c,uint32_t at,unsigned width,unsigned flags,uint32_t* value){(void)c;(void)flags;return native_read(u,at,width,value);}
static int firmware_write(void*u,NimbusAgbCpu*c,uint32_t at,unsigned width,unsigned flags,uint32_t value){(void)c;(void)flags;return native_write(u,at,width,value);}
static int check_irq(unsigned thumb,unsigned flags) {
 arm7_t ref=initial;NimbusAgbCpu c;NimbusAgbFirmware firmware;
 nimbus_agb_firmware_boot(&firmware,&c,0x08000004);
 ref.registers[PC]=c.r[15];ref.phased_op_id=0;ref.phase=0;
 for(unsigned i=0;i<13;i++)c.r[i]=ref.registers[i]=random32();
 c.r[14]=ref.registers[14]=random32();
 c.cpsr=ref.registers[CPSR]=(flags<<28)|NIMBUS_AGB_SYS|(thumb?NIMBUS_AGB_T:0);
 write_mem(NULL,0x03007ffc,0x08000100,4);
 if(!nimbus_agb_cpu_exception(&c,NIMBUS_AGB_IRQ,0x18,0x08000008))return 0;
 NimbusAgbCpuHost host={0,firmware_read,firmware_write,0,0,0,0};
 if(nimbus_agb_firmware_irq_begin(&firmware,&c,&host,0xffff1000)!=NIMBUS_AGB_EXIT_CONTINUE)return 0;
 unsigned char expected[24];memcpy(expected,iwram+0x7f88,24);memset(iwram+0x7f88,0,24);
 arm7_process_interrupts(&ref);unsigned steps=0;
 while(ref.registers[PC]!=0x08000100){arm7_exec_instruction(&ref);if(++steps>1000)return 0;}
 if(memcmp(expected,iwram+0x7f88,24) || c.cpsr!=ref.registers[CPSR]){fprintf(stderr,"IRQ entry stack/status mismatch\n");return 0;}
 for(unsigned i=0;i<14;i++)if(c.r[i]!=arm7_reg_read(&ref,i)){fprintf(stderr,"IRQ entry r%u mismatch own%08x ref%08x\n",i,c.r[i],arm7_reg_read(&ref,i));return 0;}
 // Both execute a native guest-handler return. The host token deliberately
 // replaces only the BIOS-private LR continuation address.
 ref.registers[PC]=arm7_reg_read(&ref,14);ref.phase=0;ref.phased_op_id=ARM_PHASED_FILL_PIPE;
 c.r[15]=0xffff1000;
 if(nimbus_agb_firmware_irq_return(&firmware,&c,&host)!=NIMBUS_AGB_EXIT_CONTINUE)return 0;
 while(ref.registers[PC]!=0x08000004){arm7_exec_instruction(&ref);if(++steps>1000)return 0;}
 for(unsigned i=0;i<16;i++)if(c.r[i]!=arm7_reg_read(&ref,i)){fprintf(stderr,"IRQ return r%u mismatch own%08x ref%08x\n",i,c.r[i],arm7_reg_read(&ref,i));return 0;}
 if(c.cpsr!=ref.registers[CPSR] || c.irq[0]!=ref.registers[R13_irq]){fprintf(stderr,"IRQ return status/bank mismatch\n");return 0;}
 return 1;
}
static int check_swi_wrapper(unsigned thumb,unsigned flags) {
 arm7_t ref=initial;NimbusAgbCpu c;NimbusAgbFirmware firmware;
 nimbus_agb_firmware_boot(&firmware,&c,0x08000000);
 for(unsigned i=0;i<13;i++)c.r[i]=ref.registers[i]=random32();
 if(!c.r[1])c.r[1]=ref.registers[1]=1;
 c.r[14]=ref.registers[14]=random32();
 c.cpsr=ref.registers[CPSR]=(flags<<28)|NIMBUS_AGB_SYS|(thumb?NIMBUS_AGB_T:0);
 uint32_t return_pc=0x08000000+(thumb?2:4);c.r[15]=return_pc;
 swi_instruction=thumb?0xdf06:0xef060000;
 NimbusAgbCpuHost host={0,firmware_read,firmware_write,0,0,0,0};
 if(nimbus_agb_firmware_swi_begin(&firmware,&c,&host,0xffff3000)!=NIMBUS_AGB_EXIT_CONTINUE || nimbus_agb_bios_call(6,c.r,NULL)!=NIMBUS_AGB_BIOS_OK || nimbus_agb_firmware_swi_return(&firmware,&c,&host)!=NIMBUS_AGB_EXIT_CONTINUE)return 0;
 unsigned char svc_expected[16],usr_expected[8];memcpy(svc_expected,iwram+0x7fd0,16);memcpy(usr_expected,iwram+0x7ef8,8);
 memset(iwram+0x7fd0,0,16);memset(iwram+0x7ef8,0,8);
 unsigned steps=0;do{arm7_exec_instruction(&ref);if(++steps>10000)return 0;}while(ref.registers[PC]!=return_pc);
 for(unsigned i=0;i<16;i++)if(c.r[i]!=arm7_reg_read(&ref,i)){fprintf(stderr,"SWI wrapper return r%u mismatch own%08x ref%08x\n",i,c.r[i],arm7_reg_read(&ref,i));return 0;}
 if(c.cpsr!=ref.registers[CPSR] || c.svc[0]!=ref.registers[R13_svc] || c.svc[1]!=ref.registers[R14_svc] || c.spsr_svc!=ref.registers[SPSR_svc] || memcmp(svc_expected,iwram+0x7fd0,16) || memcmp(usr_expected,iwram+0x7ef8,8)){fprintf(stderr,"SWI wrapper bank/stack mismatch\n");return 0;}
 return 1;
}
int main(int argc,char**argv){
 if(argc!=2 && !(argc==7 && !strcmp(argv[2],"--probe"))){fprintf(stderr,"usage: bios_reference_check PRIVATE_BIOS_PATH [--probe SERVICE R0 R1 R2]\n");return 2;}
 FILE*f=fopen(argv[1],"rb");if(!f || fread(bios,1,sizeof bios,f)!=sizeof bios || fgetc(f)!=EOF){fprintf(stderr,"expected caller-supplied 16KiB BIOS\n");return 2;}fclose(f);
 initial=arm7_init(NULL);initial.read32=read32;initial.read16=read16;initial.read8=read8;initial.read32_seq=seq32;initial.read16_seq=seq16;
 initial.write32=write32;initial.write16=write16;initial.write8=write8;initial.registers[CPSR]=0x1f;initial.registers[PC]=0x8000000;
 initial.registers[13]=0x3007f00;initial.registers[R13_svc]=0x3007fe0;initial.registers[R13_irq]=0x3007fa0;
 if(argc==7){   // --probe: one call on the caller's BIOS, every access outside the BIOS logged
  const unsigned service=(unsigned)strtoul(argv[3],NULL,16);arm7_t cpu=initial;probe_mode=1;
  for(unsigned i=0;i<3;i++)cpu.registers[i]=(uint32_t)strtoul(argv[4+i],NULL,16);
  swi_instruction=0xef000000|(service<<16);unsigned steps=0;
  do {arm7_exec_instruction(&cpu);if(++steps>1000000){printf("probe: BIOS did not return in 1,000,000 steps\n");return 1;}}while(cpu.registers[PC]!=0x8000004);
  printf("probe SWI%02x returned after %u steps: r0 %08x r1 %08x r2 %08x r3 %08x; %u reads and %u writes outside the BIOS\n",service,steps,
         arm7_reg_read(&cpu,0),arm7_reg_read(&cpu,1),arm7_reg_read(&cpu,2),arm7_reg_read(&cpu,3),probe_reads,probe_writes);
  return 0;
 }
 unsigned comparisons=0;
 for(unsigned x=0;x<65536;x++){uint32_t signed_x=x&0x8000?x|0xffff0000u:x;if(!check(9,signed_x,0))return 1;comparisons++;}
 const int32_t edge[]={0,1,-1,0x4000,-0x4000,0x7fff,-0x8000};
 for(unsigned i=0;i<7;i++)for(unsigned j=0;j<7;j++){if(!check(10,(uint32_t)edge[i],(uint32_t)edge[j]))return 1;comparisons++;}
 for(unsigned i=0;i<20000;i++){uint32_t x=random32()&0xffff,y=random32()&0xffff;x=x&0x8000?x|0xffff0000u:x;y=y&0x8000?y|0xffff0000u:y;if(!check(10,x,y))return 1;comparisons++;}
 // Division by zero: the real BIOS returns a defined result only for a numerator of -1, 0 or 1 (it hangs for anything larger).
 for(int n=-1;n<=1;n++){if(!check(6,(uint32_t)n,0) || !check(7,0,(uint32_t)n))return 1;comparisons+=2;}
 for(unsigned i=0;i<20000;i++){uint32_t x=random32(),y=random32();if(!y)y=1;if(!check(6,x,y) || !check(7,y,x?x:1) || !check(8,x,0))return 1;comparisons+=3;}
 for(unsigned i=0;i<128;i++)ram[i]=(unsigned char)random32();
 if(!check_memory(0xb,16) || !check_memory(0xb,(1u<<24)|16) || !check_memory(0xb,(1u<<26)|16) || !check_memory(0xc,9))return 1;
 for(unsigned source=0;source<4;source++)for(unsigned destination=0;destination<4;destination++) {
  memory_source_offset=source;memory_destination_offset=destination;
  if(!check_memory(0xb,(1u<<26)|16) || !check_memory(0xc,9))return 1;
 }
 memory_source_offset=memory_destination_offset=0;
 const unsigned char lz[]={0x10,6,0,0,0x10,'A','B','C',0,2};memcpy(ram,lz,sizeof lz);
 if(!check_memory(0x11,0) || !check_memory(0x12,0))return 1;
 const unsigned char huff[]={0x28,4,0,0,1,0xc0,'A','B',0,0,0,0x60};memcpy(ram,huff,sizeof huff);
 if(!check_memory(0x13,0))return 1;
 const unsigned char rl[]={0x30,8,0,0,0x82,'A',2,'B','C','D'};memcpy(ram,rl,sizeof rl);
 if(!check_memory(0x14,0) || !check_memory(0x15,0))return 1;
 const unsigned char diff8[]={0x81,4,0,0,0xfe,3,0xff,4};memcpy(ram,diff8,sizeof diff8);
 if(!check_memory(0x16,0) || !check_memory(0x17,0))return 1;
 const unsigned char diff16[]={0x82,4,0,0,0xff,0xff,2,0};memcpy(ram,diff16,sizeof diff16);
 if(!check_memory(0x18,0))return 1;
 ram[0]=0xa5;ram[0x200]=1;ram[0x201]=0;ram[0x202]=1;ram[0x203]=4;ram[0x204]=2;ram[0x205]=ram[0x206]=ram[0x207]=0;
 if(!check_memory(0x10,0x02000200))return 1;ram[0x207]=0x80;if(!check_memory(0x10,0x02000200))return 1;
 for(unsigned theta=0;theta<256;theta++) {
  write_mem(NULL,0x2000000,0x12345678,4);write_mem(NULL,0x2000004,0xabcdef01,4);
  write_mem(NULL,0x2000008,120,2);write_mem(NULL,0x200000a,80,2);
  write_mem(NULL,0x200000c,0x100,2);write_mem(NULL,0x200000e,0x200,2);write_mem(NULL,0x2000010,theta<<8,2);
  if(!check_memory(0xe,1))return 1;
  write_mem(NULL,0x2000000,0x100,2);write_mem(NULL,0x2000002,0x200,2);write_mem(NULL,0x2000004,theta<<8,2);
  if(!check_memory(0xf,1))return 1;
 }
 for(unsigned i=0;i<2000;i++) {
  for(unsigned at=0;at<20;at+=2)write_mem(NULL,0x2000000+at,random32()&0xffff,2);
  if(!check_memory(0xe,1))return 1;
  if(!check_memory(0xf,1))return 1;
 }
 for(unsigned thumb=0;thumb<2;thumb++)for(unsigned flags=0;flags<16;flags++)if(!check_irq(thumb,flags))return 1;
 for(unsigned thumb=0;thumb<2;thumb++)for(unsigned flags=0;flags<16;flags++)if(!check_swi_wrapper(thumb,flags))return 1;
 printf("PASS native SWI wrapper SVC/SYS stacks, bank state, full register/flags return reference fixtures\n");
 printf("PASS native IRQ wrapper stack/register/bank and ARM/Thumb return reference fixtures\n");
 printf("PASS native BgAffineSet/ObjAffineSet all256 angle indices, two scales, offsets/strides\n");
 printf("PASS native copy/LZ77/Huffman/RL/diff/bit-unpack reference output fixtures\n");
 printf("PASS %u native arithmetic result comparisons against caller-supplied BIOS (timing/clobbers excluded)\n",comparisons);
}
