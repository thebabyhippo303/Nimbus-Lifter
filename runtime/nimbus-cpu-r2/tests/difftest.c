// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* difftest: run a CPU runtime under test and a reference runtime side by side and require bit-identical results.
 *
 * usage: difftest REFERENCE.so CANDIDATE.so [cases-per-test] [seed]
 *
 * Each library is a runtime's out-of-line half plus tests/wrap.c compiled against its own header (portable memory
 * accessors). For every case the harness builds one random CPU state, guest-memory window contents, FPU environment
 * and hook behaviour, runs the operation in each library from identical copies, and compares the whole CPUState,
 * the memory windows, the gather-pipe buffer, the host FPU control state, every hook call (in order) and the
 * return value. Any difference stops the test and prints the case.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fenv.h>
#include <inttypes.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <xmmintrin.h>

#include "cpu/cpu.h"

/* ---- shared host symbols (tests/host_syms.c) ---- */
extern unsigned char sagas_gp_buf[];
extern unsigned sagas_gp_n;
extern int sagas_gp_direct;
extern unsigned char* sagas_vmem;

/* ---- random numbers ---- */
static u64 rng_state = 0x9E3779B97F4A7C15ull;
static u64 rnd(void) { /* splitmix64 */
    u64 z = (rng_state += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}
static u32 rnd32(void) { return (u32)rnd(); }
static u32 below(u32 n) { return (u32)(rnd() % n); }
static bool chance(u32 percent) { return below(100) < percent; }
static f64 dbits(u64 b) { f64 d; memcpy(&d, &b, 8); return d; }
static u64 bitsd(f64 d) { u64 b; memcpy(&b, &d, 8); return b; }

/* Operand values weighted toward the cases FP code gets wrong: specials, denormals (double and single), values just
   around the single range, integers, halves, near-ties and plain random bits. */
static f64 rnd_f64(void) {
    const u64 sign = (rnd() & 1) ? 0x8000000000000000ull : 0;
    switch (below(16)) {
    case 0: return dbits(rnd());
    case 1: return dbits(sign | (rnd() & 0x000FFFFFFFFFFFFFull));                      /* double denormal */
    case 2: { const u64 sp[] = {0, 0x7FF0000000000000ull, 0x7FF8000000000000ull, 0x7FF0000000000001ull,
                                0x7FF4000000000000ull, 0x0010000000000000ull, 0x7FEFFFFFFFFFFFFFull,
                                0x47EFFFFFE0000000ull, 0x3810000000000000ull, 0x380FFFFFFFFFFFFFull,
                                0x36A0000000000000ull, 0x3FF0000000000000ull, 0x41E0000000000000ull,
                                0xC1E0000000000000ull, 0x41DFFFFFFFC00000ull, 0x3FE0000000000000ull};
              u64 b = sp[below(16)] | sign;
              if ((b & 0x7FF0000000000000ull) == 0x7FF0000000000000ull && (b & 0x000FFFFFFFFFFFFFull) && chance(50))
                  b |= rnd() & 0x0007FFFFFFFFFFFFull; /* NaN payloads, quiet or signalling */
              return dbits(b); }
    case 3: { f32 f; u32 b = rnd32(); memcpy(&f, &b, 4); return (f64)f; }                   /* any single */
    case 4: { f32 f; u32 b = (rnd32() & 0x807FFFFFu); memcpy(&f, &b, 4); return (f64)f; }   /* single denormal */
    case 5: return dbits(sign | ((u64)(873 + below(40)) << 52) | (rnd() & 0x000FFFFFFFFFFFFFull)); /* near single min */
    case 6: return dbits(sign | ((u64)(1120 + below(16)) << 52) | (rnd() & 0x000FFFFFFFFFFFFFull)); /* near single max */
    case 7: return (f64)(s32)rnd32() / (f64)(1u << below(8));
    case 8: return (f64)((s64)(rnd() % 4000001) - 2000000) * 0.5;
    case 9: return ldexp((f64)((s64)(rnd() % 2001) - 1000), (int)below(80) - 40);
    case 10: return dbits(sign | ((u64)(1023 + below(64) - 32) << 52) | (rnd() & 0x000FFFFFFFFFFFFFull));
    case 11: return dbits(sign | ((u64)(1023 + below(64) - 32) << 52) | ((rnd() & 0x000FFFFFE0000000ull) | 0x10000000ull));
    case 12: return dbits(sign | ((u64)(1023 + below(64) - 32) << 52) | (rnd() & 0x000FFFFFF0000000ull));
    case 13: { f32 f; u32 b = rnd32() & 0xC0FFFFFFu; memcpy(&f, &b, 4); return (f64)f; }
    case 14: return dbits(sign | ((u64)(below(2047)) << 52) | (rnd() & 0x000FFFFFFFFFFFFFull));
    default: return (f64)(s32)(rnd32() % 200001) - 100000.0;
    }
}

/* FPSCR: random sticky/status bits, any rounding mode, NI sometimes, enables sometimes */
static u32 rnd_fpscr(void) {
    u32 v = chance(30) ? 0 : (rnd32() & 0xFFFFFF00u);
    v |= below(4);
    if (chance(20)) v |= NIMBUS_FPSCR_NI;
    if (chance(25)) v |= rnd32() & 0xF8u; /* VE OE UE ZE XE */
    return v;
}

/* ---- guest memory windows ---- */
#define RAM_HOST ((u8*)(uintptr_t)NIMBUS_FIXED_RAM_BASE)
#define RAM_SIZE GC_MAIN_RAM_SIZE
#define WIN_LO 0x00001000u /* RAM offsets the cases touch */
#define WIN_HI 0x00002000u
#define TAIL 0x100u       /* the last bytes of RAM and MEM2, for accesses that straddle the end */
#define TAIL_LO (RAM_SIZE - TAIL)
#define M2HEAD 0x400u
#define MEM2_SIZE 0x00100000u
static u8* mem2_host;
static void fill(u8* p, u32 n) { for (u32 i = 0; i < n; i += 8) { const u64 r = rnd(); memcpy(p + i, &r, 8); } }
static void windows_fill(void) {
    fill(RAM_HOST + WIN_LO, WIN_HI - WIN_LO);
    fill(RAM_HOST + TAIL_LO, TAIL);
    fill(mem2_host, M2HEAD);
    fill(mem2_host + MEM2_SIZE - TAIL, TAIL);
}
static void windows_save(u8* a, u8* b, u8* c, u8* d) {
    memcpy(a, RAM_HOST + WIN_LO, WIN_HI - WIN_LO);
    memcpy(b, RAM_HOST + TAIL_LO, TAIL);
    memcpy(c, mem2_host, M2HEAD);
    memcpy(d, mem2_host + MEM2_SIZE - TAIL, TAIL);
}
static void windows_load(const u8* a, const u8* b, const u8* c, const u8* d) {
    memcpy(RAM_HOST + WIN_LO, a, WIN_HI - WIN_LO);
    memcpy(RAM_HOST + TAIL_LO, b, TAIL);
    memcpy(mem2_host, c, M2HEAD);
    memcpy(mem2_host + MEM2_SIZE - TAIL, d, TAIL);
}
/* a guest address in one of the windows, or MMIO / unmapped / VMEM / straddling an end */
static u32 rnd_ea(u32 align) {
    u32 ea;
    switch (below(10)) {
    case 0: case 1: case 2: case 3: ea = GC_RAM_BASE + WIN_LO + below(WIN_HI - WIN_LO - 160); break;
    case 4: ea = GC_RAM_UNCACHED + WIN_LO + below(WIN_HI - WIN_LO - 160); break;
    case 5: ea = GC_RAM_BASE + RAM_SIZE - 1 - below(40); break;
    case 6: ea = WII_MEM2_BASE + below(M2HEAD - 160); break;
    case 7: ea = (chance(50) ? WII_MEM2_UNCACHED : WII_MEM2_BASE) + MEM2_SIZE - 1 - below(40); break;
    case 8: { const u32 io[] = {0xCC008000u, 0xCC003000u, 0xCC006400u, 0xCD000000u, 0x7E000000u, 0xE0000000u, 0x00000100u, 0xFFF00000u};
              ea = io[below(8)] + below(64); break; }
    default:
        ea = rnd32();
        /* keep stray addresses that land in RAM or MEM2 inside the compared windows */
        if (((ea & ~0x40000000u) - GC_RAM_BASE) < RAM_SIZE) ea = (ea & 0xC0000000u) + WIN_LO + below(WIN_HI - WIN_LO - 160);
        else if (((ea & ~0x40000000u) - WII_MEM2_BASE) < MEM2_SIZE) ea = (ea & 0xD0000000u) + below(M2HEAD - 160);
        break;
    }
    if (align > 1 && chance(85)) ea &= ~(align - 1);
    return ea;
}

/* ---- hooks: deterministic answers, every call logged ---- */
typedef struct { u32 kind, a, b; u64 c; } HookCall;
static HookCall hook_log[64];
static int hook_n;
static u64 hook_seed;
static void hook_note(u32 kind, u32 a, u32 b, u64 c) {
    if (hook_n < 64) hook_log[hook_n] = (HookCall){kind, a, b, c};
    hook_n++;
}
static u64 hook_answer(u32 a, u32 b) { u64 h = hook_seed ^ ((u64)a << 17) ^ b; h *= 0x9E3779B97F4A7C15ull; return h ^ (h >> 29); }
static u64 h_ext_read(CPUState* c, u32 ea, u8 size) { (void)c; hook_note(1, ea, size, 0); return hook_answer(ea, size); }
static void h_ext_write(CPUState* c, u32 ea, u64 v, u8 size) { (void)c; hook_note(2, ea, size, v); }
static u32 h_read32(CPUState* c, u32 ea, u8 rid) { (void)c; hook_note(3, ea, rid, 0); return (u32)hook_answer(ea, rid); }
static void h_write32(CPUState* c, u32 ea, u32 v, u8 rid) { (void)c; hook_note(4, ea, rid, v); }
static void h_fallback(CPUState* c, u32 raw, u32 cia) { (void)c; hook_note(5, raw, cia, 0); }
static bool h_host_call(CPUState* c, u32 address) {
    hook_note(6, address, c->external_addr, ((u64)c->external_value << 8) | c->external_rid);
    const u64 h = hook_answer(address, c->external_addr);
    if (address == PPC_HOST_CALL_NATIVE_REGION_QUERY && (h & 1)) c->external_rid = PPC_NATIVE_REGION_QUERY_HANDLED;
    return (h >> 1) & 1;
}
static u32 h_spr_read(CPUState* c, u16 spr, u32 cia) { (void)c; hook_note(7, spr, cia, 0); return (u32)hook_answer(spr, cia); }
static void h_spr_write(CPUState* c, u16 spr, u32 v, u32 cia) { (void)c; hook_note(8, spr, cia, v); }
static void h_cache(CPUState* c, u8 op, u32 ea, u32 cia) { (void)c; hook_note(9, op, ea, cia); }
static void h_journal(u32 off, u32 size, void* user) { (void)user; hook_note(10, off, size, 0); }

/* ---- one runtime ---- */
#define RUNTIME_SYMBOLS(X)                                                                                              \
    X(u64, ppc_mem_read64_slow, (CPUState*, u32)) X(u32, ppc_mem_read32_slow, (CPUState*, u32))                        \
    X(u16, ppc_mem_read16_slow, (CPUState*, u32)) X(u8, ppc_mem_read8_slow, (CPUState*, u32))                          \
    X(void, ppc_mem_write64_slow, (CPUState*, u32, u64)) X(void, ppc_mem_write32_slow, (CPUState*, u32, u32))          \
    X(void, ppc_mem_write16_slow, (CPUState*, u32, u16)) X(void, ppc_mem_write8_slow, (CPUState*, u32, u8))            \
    X(void, ppc_set_mem_write_journal, (PPCMemWriteJournal, void*)) X(void, cpu_reset, (CPUState*))                    \
    X(f64, ppc_approx_reciprocal, (f64)) X(f64, ppc_approx_rsqrt, (f64))                                                \
    X(bool, ppc_fres, (CPUState*, f64, f64*)) X(bool, ppc_frsqrte, (CPUState*, f64, f64*))                              \
    X(void, ppc_ps_res, (CPUState*, f64, f64, f64*, f64*)) X(void, ppc_ps_rsqrte, (CPUState*, f64, f64, f64*, f64*))    \
    X(bool, ppc_fma_slow, (CPUState*, f64, f64, f64, bool, bool, bool, f64*))                                           \
    X(bool, ppc_fctiw, (CPUState*, f64, bool, u64*)) X(void, ppc_fcmp_slow, (CPUState*, u8, f64, f64, bool))           \
    X(void, ppc_fadds_slow, (CPUState*, u8, u8, u8)) X(void, ppc_fsubs_slow, (CPUState*, u8, u8, u8))                  \
    X(void, ppc_fmuls_slow, (CPUState*, u8, u8, u8)) X(void, ppc_fdivs, (CPUState*, u8, u8, u8))                       \
    X(void, ppc_fadd, (CPUState*, u8, u8, u8)) X(void, ppc_fsub, (CPUState*, u8, u8, u8))                              \
    X(void, ppc_fmul, (CPUState*, u8, u8, u8)) X(void, ppc_fdiv, (CPUState*, u8, u8, u8))                              \
    X(void, ppc_frsp, (CPUState*, u8, u8)) X(void, ppc_ps_add_op, (CPUState*, u8, u8, u8))                             \
    X(void, ppc_ps_sub_op, (CPUState*, u8, u8, u8)) X(void, ppc_ps_mul_op, (CPUState*, u8, u8, u8))                    \
    X(void, ppc_ps_div_op, (CPUState*, u8, u8, u8)) X(void, ppc_ps_madd_op, (CPUState*, u8, u8, u8, u8, bool, bool))   \
    X(void, ppc_ps_madds0, (CPUState*, u8, u8, u8, u8)) X(void, ppc_ps_madds1, (CPUState*, u8, u8, u8, u8))            \
    X(void, ppc_ps_sum0, (CPUState*, u8, u8, u8, u8)) X(void, ppc_ps_sum1, (CPUState*, u8, u8, u8, u8))                \
    X(void, ppc_ps_muls0, (CPUState*, u8, u8, u8)) X(void, ppc_ps_muls1, (CPUState*, u8, u8, u8))                      \
    X(void, ppc_ps_res_op, (CPUState*, u8, u8)) X(void, ppc_ps_rsqrte_op, (CPUState*, u8, u8))                         \
    X(void, ppc_fpscr_updated, (CPUState*)) X(void, ppc_fpscr_control_updated, (CPUState*))                            \
    X(void, ppc_mtfsb0_op, (CPUState*, u8)) X(void, ppc_mtfsb1_op, (CPUState*, u8))                                    \
    X(void, ppc_set_fp_status_exact, (int)) X(void, ppc_stwcx_op, (CPUState*, u8, u32, u32))                          \
    X(bool, ppc_add_overflowed, (u32, u32, u32)) X(bool, ppc_trap_condition, (u8, u32, u32))                           \
    X(void, ppc_set_xer_ov, (CPUState*, bool)) X(void, ppc_take_exception, (CPUState*, u32, u32, u32, u32))            \
    X(void, ppc_program_exception, (CPUState*, u32, u32)) X(void, ppc_system_call_exception, (CPUState*, u32))         \
    X(void, ppc_dsi_exception, (CPUState*, u32, u32, u32)) X(void, ppc_alignment_exception, (CPUState*, u32, u32))     \
    X(bool, ppc_fp_available, (CPUState*, u32)) X(void, ppc_fallback_instruction, (CPUState*, u32, u32))               \
    X(bool, ppc_host_call, (CPUState*, u32)) X(bool, ppc_native_region_available, (CPUState*, u32, u32))               \
    X(u32, ppc_mftb, (CPUState*, u16, u32)) X(u32, ppc_mfspr, (CPUState*, u16, u32))                                   \
    X(void, ppc_mtspr, (CPUState*, u16, u32, u32)) X(void, ppc_rfi, (CPUState*, u32))                                  \
    X(void, ppc_dcbz_l, (CPUState*, u32, u32)) X(bool, ppc_psq_load, (CPUState*, u8, u32, bool, u8, bool, u32))        \
    X(bool, ppc_psq_store, (CPUState*, u8, u32, bool, u8, bool, u32)) X(u32, ppc_eciwx, (CPUState*, u32, u32))         \
    X(void, ppc_ecowx, (CPUState*, u32, u32, u32)) X(void, ppc_tlbie, (CPUState*, u32, u32))                           \
    X(void, ppc_lswx, (CPUState*, u8, u8, u8, u32)) X(void, ppc_cache_control, (CPUState*, u8, u32, u32))              \
    X(void, ppc_fadds_ool, (CPUState*, u8, u8, u8)) X(void, ppc_fsubs_ool, (CPUState*, u8, u8, u8))                    \
    X(void, ppc_fmuls_ool, (CPUState*, u8, u8, u8)) X(void, ppc_fcmp_ool, (CPUState*, u8, f64, f64, bool))             \
    X(bool, ppc_fma_ool, (CPUState*, f64, f64, f64, bool, bool, bool, f64*))                                            \
    X(void, w_fadds_fast, (CPUState*, u8, u8, u8)) X(void, w_fsubs_fast, (CPUState*, u8, u8, u8))                      \
    X(void, w_fmuls_fast, (CPUState*, u8, u8, u8)) X(void, w_fcmp_fast, (CPUState*, u8, f64, f64, bool))               \
    X(bool, w_fma_fast, (CPUState*, f64, f64, f64, bool, bool, bool, f64*))                                             \
    X(void, w_fadds, (CPUState*, u8, u8, u8)) X(void, w_fsubs, (CPUState*, u8, u8, u8))                                \
    X(void, w_fmuls, (CPUState*, u8, u8, u8)) X(void, w_fcmp, (CPUState*, u8, f64, f64, bool))                         \
    X(bool, w_fma, (CPUState*, f64, f64, f64, bool, bool, bool, f64*)) X(void, w_single_result, (CPUState*, u8, f64))  \
    X(u32, w_classify_f32, (f32)) X(u32, w_classify_f64, (f64)) X(bool, w_fp_available_inline, (CPUState*, u32))       \
    X(bool, w_psq_load_inline, (CPUState*, u8, u32, bool, u8, bool, u32))                                               \
    X(bool, w_psq_store_inline, (CPUState*, u8, u32, bool, u8, bool, u32)) X(u32, w_ram_offset, (u32))                 \
    X(u64, w_mem_read64, (CPUState*, u32)) X(u32, w_mem_read32, (CPUState*, u32))                                      \
    X(u16, w_mem_read16, (CPUState*, u32)) X(u8, w_mem_read8, (CPUState*, u32))                                        \
    X(void, w_mem_write64, (CPUState*, u32, u64)) X(void, w_mem_write32, (CPUState*, u32, u32))                        \
    X(void, w_mem_write16, (CPUState*, u32, u16)) X(void, w_mem_write8, (CPUState*, u32, u8))                          \
    X(void, w_mem_write32_nogp, (CPUState*, u32, u32)) X(u64, w_mem_read64_io, (CPUState*, u32))                       \
    X(u32, w_mem_read32_io, (CPUState*, u32)) X(u16, w_mem_read16_io, (CPUState*, u32))                                \
    X(u8, w_mem_read8_io, (CPUState*, u32)) X(void, w_mem_write64_io, (CPUState*, u32, u64))                           \
    X(void, w_mem_write32_io, (CPUState*, u32, u32)) X(void, w_mem_write16_io, (CPUState*, u32, u16))                  \
    X(void, w_mem_write8_io, (CPUState*, u32, u8))

typedef struct {
    const char* path;
#define FIELD(R, name, args) R(*name) args;
    RUNTIME_SYMBOLS(FIELD)
#undef FIELD
} Runtime;

static f64 va, vb, vc; /* case operands (defined with the case generator below) */
static u32 cia, ea, imm;
static bool fw, fx, fy, fz;

/* A runtime exports either the older spelling (ppc_x, cpu_x) or the Nimbus one (nimbus_ppc_x, nimbus_cpu_x). */
static void* find_symbol(void* h, const char* name) {
    void* p = dlsym(h, name);
    if (p != NULL || (strncmp(name, "ppc_", 4) != 0 && strncmp(name, "cpu_", 4) != 0)) return p;
    char nimbus_name[160];
    snprintf(nimbus_name, sizeof nimbus_name, "nimbus_%s", name);
    return dlsym(h, nimbus_name);
}

static void load_runtime(Runtime* rt, const char* path) {
    void* h = dlopen(path, RTLD_NOW | RTLD_LOCAL | RTLD_DEEPBIND);
    if (!h) { fprintf(stderr, "%s\n", dlerror()); exit(2); }
    rt->path = path;
#define LOOKUP(R, name, args)                                                                                           \
    rt->name = (R(*) args)find_symbol(h, #name);                                                                        \
    if (!rt->name) { fprintf(stderr, "%s: missing %s\n", path, #name); exit(2); }
    RUNTIME_SYMBOLS(LOOKUP)
#undef LOOKUP
}

/* ---- a case: inputs, then the outcome of one run ---- */
typedef struct {
    CPUState cpu;
    u64 ret, out1, out2;
    int fe_round;
    unsigned mxcsr;
    u8 ram[WIN_HI - WIN_LO], tail[TAIL], m2[M2HEAD], m2t[TAIL];
    u64 counter;
    u8 gp[4096 + 64];
    unsigned gp_n;
    HookCall hooks[64];
    int hook_n;
} Outcome;

static CPUState base_cpu;
static u8 in_ram[WIN_HI - WIN_LO], in_tail[TAIL], in_m2[M2HEAD], in_m2t[TAIL];
static u64 store_counter, in_counter;
static long case_no;
static int in_round;
static unsigned in_mxcsr;
static u8 in_gp[4096 + 64];
static unsigned in_gp_n;
static int in_gp_direct;
static bool in_journal;

static void case_inputs(void) {
    CPUState* c = &base_cpu;
    memset(c, 0, sizeof *c);
    for (int i = 0; i < 32; i++) {
        c->gpr[i] = chance(30) ? rnd_ea(4) : rnd32();
        c->fpr[i] = rnd_f64();
        c->ps1[i] = rnd_f64();
    }
    c->pc = rnd32();
    c->lr = rnd32();
    c->ctr = rnd32();
    c->cr = rnd32();
    c->xer = rnd32();
    c->fpscr = rnd_fpscr();
    c->msr = rnd32();
    if (chance(70)) c->msr |= NIMBUS_MSR_FP;
    if (chance(60)) c->msr &= ~NIMBUS_PPC_BIT(17); /* supervisor */
    c->srr0 = rnd32();
    c->srr1 = rnd32();
    c->dar = rnd32();
    c->dsisr = rnd32();
    c->ear = rnd32();
    c->hid2 = rnd32();
    if (chance(80)) c->hid2 |= PPC_HID2_PSE;
    if (chance(70)) c->hid2 |= PPC_HID2_LSQE;
    c->timebase = rnd();
    for (int i = 0; i < 16; i++) c->sr[i] = rnd32();
    for (int i = 0; i < 8; i++) {
        u32 g = rnd32() & 0x3F073F07u;
        if (chance(60)) g = (g & ~0x00070007u) | (u32)(4 + below(4)) | ((u32)(4 + below(4)) << 16);
        if (chance(15)) g &= 0x3F003F00u; /* type 0 */
        c->gqr[i] = g;
    }
    c->exception = chance(50) ? 0 : rnd32();
    c->program_exception = rnd32();
    c->tlb_last_vps = rnd32();
    c->tlb_last_index = rnd32();
    c->tlb_invalidate_count = rnd32();
    c->external_addr = rnd32();
    c->external_value = rnd32();
    c->external_rid = (u8)rnd();
    c->external_read_count = (u8)rnd();
    c->external_write_count = (u8)rnd();
    c->reserve_addr = chance(50) ? rnd_ea(4) : rnd32();
    c->reserve_valid = chance(50);
    for (int k = 0; k < 24; k++) { /* a few established blocks; the rest empty */
        const u32 block = (GC_RAM_BASE + WIN_LO + below(WIN_HI - WIN_LO - 64)) & ~31u, line = chance(70) ? (block >> 5) & 511u : below(512);
        c->locked_cache_tag[line] = chance(85) ? block : rnd32();
        c->locked_cache_valid[line] = chance(80);
    }
    const bool hooks = chance(85);
    c->external_read = hooks ? h_ext_read : NULL;
    c->external_write = hooks ? h_ext_write : NULL;
    c->external_read32 = chance(85) ? h_read32 : NULL;
    c->external_write32 = chance(85) ? h_write32 : NULL;
    c->instruction_fallback = chance(70) ? h_fallback : NULL;
    c->host_call = chance(80) ? h_host_call : NULL;
    c->external_user_data = (void*)(uintptr_t)rnd();
    c->ram = RAM_HOST;
    c->ram_size = RAM_SIZE;
    c->external_pointer = NULL;
    c->downcount = (s64)rnd();
    c->cycle_budget = (s64)rnd();
    c->mem2 = chance(80) ? mem2_host : NULL;
    c->mem2_size = c->mem2 ? MEM2_SIZE : 0;
    c->spr_read = chance(80) ? h_spr_read : NULL;
    c->spr_write = chance(80) ? h_spr_write : NULL;
    c->cache_control = chance(80) ? h_cache : NULL;
    c->ram_write_counter = chance(40) ? &store_counter : NULL;
    in_counter = rnd();
    if ((case_no++ & 15) == 0) windows_fill();
    windows_save(in_ram, in_tail, in_m2, in_m2t);
    /* host FPU: usually what FPSCR says, sometimes something else */
    const int modes[4] = {FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD};
    in_round = modes[chance(80) ? (c->fpscr & 3u) : below(4)];
    in_mxcsr = (_mm_getcsr() & ~0x8040u & ~0x6000u) | (((c->fpscr & NIMBUS_FPSCR_NI) ? (chance(85) ? 0x8040u : 0) : (chance(5) ? 0x8040u : 0)));
    in_gp_direct = chance(50);
    in_gp_n = chance(70) ? below(4096) : 4096 - below(12);
    for (unsigned i = 0; i < sizeof in_gp; i++) in_gp[i] = (u8)rnd();
    in_journal = chance(30);
    hook_seed = rnd();
}

typedef u64 (*CaseFn)(const Runtime* rt, CPUState* c, u64* out1, u64* out2);

static void run_case(const Runtime* rt, CaseFn fn, Outcome* o) {
    memcpy(&o->cpu, &base_cpu, sizeof base_cpu);
    windows_load(in_ram, in_tail, in_m2, in_m2t);
    store_counter = in_counter;
    memcpy(sagas_gp_buf, in_gp, sizeof in_gp);
    sagas_gp_n = in_gp_n;
    sagas_gp_direct = in_gp_direct;
    hook_n = 0;
    rt->ppc_set_mem_write_journal(in_journal ? h_journal : NULL, NULL);
    fesetround(in_round);
    _mm_setcsr(in_mxcsr);
    o->out1 = o->out2 = 0;
    o->ret = fn(rt, &o->cpu, &o->out1, &o->out2);
    o->fe_round = fegetround();
    o->mxcsr = _mm_getcsr() & ~0x3Fu; /* control bits only */
    _mm_setcsr(in_mxcsr);
    fesetround(FE_TONEAREST);
    windows_save(o->ram, o->tail, o->m2, o->m2t);
    o->counter = store_counter;
    memcpy(o->gp, sagas_gp_buf, sizeof o->gp);
    o->gp_n = sagas_gp_n;
    o->hook_n = hook_n;
    memcpy(o->hooks, hook_log, sizeof hook_log);
}

static const char* first_cpu_diff(const CPUState* a, const CPUState* b, char* buf) {
    const u8 *pa = (const u8*)a, *pb = (const u8*)b;
    for (size_t i = 0; i < sizeof *a; i++)
        if (pa[i] != pb[i]) {
            const size_t fpr = offsetof(CPUState, fpr), ps1 = offsetof(CPUState, ps1);
            if (i >= fpr && i < fpr + 256) sprintf(buf, "fpr[%zu] %016" PRIx64 " vs %016" PRIx64, (i - fpr) / 8, bitsd(a->fpr[(i - fpr) / 8]), bitsd(b->fpr[(i - fpr) / 8]));
            else if (i >= ps1 && i < ps1 + 256) sprintf(buf, "ps1[%zu] %016" PRIx64 " vs %016" PRIx64, (i - ps1) / 8, bitsd(a->ps1[(i - ps1) / 8]), bitsd(b->ps1[(i - ps1) / 8]));
            else if (i >= offsetof(CPUState, fpscr) && i < offsetof(CPUState, fpscr) + 4) sprintf(buf, "fpscr %08x vs %08x", a->fpscr, b->fpscr);
            else sprintf(buf, "CPUState byte %zu", i);
            return buf;
        }
    return NULL;
}

static bool compare(const char* test, long n, const Outcome* a, const Outcome* b) {
    char buf[160];
    const char* what = NULL;
    if (a->ret != b->ret) { sprintf(buf, "return %016" PRIx64 " vs %016" PRIx64, a->ret, b->ret); what = buf; }
    else if (a->out1 != b->out1) { sprintf(buf, "out1 %016" PRIx64 " vs %016" PRIx64, a->out1, b->out1); what = buf; }
    else if (a->out2 != b->out2) { sprintf(buf, "out2 %016" PRIx64 " vs %016" PRIx64, a->out2, b->out2); what = buf; }
    else if ((what = first_cpu_diff(&a->cpu, &b->cpu, buf))) {}
    else if (memcmp(a->ram, b->ram, sizeof a->ram) || memcmp(a->tail, b->tail, sizeof a->tail)) what = "guest RAM";
    else if (memcmp(a->m2, b->m2, sizeof a->m2) || memcmp(a->m2t, b->m2t, sizeof a->m2t)) what = "MEM2";
    else if (a->counter != b->counter) what = "RAM store counter";
    else if (a->gp_n != b->gp_n || memcmp(a->gp, b->gp, sizeof a->gp)) what = "gather pipe";
    else if (a->fe_round != b->fe_round || a->mxcsr != b->mxcsr) { sprintf(buf, "host FPU %d/%x vs %d/%x", a->fe_round, a->mxcsr, b->fe_round, b->mxcsr); what = buf; }
    else if (a->hook_n != b->hook_n || memcmp(a->hooks, b->hooks, sizeof(HookCall) * (size_t)(a->hook_n < 64 ? a->hook_n : 64))) what = "hook calls";
    if (!what) return true;
    printf("MISMATCH %s case %ld: %s (fpscr in %08x, rounding %d, mxcsr %04x; va %016" PRIx64 " vb %016" PRIx64 " vc %016" PRIx64 ")\n",
           test, n, what, base_cpu.fpscr, in_round, in_mxcsr, bitsd(va), bitsd(vb), bitsd(vc));
    printf("  operands: imm %08x ea %08x cia %08x w %d x %d y %d z %d; hid2 %08x msr %08x gqr[imm>>4&7] %08x\n", imm, ea, cia, fw, fx, fy, fz,
           base_cpu.hid2, base_cpu.msr, base_cpu.gqr[(imm >> 4) & 7]);
    return false;
}

/* ---- the cases ---- */
static u8 ra, rb, rc, rd; /* register operands for this case */
static u32 cia, ea, imm;
static bool fw, fx, fy, fz;
static f64 va, vb, vc;
static void case_operands(void) {
    ra = below(32); rb = below(32); rc = below(32); rd = chance(15) ? ra : below(32);
    cia = rnd32() & ~3u;
    ea = rnd_ea(chance(50) ? 4 : 1);
    imm = rnd32();
    fw = chance(50); fx = chance(50); fy = chance(50); fz = chance(50);
    va = rnd_f64(); vb = rnd_f64(); vc = rnd_f64();
    if (chance(20)) { /* an fma whose double result is (nearly) a single-rounding tie */
        f32 a32 = (f32)va, c32 = (f32)vc;
        const u64 t = (bitsd(vb) & ~0x1FFFFFFFull) | 0x10000000ull;
        va = a32; vc = c32; vb = dbits(t) - (f64)a32 * (f64)c32;
    }
}

#define CASE(name) static u64 name(const Runtime* rt, CPUState* c, u64* o1, u64* o2)
#define UNUSED (void)o1; (void)o2
CASE(t_read_slow) { UNUSED; switch (imm & 3) { case 0: return rt->ppc_mem_read8_slow(c, ea); case 1: return rt->ppc_mem_read16_slow(c, ea); case 2: return rt->ppc_mem_read32_slow(c, ea); default: return rt->ppc_mem_read64_slow(c, ea); } }
CASE(t_write_slow) { UNUSED; const u64 v = rnd(); switch (imm & 3) { case 0: rt->ppc_mem_write8_slow(c, ea, (u8)v); break; case 1: rt->ppc_mem_write16_slow(c, ea, (u16)v); break; case 2: rt->ppc_mem_write32_slow(c, ea, (u32)v); break; default: rt->ppc_mem_write64_slow(c, ea, v); } return 0; }
CASE(t_read_inline) { UNUSED; switch (imm & 7) { case 0: return rt->w_mem_read8(c, ea); case 1: return rt->w_mem_read16(c, ea); case 2: return rt->w_mem_read32(c, ea); case 3: return rt->w_mem_read64(c, ea);
                                                 case 4: return rt->w_mem_read8_io(c, ea); case 5: return rt->w_mem_read16_io(c, ea); case 6: return rt->w_mem_read32_io(c, ea); default: return rt->w_mem_read64_io(c, ea); } }
CASE(t_write_inline) { UNUSED; const u64 v = (u64)imm * 0x9E3779B97F4A7C15ull; switch ((imm >> 3) % 9) { case 0: rt->w_mem_write8(c, ea, (u8)v); break; case 1: rt->w_mem_write16(c, ea, (u16)v); break; case 2: rt->w_mem_write32(c, ea, (u32)v); break; case 3: rt->w_mem_write64(c, ea, v); break;
                       case 4: rt->w_mem_write8_io(c, ea, (u8)v); break; case 5: rt->w_mem_write16_io(c, ea, (u16)v); break; case 6: rt->w_mem_write32_io(c, ea, (u32)v); break; case 7: rt->w_mem_write64_io(c, ea, v); break; default: rt->w_mem_write32_nogp(c, ea, (u32)v); } return rt->w_ram_offset(ea); }
CASE(t_reset) { UNUSED; rt->cpu_reset(c); return 0; }
CASE(t_estimates) { *o1 = bitsd(rt->ppc_approx_reciprocal(va)); *o2 = bitsd(rt->ppc_approx_rsqrt(va)); return bitsd(rt->ppc_approx_rsqrt(fabs(vb))); }
CASE(t_fres) { f64 r = 0; const bool ok = imm & 1 ? rt->ppc_fres(c, va, &r) : rt->ppc_frsqrte(c, va, &r); *o1 = bitsd(r); (void)o2; return ok; }
CASE(t_ps_est) { f64 x = 0, y = 0; if (imm & 1) rt->ppc_ps_res(c, va, vb, &x, &y); else rt->ppc_ps_rsqrte(c, va, vb, &x, &y); *o1 = bitsd(x); *o2 = bitsd(y); return 0; }
CASE(t_ps_est_op) { UNUSED; if (imm & 1) rt->ppc_ps_res_op(c, rd, rb); else rt->ppc_ps_rsqrte_op(c, rd, rb); return 0; }
CASE(t_fma_slow) { f64 r = 0; const bool ok = rt->ppc_fma_slow(c, va, vc, vb, fw, fx, fy, &r); *o1 = bitsd(r); (void)o2; return ok; }
CASE(t_fma_fast) { f64 r = 0; const bool ok = rt->w_fma_fast(c, va, vc, vb, fw, fx, fy, &r); *o1 = bitsd(r); (void)o2; return ok; }
CASE(t_fma_ool) { f64 r = 0; rt->ppc_set_fp_status_exact(!fz); const bool ok = rt->ppc_fma_ool(c, va, vc, vb, fw, fx, fy, &r); rt->ppc_set_fp_status_exact(1); *o1 = bitsd(r); (void)o2; return ok; }
CASE(t_fma_hdr) { f64 r = 0; const bool ok = rt->w_fma(c, va, vc, vb, fw, fx, fy, &r); *o1 = bitsd(r); (void)o2; return ok; }
CASE(t_fctiw) { u64 r = 0; const bool ok = rt->ppc_fctiw(c, va, fw, &r); *o1 = r; (void)o2; return ok; }
CASE(t_fcmp) { UNUSED; switch (imm % 4) { case 0: rt->ppc_fcmp_slow(c, rd & 7, va, vb, fw); break; case 1: rt->w_fcmp_fast(c, rd & 7, va, vb, fw); break; case 2: rt->ppc_fcmp_ool(c, rd & 7, va, vb, fw); break; default: rt->w_fcmp(c, rd & 7, va, vb, fw); } return 0; }
CASE(t_arith_slow) { UNUSED; switch (imm % 9) { case 0: rt->ppc_fadds_slow(c, rd, ra, rb); break; case 1: rt->ppc_fsubs_slow(c, rd, ra, rb); break; case 2: rt->ppc_fmuls_slow(c, rd, ra, rc); break; case 3: rt->ppc_fdivs(c, rd, ra, rb); break;
                                       case 4: rt->ppc_fadd(c, rd, ra, rb); break; case 5: rt->ppc_fsub(c, rd, ra, rb); break; case 6: rt->ppc_fmul(c, rd, ra, rc); break; case 7: rt->ppc_fdiv(c, rd, ra, rb); break; default: rt->ppc_frsp(c, rd, rb); } return 0; }
CASE(t_arith_fast) { UNUSED; rt->ppc_set_fp_status_exact(!fz); switch (imm % 10) { case 0: rt->w_fadds_fast(c, rd, ra, rb); break; case 1: rt->w_fsubs_fast(c, rd, ra, rb); break; case 2: rt->w_fmuls_fast(c, rd, ra, rc); break;
                                       case 3: rt->ppc_fadds_ool(c, rd, ra, rb); break; case 4: rt->ppc_fsubs_ool(c, rd, ra, rb); break; case 5: rt->ppc_fmuls_ool(c, rd, ra, rc); break;
                                       case 6: rt->w_fadds(c, rd, ra, rb); break; case 7: rt->w_fsubs(c, rd, ra, rb); break; case 8: rt->w_fmuls(c, rd, ra, rc); break; default: rt->w_single_result(c, rd, va); } rt->ppc_set_fp_status_exact(1); return 0; }
CASE(t_classify) { *o1 = rt->w_classify_f64(va); *o2 = rt->w_classify_f32((f32)vb); (void)c; return 0; }
CASE(t_paired) { UNUSED; switch (imm % 12) { case 0: rt->ppc_ps_add_op(c, rd, ra, rb); break; case 1: rt->ppc_ps_sub_op(c, rd, ra, rb); break; case 2: rt->ppc_ps_mul_op(c, rd, ra, rc); break; case 3: rt->ppc_ps_div_op(c, rd, ra, rb); break;
                                   case 4: rt->ppc_ps_madd_op(c, rd, ra, rc, rb, fx, fy); break; case 5: rt->ppc_ps_madds0(c, rd, ra, rc, rb); break; case 6: rt->ppc_ps_madds1(c, rd, ra, rc, rb); break;
                                   case 7: rt->ppc_ps_sum0(c, rd, ra, rc, rb); break; case 8: rt->ppc_ps_sum1(c, rd, ra, rc, rb); break; case 9: rt->ppc_ps_muls0(c, rd, ra, rc); break; case 10: rt->ppc_ps_muls1(c, rd, ra, rc); break;
                                   default: rt->ppc_ps_madd_op(c, rd, ra, rc, rb, fx, !fy); } return 0; }
CASE(t_paired_tie) { /* paired multiply-adds with near-tie lane values */
    UNUSED; c->fpr[ra] = va; c->fpr[rc] = vc; c->fpr[rb] = vb; c->ps1[ra] = (f64)(f32)vb; c->ps1[rc] = (f64)(f32)va; c->ps1[rb] = va * 0.25;
    switch (imm % 3) { case 0: rt->ppc_ps_madd_op(c, rd, ra, rc, rb, fx, fy); break; case 1: rt->ppc_ps_madds0(c, rd, ra, rc, rb); break; default: rt->ppc_ps_madds1(c, rd, ra, rc, rb); } return 0; }
CASE(t_fpscr) { UNUSED; switch (imm % 4) { case 0: rt->ppc_fpscr_updated(c); break; case 1: rt->ppc_fpscr_control_updated(c); break; case 2: rt->ppc_mtfsb0_op(c, (u8)(imm >> 8) & 31); break; default: rt->ppc_mtfsb1_op(c, (u8)(imm >> 8) & 31); } return 0; }
CASE(t_psq) { UNUSED; const u8 g = (u8)(imm >> 4); switch (imm % 4) { case 0: return rt->ppc_psq_load(c, rd, ea, fw, g, fx, cia); case 1: return rt->ppc_psq_store(c, rd, ea, fw, g, fx, cia);
                                              case 2: return rt->w_psq_load_inline(c, rd, ea, fw, g, fx, cia); default: return rt->w_psq_store_inline(c, rd, ea, fw, g, fx, cia); } }
CASE(t_integer) { UNUSED; switch (imm % 6) { case 0: return rt->ppc_add_overflowed(c->gpr[ra], c->gpr[rb], c->gpr[ra] + c->gpr[rb] + (imm >> 31));
                                                  case 1: return rt->ppc_trap_condition((u8)(imm >> 8) & 31, c->gpr[ra], chance(30) ? c->gpr[ra] : c->gpr[rb]);
                                                  case 2: rt->ppc_set_xer_ov(c, fw); return 0; case 3: rt->ppc_stwcx_op(c, rd, chance(30) ? c->reserve_addr : ea, cia); return 0;
                                                  case 4: c->xer = (c->xer & ~0x7Fu) | below(chance(10) ? 128 : 40); rt->ppc_lswx(c, rd, ra, rb, cia); return 0;
                                                  default: rt->ppc_dcbz_l(c, chance(40) ? c->locked_cache_tag[below(512)] : ea, cia); return 0; } }
CASE(t_exceptions) { UNUSED; switch (imm % 10) { case 0: rt->ppc_take_exception(c, 1u << below(6), (below(13)) << 8, cia, rnd32()); return 0; case 1: rt->ppc_program_exception(c, NIMBUS_PPC_BIT(11 + below(4)), cia); return 0;
                                                       case 2: rt->ppc_system_call_exception(c, cia); return 0; case 3: rt->ppc_dsi_exception(c, ea, cia, rnd32()); return 0; case 4: rt->ppc_alignment_exception(c, ea, cia); return 0;
                                                       case 5: return rt->ppc_fp_available(c, cia); case 6: return rt->w_fp_available_inline(c, cia); case 7: rt->ppc_fallback_instruction(c, rnd32(), cia); return 0;
                                                       case 8: rt->ppc_rfi(c, cia); return 0; default: return rt->ppc_host_call(c, chance(50) ? PPC_HOST_CALL_NATIVE_REGION_QUERY : rnd32()); } }
CASE(t_system) { UNUSED; const u16 spr = chance(70) ? (u16)below(1024) : (u16)((const u16[]){1, 8, 9, 18, 19, 22, 25, 26, 27, 268, 269, 272, 282, 284, 285, 287, 528, 543, 912, 919, 920, 921, 936, 952, 1008, 1017, 1019, 1022, 1023, 1024})[below(30)];
                                    switch (imm % 9) { case 0: return rt->ppc_mfspr(c, spr, cia); case 1: rt->ppc_mtspr(c, spr, rnd32(), cia); return 0; case 2: return rt->ppc_mftb(c, (u16)(chance(60) ? 268 + below(2) : below(1024)), cia);
                                                       case 3: return rt->ppc_eciwx(c, ea, cia); case 4: rt->ppc_ecowx(c, ea, rnd32(), cia); return 0; case 5: rt->ppc_tlbie(c, ea, cia); return 0;
                                                       case 6: rt->ppc_cache_control(c, (u8)below(4), ea, cia); return 0; case 7: return rt->ppc_native_region_available(c, ea, ea + below(4096));
                                                       default: rt->ppc_native_region_available(NULL, ea, ea); return 0; } }

typedef struct { const char* name; CaseFn fn; } Test;
static const Test tests[] = {
    {"read_slow", t_read_slow}, {"write_slow", t_write_slow}, {"read_inline", t_read_inline}, {"write_inline", t_write_inline},
    {"reset", t_reset}, {"estimates", t_estimates}, {"fres/frsqrte", t_fres}, {"ps_res/ps_rsqrte", t_ps_est},
    {"ps_res_op/ps_rsqrte_op", t_ps_est_op}, {"fma_slow", t_fma_slow}, {"fma_fast", t_fma_fast}, {"fma_ool", t_fma_ool},
    {"fma_header", t_fma_hdr}, {"fctiw", t_fctiw}, {"fcmp", t_fcmp}, {"arith_slow", t_arith_slow}, {"arith_fast", t_arith_fast},
    {"classify", t_classify}, {"paired", t_paired}, {"paired_tie", t_paired_tie}, {"fpscr", t_fpscr}, {"psq", t_psq},
    {"integer", t_integer}, {"exceptions", t_exceptions}, {"system", t_system},
};

/* exhaustive pass over the estimate units: every index, both exponent parities, a spread of exponents */
static bool exhaustive_estimates(const Runtime* A, const Runtime* B) {
    long n = 0;
    for (u32 e = 0; e < 2047; e += (e < 4 || e > 2040 || (e > 890 && e < 1160)) ? 1 : 37)
        for (u32 i = 0; i < 32768; i++) {
            const u64 bits = ((u64)e << 52) | ((u64)i << 37) | (rnd() & 0x1FFFFFFFFFull);
            const f64 v = dbits(bits), w = dbits(bits | 0x8000000000000000ull);
            if (bitsd(A->ppc_approx_rsqrt(v)) != bitsd(B->ppc_approx_rsqrt(v)) ||
                bitsd(A->ppc_approx_reciprocal(v)) != bitsd(B->ppc_approx_reciprocal(v)) ||
                bitsd(A->ppc_approx_reciprocal(w)) != bitsd(B->ppc_approx_reciprocal(w)) ||
                bitsd(A->ppc_approx_rsqrt(w)) != bitsd(B->ppc_approx_rsqrt(w))) {
                printf("MISMATCH estimates exhaustive: input %016" PRIx64 "\n", bits);
                return false;
            }
            n++;
        }
    printf("  %-24s %10ld inputs  ok\n", "estimates (exhaustive)", n * 4);
    return true;
}

int main(int argc, char** argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: %s REFERENCE.so CANDIDATE.so [cases-per-test] [seed]\n", argv[0]);
        return 2;
    }
    const long cases = argc > 3 ? atol(argv[3]) : 100000;
    if (argc > 4) rng_state = strtoull(argv[4], NULL, 0);
    if (mmap(RAM_HOST, RAM_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != RAM_HOST) {
        perror("map guest RAM");
        return 2;
    }
    mem2_host = calloc(1, MEM2_SIZE);
    static Runtime A, B;
    load_runtime(&A, argv[1]);
    load_runtime(&B, argv[2]);
    static Outcome oa, ob;
    bool ok = exhaustive_estimates(&A, &B);
    for (size_t t = 0; ok && t < sizeof tests / sizeof tests[0]; t++) {
        for (long n = 0; n < cases; n++) {
            case_inputs();
            case_operands();
            const u64 save = rng_state;
            run_case(&A, tests[t].fn, &oa);
            rng_state = save; /* a case that draws more randomness draws the same in both runs */
            run_case(&B, tests[t].fn, &ob);
            if (!compare(tests[t].name, n, &oa, &ob)) { ok = false; break; }
        }
        if (ok) printf("  %-24s %10ld cases   ok\n", tests[t].name, cases);
    }
    printf(ok ? "ALL EXACT\n" : "FAILED\n");
    return ok ? 0 : 1;
}
