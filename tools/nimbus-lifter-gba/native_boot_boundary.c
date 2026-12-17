/* Native architectural boot boundary probe. Development only.
 * Executes owned generated code over owned memory, with explicit UNIT bus costs.
 * It stops at the first unsupported device/SWI/translation. Unit-clock counts
 * are diagnostics, never hardware timing or game/play qualification. */
#include "nimbus_agb_cpu.h"
#include "nimbus_agb_firmware.h"
#include "nimbus_gba_memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#ifdef NIMBUS_PROBE_MODULE
#include "nimbus_agb_native_module.h"
#include <dlfcn.h>
#include <string.h>
#else
extern NimbusAgbExit nimbus_agb_game_dispatch(NimbusAgbCpu*,const NimbusAgbCpuHost*,uint64_t);
#endif
typedef struct Probe {
 NimbusAgbCpu cpu;NimbusAgbFirmware firmware;NimbusGbaMemory* memory;
 uint32_t fault_at,fault_value,last_instruction;unsigned fault_width,fault_write,swi;
 uint64_t instructions,reads,writes;
} Probe;
static int read_bus(void* user,NimbusAgbCpu* cpu,uint32_t at,unsigned width,unsigned flags,uint32_t* value) {
 Probe* p=user;cpu->cycles++;p->reads++;
 if(flags&NIMBUS_AGB_ACCESS_FETCH)p->last_instruction=cpu->r[15];
 if(!nimbus_gba_memory_read(p->memory,at,width,value)){p->fault_at=at;p->fault_width=width;return 0;}return 1;
}
static int write_bus(void* user,NimbusAgbCpu* cpu,uint32_t at,unsigned width,unsigned flags,uint32_t value) {
 Probe* p=user;(void)flags;cpu->cycles++;p->writes++;
 if(!nimbus_gba_memory_write(p->memory,at,width,value)){p->fault_at=at;p->fault_width=width;p->fault_value=value;p->fault_write=1;return 0;}return 1;
}
static void idle(void* user,NimbusAgbCpu* cpu,unsigned cycles){(void)user;cpu->cycles+=cycles;}
static NimbusAgbExit boundary(void* user,NimbusAgbCpu* cpu,uint64_t* deadline){Probe*p=user;(void)cpu;(void)deadline;p->instructions++;return NIMBUS_AGB_EXIT_CONTINUE;}
static NimbusAgbExit swi(void* user,NimbusAgbCpu* cpu,unsigned service){Probe*p=user;(void)cpu;p->swi=service;return NIMBUS_AGB_EXIT_EVENT;}
int main(int argc,char**argv) {
#ifdef NIMBUS_PROBE_MODULE
 if(argc!=4){fprintf(stderr,"usage: native_boot_boundary ROM MODULE ROM_SHA256\n");return 2;}
 void *lib=dlopen(argv[2],RTLD_NOW|RTLD_LOCAL);
 if(!lib){fprintf(stderr,"%s\n",dlerror());return 2;}
 const NimbusAgbNativeModule *(*get_module)(void)=dlsym(lib,"nimbus_agb_get_module");
 const NimbusAgbNativeModule *m=get_module ? get_module() : NULL;
 if(!m || m->abi!=NIMBUS_AGB_NATIVE_MODULE_ABI || m->struct_size<sizeof(*m) || !m->program)return 2;
 const NimbusAgbProgram *program=m->program();
 if(!program || program->abi_version!=NIMBUS_AGB_PROGRAM_ABI || program->struct_size<sizeof(*program)
    || !program->dispatch || program->cpu_abi_version!=NIMBUS_AGB_CPU_ABI
    || program->cpu_state_size!=sizeof(NimbusAgbCpu) || program->cpu_host_size!=sizeof(NimbusAgbCpuHost)
    || !program->rom_sha256 || strcmp(program->rom_sha256,argv[3])!=0)return 2;
 NimbusAgbDispatch nimbus_agb_game_dispatch=program->dispatch;
#else
 if(argc!=2){fprintf(stderr,"usage: native_boot_boundary ROM (explicit unit-cost development probe)\n");return 2;}
#endif
 FILE*f=fopen(argv[1],"rb");if(!f)return 2;
 fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);if(size<=0 || size>0x2000000){fclose(f);return 2;}
 unsigned char* rom=malloc((size_t)size);if(!rom || fread(rom,1,(size_t)size,f)!=(size_t)size){fclose(f);free(rom);return 2;}fclose(f);
 Probe p={0};p.memory=nimbus_gba_memory_create(rom,(size_t)size,(NimbusGbaMemoryDevices){0});if(!p.memory){free(rom);return 2;}
 nimbus_agb_firmware_boot(&p.firmware,&p.cpu,0x08000000);
 NimbusAgbCpuHost h={&p,read_bus,write_bus,idle,swi,boundary,0};
 NimbusAgbExit exit=nimbus_agb_game_dispatch(&p.cpu,&h,1000000);
 printf("native unit-cost probe exit=%u completed_instructions=%"PRIu64" unit_clocks=%"PRIu64" reads=%"PRIu64" writes=%"PRIu64" instruction=%08x next_pc=%08x cpsr=%08x\n",exit,p.instructions,p.cpu.cycles,p.reads,p.writes,p.last_instruction,p.cpu.r[15],p.cpu.cpsr);
 if(p.fault_width)printf("unsupported %s address=%08x width=%u value=%08x\n",p.fault_write?"write":"read",p.fault_at,p.fault_width,p.fault_value);
 if(p.swi)printf("native device/SWI boundary service=%02x r0=%08x r1=%08x r2=%08x (not executed)\n",p.swi,p.cpu.r[0],p.cpu.r[1],p.cpu.r[2]);
 nimbus_gba_memory_destroy(p.memory);free(rom);
#ifdef NIMBUS_PROBE_MODULE
 if(exit==NIMBUS_AGB_EXIT_DEADLINE && p.instructions) return 0;
#endif
 return exit==NIMBUS_AGB_EXIT_BUS_FAULT || exit==NIMBUS_AGB_EXIT_EVENT?0:1;
}
