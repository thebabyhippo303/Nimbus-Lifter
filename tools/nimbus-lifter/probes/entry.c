// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// Development host for already-compiled CPU modules. No instruction interpreter.
// Stop at a real service boundary instead of inventing a device response.
#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <sys/mman.h>
#include <unistd.h>

static uint32_t start_pc;
static uint64_t entered;
static uint64_t fingerprint(const void *p, size_t size) {
    const uint8_t *a = p;
    uint64_t h = 14695981039346656037ull;
    for (size_t i=0; i<size; ++i) h = (h ^ a[i]) * 1099511628211ull;
    return h;
}
static _Noreturn void halt_at(const char *why, uint32_t pc, uint32_t detail,
                              const void *state, size_t n, int rc) {
    printf("{\"entry\":\"%08x\",\"pc\":\"%08x\",\"boundary\":\"%s\","
           "\"detail\":\"%08x\",\"dispatches\":%"PRIu64",\"state\":\"%016"PRIx64"\"}\n",
           start_pc,pc,why,detail,entered,fingerprint(state,n));
    exit(rc);
}
static void *symbol(void *handle, const char *name) {
    void *p = dlsym(handle,name);
    if (!p) { fprintf(stderr, "%s\n", dlerror()); exit(2); }
    return p;
}
// The launcher sends the exact loadable ranges using the existing backend readers.
static void load_ranges(uint8_t *memory, uint64_t space, uint32_t mask) {
    uint32_t r[2];
    unsigned count=0;
    while (1) {
        size_t n=fread(r,1,sizeof(r),stdin);
        if (!n && feof(stdin)) break;
        if (n!=sizeof(r) || !r[1] || (uint64_t)(r[0]&mask)+r[1]>space) exit(2);
        if (fread(memory+(r[0]&mask),1,r[1],stdin)!=r[1]) exit(2);
        ++count;
    }
    if (!count) exit(2);
}
#if defined(PROBE_GC)
#include "nimbus_cpu.h"
typedef struct {
    u32 version, state_version, bytes;
    char id[8];
    u32 entry;
    int (*execute)(NimbusCPU*,u32);
    void (*restore)(NimbusCPU*);
} ModuleHeader;
#define GC_STOP(c, why, value, rc) halt_at(why,(c)->pc,value,c,offsetof(NimbusCPU,external_read),rc)
static u64 read_device(NimbusCPU *c,u32 a,u8 width){ GC_STOP(c,"read",a,0); }
static void write_device(NimbusCPU *c,u32 a,u64 x,u8 width){ GC_STOP(c,"write",a,0); }
static void missing(NimbusCPU *c,u32 op,u32 at){ GC_STOP(c,"untranslated",at,3); }
static u32 read_spr(NimbusCPU *c,u16 spr,u32 at){ GC_STOP(c,"spr-read",spr,0); }
static void write_spr(NimbusCPU *c,u16 spr,u32 data,u32 at){ GC_STOP(c,"spr-write",spr,0); }
static int execute(void *lib,const char *sha) {
    const ModuleHeader *(*get)(void)=symbol(lib,"nimbus_get_module");
    const ModuleHeader *module=get();
    if (!module || module->version!=3 || module->state_version!=4 ||
        module->bytes!=offsetof(NimbusCPU,ram_write_counter) || !module->execute || !module->restore) return 2;
    NimbusCPU cpu;
    bool (*init)(NimbusCPU*)=symbol(lib,"nimbus_cpu_init");
    if (!init(&cpu)) return 2;
    // Both the portable and fast r2 accessors address the fixed window.
    // Never replace an existing mapping in this process.
    const uint64_t *base=symbol(lib,"sagas_fixed_ram_base");
    if (*base!=NIMBUS_FIXED_RAM_BASE || cpu.ram_size!=NIMBUS_FIXED_RAM_SIZE) return 2;
    void *mapped=mmap((void*)(uintptr_t)*base,cpu.ram_size,PROT_READ|PROT_WRITE,
                      MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
    if (mapped==MAP_FAILED || mapped!=NIMBUS_FIXED_RAM) {
        fprintf(stderr,"Cannot reserve r2 guest RAM\n");
        return 2;
    }
    free(cpu.ram);
    cpu.ram=mapped;
    load_ranges(cpu.ram,cpu.ram_size,0x3fffffffu);
    cpu.external_read=read_device;
    cpu.external_write=write_device;
    cpu.instruction_fallback=missing;
    cpu.spr_read=read_spr;
    cpu.spr_write=write_spr;
    cpu.pc=start_pc=module->entry;
    cpu.downcount=4096;
    module->restore(&cpu);
    while (entered < 4096 && cpu.downcount>0 && !cpu.exception) {
        entered++;
        if (!module->execute(&cpu,cpu.pc)) GC_STOP(&cpu,"missing-entry",cpu.pc,3);
    }
    if(cpu.exception) GC_STOP(&cpu,"exception",cpu.exception,3);
    GC_STOP(&cpu,"budget",0,0);
}
#elif defined(PROBE_PSP)
#include "nimbus_psp_lift.h"
#include "nimbus_psp_hle.h"
struct NimbusPspMachine { NimbusPspMachineHead head; };
#define STOP(c, why, value, rc) halt_at(why,(c)->pc,value,c,NIMBUS_PSP_CTX_GUEST_BYTES,rc)
void nimbus_psp_budget_expired(NimbusPspCtx *c) { STOP(c,"budget",0,0); }
int nimbus_psp_hle_call(NimbusPspCtx *c,uint32_t nid) { STOP(c,"import",nid,0); }
void nimbus_psp_trap(NimbusPspCtx *c,uint32_t k,uint32_t pc,uint32_t word) { STOP(c,"trap",k,3); }
int nimbus_psp_overlay_bank_enter(NimbusPspCtx *c,uint32_t b,uint32_t id,uint32_t lo,uint32_t hi) {
    STOP(c,"bank",id,0);
}
static int execute(void *lib,const char *sha) {
    const NimbusPspNativeModule *(*get)(void)=symbol(lib,"nimbus_psp_get_module");
    const NimbusPspNativeModule *module=get();
    if (!module || module->abi!=NIMBUS_PSP_NATIVE_MODULE_ABI || module->struct_size<sizeof(*module) || !module->program) return 2;
    const NimbusPspProgram *prog=module->program();
    if (!prog || prog->abi_version!=NIMBUS_PSP_PROGRAM_ABI || prog->struct_size<sizeof(*prog) ||
        prog->ctx_abi_version!=NIMBUS_PSP_CTX_ABI || prog->ctx_size!=sizeof(NimbusPspCtx) ||
        !prog->image_sha256 || strcmp(prog->image_sha256,sha)!=0) return 2;
    void (*dispatch)(NimbusPspCtx*)=symbol(lib,"nimbus_psp_game_dispatch");
    NimbusPspCtx cpu={0};
    struct NimbusPspMachine machine={0};
    uint8_t *mem=mmap(0,NIMBUS_PSP_SPACE_BYTES,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);
    if(mem==MAP_FAILED) return 2;
    load_ranges(mem,NIMBUS_PSP_SPACE_BYTES,NIMBUS_PSP_ADDR_MASK);
    cpu.m=&machine;
    machine.head.mem_base=cpu.mem=mem;
    cpu.pc=start_pc=prog->entry_point;
    cpu.r[28]=prog->gp; cpu.r[29]=0x09fff000;
    cpu.budget=4096;
    while (entered<4096 && cpu.budget>0) { entered++; dispatch(&cpu); }
    STOP(&cpu,"budget",0,0);
}
#elif defined(PROBE_PS2)
#include "nimbus_ps2_lift.h"
#define STOP(c, why, value, rc) halt_at(why,(c)->pc,value,c,NIMBUS_PS2_CTX_GUEST_BYTES,rc)
void nimbus_ps2_budget_expired(NimbusPs2Ctx *c){ STOP(c,"budget",0,0); }
int nimbus_ps2_syscall(NimbusPs2Ctx *c,uint32_t pc){ STOP(c,"syscall",c->r[3].u32[0],0); }
void nimbus_ps2_trap(NimbusPs2Ctx *c,uint32_t k,uint32_t pc,uint32_t w){ STOP(c,"trap",k,3); }
#define READ(T,W) T nimbus_ps2_io_r##W(NimbusPs2Ctx *c,uint32_t a){STOP(c,"read",a,0);}
#define WRITE(T,W) void nimbus_ps2_io_w##W(NimbusPs2Ctx *c,uint32_t a,T v){STOP(c,"write",a,0);}
READ(uint32_t,8)
READ(uint32_t,16)
READ(uint32_t,32)
READ(uint64_t,64)
WRITE(uint32_t,8)
WRITE(uint32_t,16)
WRITE(uint32_t,32)
WRITE(uint64_t,64)
WRITE(const NimbusPs2Reg128*,128)
void nimbus_ps2_io_r128(NimbusPs2Ctx *c,uint32_t a,NimbusPs2Reg128 *v){STOP(c,"read",a,0);}
uint32_t nimbus_ps2_cpcond0(NimbusPs2Ctx *c){STOP(c,"cpcond0",0,0);}
uint32_t nimbus_ps2_eret(NimbusPs2Ctx *c,uint32_t pc){STOP(c,"eret",pc,0);}
uint32_t nimbus_ps2_mfc0(NimbusPs2Ctx *c,uint32_t reg,uint32_t pc){STOP(c,"mfc0",reg,0);}
void nimbus_ps2_mtc0(NimbusPs2Ctx *c,uint32_t reg,uint32_t v,uint32_t pc){STOP(c,"mtc0",reg,0);}
void nimbus_ps2_cop0_op(NimbusPs2Ctx *c,uint32_t op,uint32_t pc){STOP(c,"cop0",op,0);}
uint32_t nimbus_ps2_mfc0_status(NimbusPs2Ctx *c){STOP(c,"status",0,0);}
void nimbus_ps2_cop0_ei(NimbusPs2Ctx *c){STOP(c,"ei",0,0);}
void nimbus_ps2_cop0_di(NimbusPs2Ctx *c){STOP(c,"di",0,0);}
void nimbus_ps2_vu1_start(NimbusPs2Ctx *c,uint32_t a){STOP(c,"vu1",a,0);}
int nimbus_ps2_overlay_enter(NimbusPs2Ctx *c,uint32_t i){STOP(c,"overlay",i,0);}
void nimbus_ps2_icache_flush(NimbusPs2Ctx *c){STOP(c,"icache",0,0);}
const NimbusPs2Overlay *nimbus_ps2_overlay_which(NimbusPs2Ctx *c){STOP(c,"overlay",0,0);}
static int execute(void *lib,const char *sha) {
    const NimbusPs2NativeModule *(*get)(void)=symbol(lib,"nimbus_ps2_get_module");
    const NimbusPs2NativeModule *module=get();
    if (!module || module->abi!=NIMBUS_PS2_NATIVE_MODULE_ABI || module->struct_size<sizeof(*module) || !module->program) return 2;
    const NimbusPs2Program *prog=module->program();
    if (!prog || prog->abi_version!=NIMBUS_PS2_PROGRAM_ABI || prog->struct_size<sizeof(*prog) ||
        prog->ctx_abi_version!=NIMBUS_PS2_CTX_ABI || prog->ctx_size!=sizeof(NimbusPs2Ctx) ||
        !prog->image_sha256 || strcmp(prog->image_sha256,sha)!=0) return 2;
    void (*dispatch)(NimbusPs2Ctx*)=symbol(lib,"nimbus_ps2_game_dispatch");
    NimbusPs2Ctx cpu={0};
    cpu.mem=mmap(0,NIMBUS_PS2_SPACE_BYTES,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);
    if (cpu.mem==MAP_FAILED) return 2;
    load_ranges(cpu.mem,NIMBUS_PS2_SPACE_BYTES,NIMBUS_PS2_ADDR_MASK);
    cpu.pc=start_pc=prog->entry_point;
    cpu.r[28].u32[0]=prog->gp;
    cpu.r[29].u32[0]=NIMBUS_PS2_RAM_BYTES-4096;
    cpu.budget=4096;
    while (entered<4096 && cpu.budget>0) { entered++; dispatch(&cpu); }
    STOP(&cpu,"budget",0,0);
}
#else
#error choose PROBE_GC, PROBE_PS2, or PROBE_PSP
#endif
int main(int argc,char**argv) {
    if (argc!=3) return 2;
    void *lib=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if (!lib) {fprintf(stderr,"%s\n",dlerror());return 2;}
    return execute(lib,argv[2]);
}
