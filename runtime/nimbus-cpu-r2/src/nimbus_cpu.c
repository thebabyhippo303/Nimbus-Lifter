// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* nimbus_cpu.c - the out-of-line half of the Nimbus CPU runtime: guest-memory slow paths, exceptions, special-purpose
 * registers, storage instructions, the FPU (FPSCR upkeep, rounding, NaN rules, estimates) and paired singles, as the
 * Gekko defines them (IBM PowerPC 750CL User's Manual; PowerPC Microprocessor Family: The Programming Environments).
 *
 * Accesses this file makes itself (quantized loads/stores, lswx, dcbz_l, stwcx.) reach main RAM through cpu->ram and
 * fall back to the complete slow paths; they never use the fastmem window.
 */
#include "nimbus_cpu.h"

#include <fenv.h>
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__x86_64__)
#include <xmmintrin.h>
#endif

/* ==== register fields ================================================================================================ */
/* A run of bits first..last in the manual's MSB-first numbering. */
#define PPC_BITS(first, last) ((0xFFFFFFFFu >> (first)) & (0xFFFFFFFFu << (31 - (last))))

/* MSR bit numbers */
enum { MSRB_POW = 13, MSRB_ILE = 15, MSRB_EE = 16, MSRB_PR = 17, MSRB_FP = 18, MSRB_ME = 19, MSRB_FE0 = 20,
       MSRB_SE = 21, MSRB_BE = 22, MSRB_FE1 = 23, MSRB_IP = 25, MSRB_IR = 26, MSRB_DR = 27, MSRB_PM = 29,
       MSRB_RI = 30, MSRB_LE = 31 };
#define MSR(field) NIMBUS_PPC_BIT(MSRB_##field)
/* SRR1 saves, and rfi restores, MSR bits 0, 5-9 and 16-31. */
#define MSR_SRR1_BITS (PPC_BITS(0, 0) | PPC_BITS(5, 9) | PPC_BITS(16, 31))
/* An exception leaves ILE, ME and IP (and the reserved bits) alone and clears the rest of the defined bits; LE then
   takes ILE's value, and a machine check also clears ME. */
#define MSR_KEPT_ON_EXCEPTION                                                                                           \
    ~(MSR(POW) | MSR(EE) | MSR(PR) | MSR(FP) | MSR(FE0) | MSR(SE) | MSR(BE) | MSR(FE1) | MSR(IR) | MSR(DR) |          \
      MSR(PM) | MSR(RI) | MSR(LE))

/* FPSCR bit numbers */
enum { FPB_FX = 0, FPB_ZX = 5, FPB_XX = 6, FPB_VXSNAN = 7, FPB_VXISI = 8, FPB_VXIDI = 9, FPB_VXZDZ = 10,
       FPB_VXIMZ = 11, FPB_VXVC = 12, FPB_FR = 13, FPB_FI = 14, FPB_VXSQRT = 22, FPB_VXCVI = 23, FPB_VE = 24,
       FPB_ZE = 27 };
#define FPSCR(field) NIMBUS_PPC_BIT(FPB_##field)
/* the invalid-operation causes an arithmetic instruction can raise */
#define FPSCR_INVALID_ARITH (FPSCR(VXSNAN) | FPSCR(VXISI) | FPSCR(VXIDI) | FPSCR(VXZDZ) | FPSCR(VXIMZ))
#define FPSCR_ROUND_FLAGS (FPSCR(FI) | FPSCR(FR))
/* The runtime this one replaced, whose recorded behaviour every exactness gate holds us to, keeps the inexact status
   of fres/frsqrte/fctiw and of the NaN/infinity fused results in the FPRF FG/FE positions (bits 17/18) rather than in
   FI/FR. That is reproduced here as observed. */
#define FPSCR_EST_STATUS (NIMBUS_PPC_BIT(17) | NIMBUS_PPC_BIT(18))
#define FPSCR_EST_FI NIMBUS_PPC_BIT(17)
#define FPSCR_EST_FR NIMBUS_PPC_BIT(18)

/* IEEE double layout */
#define F64_SIGN (1ull << 63)
#define F64_EXP NIMBUS_F64_EXP
#define F64_FRAC NIMBUS_F64_FRAC
#define F64_QUIET_BIT (1ull << 51)
#define F64_DEFAULT_NAN (F64_EXP | F64_QUIET_BIT)

static inline u64 f64_bits(f64 v) { return nimbus_ppc_f64_bits_(v); }
static inline f64 f64_of(u64 b) { return nimbus_ppc_f64_value_(b); }

/* ==== lifetime ======================================================================================================= */
/* Host nesting depth of direct chunk-to-chunk calls, bounded by nimbus_prelude.h; one counter for all chunks. */
unsigned nimbus_call_depth = 0;

NimbusPPCMemWriteJournal nimbus_ppc_mem_write_journal = NULL;
void* nimbus_ppc_mem_write_journal_user = NULL;

void nimbus_ppc_set_mem_write_journal(NimbusPPCMemWriteJournal fn, void* user) {
    nimbus_ppc_mem_write_journal_user = user;
    nimbus_ppc_mem_write_journal = fn;
}

void nimbus_ppc_set_mem_write_counter(NimbusCPU* cpu, u64* counter) { cpu->ram_write_counter = counter; }

static void* zeroed_block(u32 size, const char* what) {
    void* p = calloc(1, size);
    if (p == NULL) fprintf(stderr, "nimbus-cpu: out of memory for %s (%u bytes)\n", what, size);
    return p;
}

bool nimbus_cpu_init(NimbusCPU* cpu) {
    memset(cpu, 0, sizeof *cpu);
    cpu->ram = zeroed_block(NIMBUS_GC_MAIN_RAM_SIZE, "guest RAM");
    if (cpu->ram == NULL) return false;
    cpu->ram_size = NIMBUS_GC_MAIN_RAM_SIZE;
    return true;
}

/* replace MEM2 with `size` zeroed bytes (0: none) */
bool nimbus_cpu_alloc_mem2(NimbusCPU* cpu, u32 size) {
    free(cpu->mem2);
    cpu->mem2 = NULL;
    cpu->mem2_size = 0;
    if (size == 0) return true;
    cpu->mem2 = zeroed_block(size, "MEM2");
    if (cpu->mem2 == NULL) return false;
    cpu->mem2_size = size;
    return true;
}

void nimbus_cpu_free(NimbusCPU* cpu) {
    free(cpu->ram);
    cpu->ram = NULL;
    nimbus_cpu_alloc_mem2(cpu, 0);
}

/* What a reset keeps: the fields the host owns (memory, hooks, the store counter). */
#define HOST_FIELD(f) {offsetof(NimbusCPU, f), sizeof(((NimbusCPU*)0)->f)}
static const struct {
    size_t at, size;
} host_owned_fields[] = {
    HOST_FIELD(ram),             HOST_FIELD(ram_size),          HOST_FIELD(mem2),
    HOST_FIELD(mem2_size),       HOST_FIELD(external_read),     HOST_FIELD(external_write),
    HOST_FIELD(external_read32), HOST_FIELD(external_write32),  HOST_FIELD(external_pointer),
    HOST_FIELD(instruction_fallback), HOST_FIELD(host_call),    HOST_FIELD(external_user_data),
    HOST_FIELD(spr_read),        HOST_FIELD(spr_write),         HOST_FIELD(cache_control),
    HOST_FIELD(ram_write_counter),
};

/* Power-on state for everything the guest owns; guest memory is cleared too. */
void nimbus_cpu_reset(NimbusCPU* cpu) {
    NimbusCPU before;
    memcpy(&before, cpu, sizeof before);
    memset(cpu, 0, sizeof *cpu);
    for (size_t i = 0; i < sizeof host_owned_fields / sizeof host_owned_fields[0]; i++)
        memcpy((u8*)cpu + host_owned_fields[i].at, (const u8*)&before + host_owned_fields[i].at,
               host_owned_fields[i].size);
    if (cpu->ram != NULL) memset(cpu->ram, 0, cpu->ram_size);
    if (cpu->mem2 != NULL) memset(cpu->mem2, 0, cpu->mem2_size);
}

/* ==== guest memory =================================================================================================== */
static inline bool span_fits(u32 offset, u32 size, u32 limit) { return offset < limit && limit - offset >= size; }

/* Where a guest access of `size` bytes lands in host memory: wholly inside main RAM or MEM2 (either view), else
   nowhere. */
typedef struct {
    u8* host;
    bool main_ram;
} GuestPlace;

static GuestPlace guest_place(const NimbusCPU* cpu, u32 addr, u32 size) {
    const u32 folded = addr & ~NIMBUS_UNCACHED_VIEW_BIT;
    const u32 ram_off = folded - NIMBUS_GC_RAM_BASE;
    if (span_fits(ram_off, size, cpu->ram_size)) return (GuestPlace){cpu->ram + ram_off, true};
    if (cpu->mem2 != NULL && cpu->mem2_size != 0) {
        const u32 mem2_off = folded - NIMBUS_WII_MEM2_BASE;
        if (span_fits(mem2_off, size, cpu->mem2_size)) return (GuestPlace){cpu->mem2 + mem2_off, false};
    }
    return (GuestPlace){NULL, false};
}

static u64 load_be(const u8* p, u32 size) {
    switch (size) {
    case 8: return nimbus_load_be64(p);
    case 4: return nimbus_load_be32(p);
    case 2: return nimbus_load_be16(p);
    default: return *p;
    }
}
static void store_be(u8* p, u32 size, u64 value) {
    switch (size) {
    case 8: nimbus_store_be64(p, value); break;
    case 4: nimbus_store_be32(p, (u32)value); break;
    case 2: nimbus_store_be16(p, (u16)value); break;
    default: *p = (u8)value; break;
    }
}

static void unmapped(const char* access, u32 size, u32 addr) {
    fprintf(stderr, "nimbus-cpu: %s of %u bytes at unmapped address %08X\n", access, size, addr);
}

/* a main-RAM store, as the journal and the counter see it */
static inline void observe_ram_store(NimbusCPU* cpu, u32 offset, u32 size) {
    if (nimbus_ppc_mem_write_journal != NULL) nimbus_ppc_mem_write_journal(offset, size, nimbus_ppc_mem_write_journal_user);
    if (cpu->ram_write_counter != NULL) *cpu->ram_write_counter += 1;
}

/* a load of `size` bytes; whatever the MMIO hook returns is cut to the access width */
static u64 guest_load(NimbusCPU* cpu, u32 addr, u32 size) {
    const GuestPlace place = guest_place(cpu, addr, size);
    if (place.host != NULL) return load_be(place.host, size);
    if (cpu->external_read == NULL) {
        unmapped("load", size, addr);
        return 0;
    }
    const u64 value = cpu->external_read(cpu, addr, (u8)size);
    return size >= 8 ? value : value & ((1ull << (8u * size)) - 1u);
}

static void guest_store(NimbusCPU* cpu, u32 addr, u32 size, u64 value) {
    const GuestPlace place = guest_place(cpu, addr, size);
    if (place.host == NULL) {
        if (cpu->external_write != NULL) cpu->external_write(cpu, addr, value, (u8)size);
        else unmapped("store", size, addr);
        return;
    }
    nimbus_ppc_store_clears_reservation(cpu, addr);
    if (place.main_ram) observe_ram_store(cpu, (u32)(place.host - cpu->ram), size);
    store_be(place.host, size, value);
}

unsigned char* sagas_lcache; /* the host's locked-cache memory, or NULL (nimbus_cpu.h) */

/* The exported slow paths stay real calls: inlining them into recompiled code at link time grew a core's .text by
   2.8% for code that rarely runs. */
#define SLOW_PATHS(bits)                                                                                                \
    __attribute__((noinline)) u##bits nimbus_ppc_mem_read##bits##_slow(NimbusCPU* cpu, u32 addr) {                     \
        if (NIMBUS_LCACHE_OFF(addr, (bits) / 8)) return (u##bits)load_be(sagas_lcache + (addr - NIMBUS_LCACHE_BASE), (bits) / 8); \
        return (u##bits)guest_load(cpu, addr, (bits) / 8);                                                              \
    }                                                                                                                   \
    __attribute__((noinline)) void nimbus_ppc_mem_write##bits##_slow(NimbusCPU* cpu, u32 addr, u##bits value) {        \
        if (NIMBUS_LCACHE_OFF(addr, (bits) / 8)) {                                                                      \
            store_be(sagas_lcache + (addr - NIMBUS_LCACHE_BASE), (bits) / 8, value);                                    \
            return;                                                                                                     \
        }                                                                                                               \
        guest_store(cpu, addr, (bits) / 8, value);                                                                      \
    }
SLOW_PATHS(64)
SLOW_PATHS(32)
SLOW_PATHS(16)
SLOW_PATHS(8)
#undef SLOW_PATHS

#if defined(NIMBUS_FM_PRESERVE_STORE)
/* AArch64 reaches this for every window with address bit 27 set, so anything but the FIFO goes on as a plain store
   (mapped VMEM, or a fault the host emulates, exactly as a store that never came here). */
#if defined(NIMBUS_FM_NAKED_A64)
#define NIMBUS_FM_COLD_NOT_GP(bits) if (!NIMBUS_IS_GP(addr)) { nimbus_mem_write##bits##_nogp(cpu, addr, value); return; }
#else
#define NIMBUS_FM_COLD_NOT_GP(bits)
#endif
/* The gather-pipe side of a fastmem store. NIMBUS_KEEPS_REGISTERS so the hot caller keeps them. The exported
   nimbus_ppc_mem_write*_slow symbols stay the normal ABI: the host calls those. */
#define PRESERVE_STORE(bits)                                                                                            \
    __attribute__((noinline, cold, NIMBUS_KEEPS_REGISTERS)) void nimbus_fm_store_cold##bits(                            \
        NimbusCPU* cpu, u32 addr, u##bits value) {                                                                      \
        NIMBUS_FM_COLD_NOT_GP(bits)                                                                                     \
        const u##bits guest_order = NIMBUS_BE##bits(value);                                                             \
        NIMBUS_GP_TRY(addr, (bits) / 8, guest_order)                                                                    \
        nimbus_ppc_mem_write##bits##_slow(cpu, addr, value);                                                            \
    }
PRESERVE_STORE(64)
PRESERVE_STORE(32)
PRESERVE_STORE(16)
PRESERVE_STORE(8)
#undef PRESERVE_STORE
#endif

/* This file's own accesses: main RAM directly (stores only while a store counter is set, so that otherwise the
   journal still sees them), everything else through the complete paths. */
static u64 own_load(NimbusCPU* cpu, u32 addr, u32 size) {
    const u32 off = nimbus_ppc_ram_offset(addr);
    return span_fits(off, size, cpu->ram_size) ? load_be(cpu->ram + off, size) : guest_load(cpu, addr, size);
}
static void own_store(NimbusCPU* cpu, u32 addr, u32 size, u64 value) {
    const u32 off = nimbus_ppc_ram_offset(addr);
    if (cpu->ram_write_counter == NULL || !span_fits(off, size, cpu->ram_size)) {
        guest_store(cpu, addr, size, value);
        return;
    }
    nimbus_ppc_store_clears_reservation(cpu, addr);
    *cpu->ram_write_counter += 1;
    store_be(cpu->ram + off, size, value);
}

/* ==== integer helpers ================================================================================================ */
/* signed overflow of a + b = result: both inputs share a sign the result lacks */
bool nimbus_ppc_add_overflowed(u32 a, u32 b, u32 result) { return ((a ^ result) & (b ^ result) & 0x80000000u) != 0; }

void nimbus_ppc_set_xer_ov(NimbusCPU* cpu, bool overflow) {
    const u32 so = NIMBUS_PPC_BIT(0), ov = NIMBUS_PPC_BIT(1);
    u32 xer = cpu->xer & ~ov;
    if (overflow) xer |= so | ov;
    cpu->xer = xer;
}

/* tw/twi: TO selects among a<b, a>b, a==b (signed) and a<b, a>b (unsigned), in that order from its top bit */
bool nimbus_ppc_trap_condition(u8 to, u32 a, u32 b) {
    const s32 sa = (s32)a, sb = (s32)b;
    const u32 relation = (u32)(sa < sb) << 4 | (u32)(sa > sb) << 3 | (u32)(a == b) << 2 | (u32)(a < b) << 1 |
                         (u32)(a > b);
    return (relation & to) != 0;
}

/* ==== exceptions ===================================================================================================== */
void nimbus_ppc_take_exception(NimbusCPU* cpu, u32 exception, u32 vector, u32 srr0, u32 srr1_info) {
    const u32 before = cpu->msr;
    u32 after = before & MSR_KEPT_ON_EXCEPTION;
    if (before & MSR(ILE)) after |= MSR(LE);
    if (exception & NIMBUS_PPC_EXC_MACHINE_CHECK) after &= ~MSR(ME);
    cpu->exception |= exception;
    cpu->srr0 = srr0;
    cpu->srr1 = (before & MSR_SRR1_BITS) | srr1_info;
    cpu->msr = after;
    cpu->pc = ((after & MSR(IP)) ? 0xFFF00000u : 0u) + vector;
}

void nimbus_ppc_program_exception(NimbusCPU* cpu, u32 cause, u32 cia) {
    cpu->program_exception |= cause;
    nimbus_ppc_take_exception(cpu, NIMBUS_PPC_EXC_PROGRAM, NIMBUS_PPC_VECTOR_PROGRAM, cia, cause);
}

/* A supervisor-only instruction in user mode (MSR[PR]) takes a privileged-instruction program exception; returns
   whether it did. */
static bool user_mode_refuses(NimbusCPU* cpu, u32 cia) {
    const bool user = (cpu->msr & MSR(PR)) != 0;
    if (user) nimbus_ppc_program_exception(cpu, NIMBUS_PPC_PROGRAM_PRIV, cia);
    return user;
}

/* sc resumes at the next instruction */
void nimbus_ppc_system_call_exception(NimbusCPU* cpu, u32 cia) {
    nimbus_ppc_take_exception(cpu, NIMBUS_PPC_EXC_SYSTEM_CALL, NIMBUS_PPC_VECTOR_SYSTEM_CALL, cia + 4u, 0);
}

/* data storage: DAR takes the address, DSISR the cause */
void nimbus_ppc_dsi_exception(NimbusCPU* cpu, u32 ea, u32 cia, u32 cause) {
    cpu->dar = ea;
    cpu->dsisr = cause;
    nimbus_ppc_take_exception(cpu, NIMBUS_PPC_EXC_DSI, NIMBUS_PPC_VECTOR_DSI, cia, 0);
}

/* alignment: DAR takes the address; DSISR keeps its value */
void nimbus_ppc_alignment_exception(NimbusCPU* cpu, u32 ea, u32 cia) {
    cpu->dar = ea;
    nimbus_ppc_take_exception(cpu, NIMBUS_PPC_EXC_ALIGNMENT, NIMBUS_PPC_VECTOR_ALIGNMENT, cia, 0);
}

bool nimbus_ppc_fp_available(NimbusCPU* cpu, u32 cia) {
    if (cpu->msr & MSR(FP)) return true;
    nimbus_ppc_take_exception(cpu, NIMBUS_PPC_EXC_FP_UNAVAILABLE, NIMBUS_PPC_VECTOR_FP_UNAVAILABLE, cia, 0);
    return false;
}

void nimbus_ppc_fallback_instruction(NimbusCPU* cpu, u32 instruction, u32 cia) {
    if (cpu->instruction_fallback == NULL) nimbus_ppc_program_exception(cpu, NIMBUS_PPC_PROGRAM_ILLEGAL, cia);
    else cpu->instruction_fallback(cpu, instruction, cia);
}

bool nimbus_ppc_host_call(NimbusCPU* cpu, u32 address) {
    return cpu->host_call != NULL ? cpu->host_call(cpu, address) : false;
}

/* Ask the host whether native code may run for guest range [start, end]. The query borrows the external_* fields
   and gives them back afterwards. */
bool nimbus_ppc_native_region_available(NimbusCPU* cpu, u32 start, u32 end) {
    if (cpu == NULL || cpu->host_call == NULL) return true;
    const u32 saved_addr = cpu->external_addr, saved_value = cpu->external_value;
    const u8 saved_rid = cpu->external_rid;
    cpu->external_addr = start;
    cpu->external_value = end;
    cpu->external_rid = NIMBUS_PPC_NATIVE_REGION_QUERY_PENDING;
    const bool refused = cpu->host_call(cpu, NIMBUS_PPC_HOST_CALL_NATIVE_REGION_QUERY);
    const bool answered = cpu->external_rid == NIMBUS_PPC_NATIVE_REGION_QUERY_HANDLED;
    cpu->external_addr = saved_addr;
    cpu->external_value = saved_value;
    cpu->external_rid = saved_rid;
    return !refused && answered;
}

void nimbus_ppc_rfi(NimbusCPU* cpu, u32 cia) {
    if (user_mode_refuses(cpu, cia)) return;
    const u32 restored = (cpu->msr & ~MSR_SRR1_BITS) | (cpu->srr1 & MSR_SRR1_BITS);
    cpu->msr = restored & ~MSR(POW);
    cpu->pc = cpu->srr0 & ~3u;
}

/* ==== special-purpose registers ====================================================================================== */
enum { SPR_XER = 1, SPR_LR = 8, SPR_CTR = 9, SPR_DSISR = 18, SPR_DAR = 19, SPR_SRR0 = 26, SPR_SRR1 = 27, SPR_TBL = 268,
       SPR_TBU = 269, SPR_EAR = 282, SPR_TBL_WRITE = 284, SPR_TBU_WRITE = 285, SPR_PVR = 287, SPR_GQR0 = 912,
       SPR_HID2 = 920 };

/* SPRs the runtime holds in NimbusCPU (besides the eight GQRs) */
static const struct {
    u16 spr;
    u16 offset;
} held_sprs[] = {
    {SPR_XER, offsetof(NimbusCPU, xer)},     {SPR_LR, offsetof(NimbusCPU, lr)},     {SPR_CTR, offsetof(NimbusCPU, ctr)},
    {SPR_DSISR, offsetof(NimbusCPU, dsisr)}, {SPR_DAR, offsetof(NimbusCPU, dar)},   {SPR_SRR0, offsetof(NimbusCPU, srr0)},
    {SPR_SRR1, offsetof(NimbusCPU, srr1)},   {SPR_EAR, offsetof(NimbusCPU, ear)},   {SPR_HID2, offsetof(NimbusCPU, hid2)},
};
static u32* held_spr(NimbusCPU* cpu, u16 spr) {
    if ((u16)(spr - SPR_GQR0) < 8u) return &cpu->gqr[spr - SPR_GQR0];
    for (size_t i = 0; i < sizeof held_sprs / sizeof held_sprs[0]; i++)
        if (held_sprs[i].spr == spr) return (u32*)((u8*)cpu + held_sprs[i].offset);
    return NULL;
}

/* SPRs the host keeps behind spr_read/spr_write: DEC, SDR1, SPRG0-3, the BATs, WPAR/DMAU/DMAL, the performance
   monitor (both views), HID0, HID1, IABR, DABR, L2CR, ICTC and THRM1-3. PVR is theirs to read only. Every other
   number is an illegal instruction. */
static const struct {
    u16 first, last;
} host_spr_ranges[] = {{22, 22},   {25, 25},   {272, 275},   {528, 543},   {921, 923},   {936, 942},
                       {952, 958}, {1008, 1010}, {1013, 1013}, {1017, 1017}, {1019, 1022}};
static bool host_spr(u16 spr, bool write) {
    if (spr == SPR_PVR) return !write;
    for (size_t i = 0; i < sizeof host_spr_ranges / sizeof host_spr_ranges[0]; i++)
        if (spr >= host_spr_ranges[i].first && spr <= host_spr_ranges[i].last) return true;
    return false;
}

/* SPRs a user-mode program may touch: XER, LR, CTR, and for reads also the time base numbers */
static bool user_spr(u16 spr, bool write) {
    if (spr == SPR_XER || spr == SPR_LR || spr == SPR_CTR) return true;
    return !write && (spr == SPR_TBL || spr == SPR_TBU);
}

u32 nimbus_ppc_mftb(NimbusCPU* cpu, u16 tbr, u32 cia) {
    if (tbr == SPR_TBL || tbr == SPR_TBU) return (u32)(cpu->timebase >> (tbr == SPR_TBU ? 32 : 0));
    nimbus_ppc_program_exception(cpu, NIMBUS_PPC_PROGRAM_ILLEGAL, cia);
    return 0;
}

u32 nimbus_ppc_mfspr(NimbusCPU* cpu, u16 spr, u32 cia) {
    if (!user_spr(spr, false) && user_mode_refuses(cpu, cia)) return 0;
    const u32* held = held_spr(cpu, spr);
    if (held != NULL) return *held;
    if (spr == SPR_PVR && cpu->spr_read == NULL) return NIMBUS_PPC_GEKKO_PVR;
    if (host_spr(spr, false) && cpu->spr_read != NULL) return cpu->spr_read(cpu, spr, cia);
    nimbus_ppc_program_exception(cpu, NIMBUS_PPC_PROGRAM_ILLEGAL, cia);
    return 0;
}

void nimbus_ppc_mtspr(NimbusCPU* cpu, u16 spr, u32 value, u32 cia) {
    if (!user_spr(spr, true) && user_mode_refuses(cpu, cia)) return;
    u32* held = held_spr(cpu, spr);
    if (held != NULL) {
        *held = value;
    } else if (spr == SPR_TBL_WRITE || spr == SPR_TBU_WRITE) {
        const int shift = spr == SPR_TBU_WRITE ? 32 : 0;
        cpu->timebase = (cpu->timebase & ~(0xFFFFFFFFull << shift)) | ((u64)value << shift);
    } else if (host_spr(spr, true) && cpu->spr_write != NULL) {
        cpu->spr_write(cpu, spr, value, cia);
    } else {
        nimbus_ppc_program_exception(cpu, NIMBUS_PPC_PROGRAM_ILLEGAL, cia);
    }
}

/* ==== storage and cache instructions ================================================================================= */
/* Does the run of `count` registers from `first` (wrapping after r31) contain `reg`? */
static bool register_run_holds(u8 first, u32 count, u8 reg) {
    if (count == 0) return false;
    if (count >= 32) return true;
    return ((u32)(reg - first) & 31u) < count;
}

/* lswx: XER[25-31] bytes from rA|0 + rB into rD onward, four per register from the top byte, the last register
   zero-filled below its bytes. A run that would overwrite rA or rB is an invalid form. */
void nimbus_ppc_lswx(NimbusCPU* cpu, u8 rd, u8 ra, u8 rb, u32 cia) {
    const u32 count = cpu->xer & 0x7Fu, registers = (count + 3u) / 4u;
    if (register_run_holds(rd, registers, ra) || register_run_holds(rd, registers, rb)) {
        nimbus_ppc_program_exception(cpu, NIMBUS_PPC_PROGRAM_ILLEGAL, cia);
        return;
    }
    const u32 ea = (ra == 0 ? 0u : cpu->gpr[ra]) + cpu->gpr[rb];
    u32 word = 0;
    for (u32 i = 0; i < count; i++) {
        word = (word << 8) | (u32)own_load(cpu, ea + i, 1);
        const u32 filled = (i & 3u) + 1u;
        if (filled == 4u || i + 1u == count) {
            cpu->gpr[(rd + i / 4u) & 31u] = word << (8u * (4u - filled));
            word = 0;
        }
    }
}

void nimbus_ppc_cache_control(NimbusCPU* cpu, u8 operation, u32 ea, u32 cia) {
    if (operation == NIMBUS_PPC_CACHE_DCBI && user_mode_refuses(cpu, cia)) return; /* dcbi is supervisor-only */
    if (cpu->cache_control != NULL) cpu->cache_control(cpu, operation, ea, cia);
}

/* dcbz_l: allocate a zeroed block in the locked cache (direct-mapped, 512 lines of 32 bytes). Allocating a block
   that is already present sets HID2[DCHERR]; the first such error raises a machine check when DCHEE, EE and ME all
   allow it. */
void nimbus_ppc_dcbz_l(NimbusCPU* cpu, u32 ea, u32 cia) {
    if (user_mode_refuses(cpu, cia)) return;
    if ((cpu->hid2 & NIMBUS_PPC_HID2_LCE) == 0) {
        nimbus_ppc_program_exception(cpu, NIMBUS_PPC_PROGRAM_ILLEGAL, cia);
        return;
    }
    const u32 block = ea & ~31u, line = (block / 32u) % 512u;
    const bool present = cpu->locked_cache_valid[line] && cpu->locked_cache_tag[line] == block;
    if (!present) {
        cpu->locked_cache_tag[line] = block;
        cpu->locked_cache_valid[line] = true;
    } else {
        const bool first_error = (cpu->hid2 & NIMBUS_PPC_HID2_DCHERR) == 0;
        cpu->hid2 |= NIMBUS_PPC_HID2_DCHERR;
        const u32 allow = MSR(EE) | MSR(ME);
        if (first_error && (cpu->hid2 & NIMBUS_PPC_HID2_DCHEE) && (cpu->msr & allow) == allow)
            nimbus_ppc_take_exception(cpu, NIMBUS_PPC_EXC_MACHINE_CHECK, NIMBUS_PPC_VECTOR_MACHINE_CHECK, cia,
                                      NIMBUS_PPC_BIT(10));
    }
    for (u32 word = 0; word < 8u; word++) own_store(cpu, block + 4u * word, 4, 0);
}

/* eciwx/ecowx: external control through EAR (E in bit 0, the resource ID in the low four bits) */
static bool external_control_ok(NimbusCPU* cpu, u32 ea, u32 cia) {
    if ((cpu->ear & NIMBUS_PPC_BIT(0)) == 0) {
        nimbus_ppc_dsi_exception(cpu, ea, cia, NIMBUS_PPC_DSI_EAR_DISABLED);
        return false;
    }
    if ((ea & 3u) != 0) {
        nimbus_ppc_alignment_exception(cpu, ea, cia);
        return false;
    }
    cpu->external_addr = ea;
    cpu->external_rid = (u8)(cpu->ear & 0xFu);
    return true;
}

u32 nimbus_ppc_eciwx(NimbusCPU* cpu, u32 ea, u32 cia) {
    if (!external_control_ok(cpu, ea, cia)) return 0;
    cpu->external_read_count += 1;
    return cpu->external_read32 == NULL ? 0u : cpu->external_read32(cpu, ea, cpu->external_rid);
}

void nimbus_ppc_ecowx(NimbusCPU* cpu, u32 ea, u32 value, u32 cia) {
    if (!external_control_ok(cpu, ea, cia)) return;
    cpu->external_value = value;
    cpu->external_write_count += 1;
    if (cpu->external_write32 != NULL) cpu->external_write32(cpu, ea, value, cpu->external_rid);
}

/* tlbie: no TLB is modelled; record what was invalidated (page number, its low 16 bits, the 64-entry index) */
void nimbus_ppc_tlbie(NimbusCPU* cpu, u32 ea, u32 cia) {
    if (user_mode_refuses(cpu, cia)) return;
    cpu->tlb_last_vps = (ea >> 12) & 0xFFFFu;
    cpu->tlb_last_index = (ea >> 12) & 0x3Fu;
    cpu->tlb_invalidate_count += 1;
}

/* stwcx.: store only while the reservation covers this address; CR0 = (stored ? EQ : 0) | XER[SO] */
void nimbus_ppc_stwcx_op(NimbusCPU* cpu, u8 s, u32 ea, u32 cia) {
    if (ea & 3u) {
        nimbus_ppc_alignment_exception(cpu, ea, cia);
        return;
    }
    u32 cr0 = cpu->xer >> 31;
    if (cpu->reserve_valid && cpu->reserve_addr == ea) {
        own_store(cpu, ea, 4, cpu->gpr[s]);
        cpu->reserve_valid = false;
        cr0 |= 2u;
    }
    cpu->cr = (cr0 << 28) | (cpu->cr & 0x0FFFFFFFu);
}

void nimbus_ppc_memory_fence(void) { atomic_thread_fence(memory_order_seq_cst); }

/* ==== FPSCR ========================================================================================================== */
void nimbus_ppc_fpscr_updated(NimbusCPU* cpu) { cpu->fpscr = nimbus_fpscr_summarise(cpu->fpscr); }

/* Set exception bits: FX rises when any of them was clear before; then the summaries. */
static void fp_raise(NimbusCPU* cpu, u32 bits) {
    u32 fpscr = cpu->fpscr;
    if ((fpscr | bits) != fpscr) fpscr |= FPSCR(FX);
    cpu->fpscr = nimbus_fpscr_summarise(fpscr | bits);
}

static inline void fp_set_class(NimbusCPU* cpu, u32 cls) { cpu->fpscr = nimbus_fpscr_with_fprf(cpu->fpscr, cls & 0x1Fu); }
static inline void fp_clear_round_flags(NimbusCPU* cpu) { cpu->fpscr &= ~FPSCR_ROUND_FLAGS; }

/* FPSCR[RN] and [NI] drive the host FPU: rounding direction, and flush-to-zero (with denormals-are-zero) for NI. */
void nimbus_ppc_fpscr_control_updated(NimbusCPU* cpu) {
    nimbus_ppc_fpscr_updated(cpu);
    static const int rounding_for_rn[4] = {FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD};
    fesetround(rounding_for_rn[cpu->fpscr & NIMBUS_FPSCR_RN]);
    const bool flush = (cpu->fpscr & NIMBUS_FPSCR_NI) != 0;
#if defined(__x86_64__)
    const unsigned ftz_daz = 0x8000u | 0x0040u;
    const unsigned csr = _mm_getcsr() & ~ftz_daz;
    _mm_setcsr(flush ? csr | ftz_daz : csr);
#elif defined(__aarch64__)
    unsigned long fpcr;
    __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
    const unsigned long fz = 1ul << 24;
    fpcr = flush ? (fpcr | fz) : (fpcr & ~fz);
    __asm__ volatile("msr fpcr, %0" : : "r"(fpcr));
#endif
}

void nimbus_ppc_mtfsb0_op(NimbusCPU* cpu, u8 bit) {
    cpu->fpscr &= ~NIMBUS_PPC_BIT(bit);
    nimbus_ppc_fpscr_control_updated(cpu);
}

/* mtfsb1: an invalid-operation bit is raised like an exception (FX); any other bit is just set */
void nimbus_ppc_mtfsb1_op(NimbusCPU* cpu, u8 bit) {
    const u32 mask = NIMBUS_PPC_BIT(bit);
    if ((mask & NIMBUS_FPSCR_VX_ALL) != 0) fp_raise(cpu, mask);
    else cpu->fpscr |= mask;
    nimbus_ppc_fpscr_control_updated(cpu);
}

/* ==== IEEE value tests =============================================================================================== */
static inline bool is_nan(f64 v) { return v != v; }
static inline bool is_inf(f64 v) { return (f64_bits(v) << 1) == (F64_EXP << 1); }
static inline bool exp_all_ones(f64 v) { return (f64_bits(v) & F64_EXP) == F64_EXP; }
static inline bool is_snan(f64 v) { return is_nan(v) && (f64_bits(v) & F64_QUIET_BIT) == 0; }
static inline f64 quiet(f64 v) { return nimbus_f64_quiet(v); }
static inline f64 default_nan(void) { return nimbus_f64_default_nan(); }

/* the Gekko multiplier rounding and fused single result (nimbus_cpu.h) */
static inline f64 gekko_multiplier(f64 value) { return nimbus_gekko_multiplier(value); }
static inline f64 fused_single(const NimbusCPU* cpu, f64 a, f64 c, f64 addend) {
    return nimbus_fused_single(cpu->fpscr, a, c, addend);
}

/* the FPU's double result: under NI a denormal becomes a zero of the same sign */
static inline f64 gekko_double(const NimbusCPU* cpu, f64 v) {
    const bool flush = (cpu->fpscr & NIMBUS_FPSCR_NI) && fpclassify(v) == FP_SUBNORMAL;
    return flush ? copysign(0.0, v) : v;
}

/* FI, FR and XX for rounding `exact` to `rounded`; FI/FR are cleared first, and a NaN or exact result sets nothing */
static void fp_note_rounding(NimbusCPU* cpu, f64 exact, f64 rounded) {
    fp_clear_round_flags(cpu);
    if (is_nan(exact) || rounded == exact) return;
    fp_raise(cpu, FPSCR(XX));
    cpu->fpscr |= FPSCR(FI) | (fabs(rounded) > fabs(exact) ? FPSCR(FR) : 0u);
}

/* a single result into both lanes of frD, FPRF from the single */
static void fp_store_single(NimbusCPU* cpu, u8 d, f32 v) {
    cpu->fpr[d] = cpu->ps1[d] = (f64)v;
    fp_set_class(cpu, nimbus_ppc_classify_f32_(v));
}

/* ==== scalar arithmetic ============================================================================================== */
typedef enum { FADD, FSUB, FMUL, FDIV } FpOp;

/* What an arithmetic instruction produced before any FPSCR is written: the value, the exception it raises (0: none),
   and whether FI/FR are cleared (NaN results, and additions involving an infinity). */
typedef struct {
    f64 value;
    u32 raised;
    bool clears_round_flags;
} FpOutcome;

static FpOutcome fp_compute(FpOp op, f64 a, f64 b) {
    FpOutcome o = {op == FADD ? a + b : op == FSUB ? a - b : op == FMUL ? a * b : a / b, 0u, false};
    if (op == FDIV && b == 0.0 && is_inf(o.value)) {
        o.raised = FPSCR(ZX);
    } else if (is_nan(o.value)) {
        o.clears_round_flags = true;
        if (is_nan(a) || is_nan(b)) {
            /* a NaN operand propagates, quietened, a before b */
            o.raised = (is_snan(a) || is_snan(b)) ? FPSCR(VXSNAN) : 0u;
            o.value = quiet(is_nan(a) ? a : b);
        } else {
            /* the operation made the NaN: inf-inf, inf*0, inf/inf or 0/0 */
            static const u32 cause[] = {[FADD] = FPSCR(VXISI), [FSUB] = FPSCR(VXISI), [FMUL] = FPSCR(VXIMZ),
                                        [FDIV] = FPSCR(VXIDI)};
            o.raised = (op == FDIV && b == 0.0) ? FPSCR(VXZDZ) : cause[op];
            o.value = default_nan();
        }
    } else if ((op == FADD || op == FSUB) && (is_inf(a) || is_inf(b))) {
        o.clears_round_flags = true;
    }
    return o;
}

/* Write the outcome's status bits; returns false when an enabled invalid or zero-divide exception suppresses the
   result. */
static bool fp_commit(NimbusCPU* cpu, const FpOutcome* o) {
    if (o->clears_round_flags) fp_clear_round_flags(cpu);
    if (o->raised == 0) return true;
    fp_raise(cpu, o->raised);
    if ((o->raised & FPSCR_INVALID_ARITH) && (cpu->fpscr & FPSCR(VE))) return false;
    return !(o->raised == FPSCR(ZX) && (cpu->fpscr & FPSCR(ZE)));
}

static void fp_single_op(NimbusCPU* cpu, u8 d, FpOp op, f64 a, f64 b) {
    const FpOutcome o = fp_compute(op, a, b);
    if (!fp_commit(cpu, &o)) return;
    const f32 r = nimbus_round_single(cpu->fpscr, o.value);
    if (!exp_all_ones(o.value)) fp_note_rounding(cpu, o.value, (f64)r);
    fp_store_single(cpu, d, r);
}

static void fp_double_op(NimbusCPU* cpu, u8 d, FpOp op, f64 a, f64 b) {
    const FpOutcome o = fp_compute(op, a, b);
    if (!fp_commit(cpu, &o)) return;
    const f64 r = gekko_double(cpu, o.value);
    cpu->fpr[d] = r;
    if (op == FMUL) fp_clear_round_flags(cpu);
    fp_set_class(cpu, nimbus_ppc_classify_f64_(r));
}

void nimbus_ppc_fadds_slow(NimbusCPU* cpu, u8 d, u8 a, u8 b) { fp_single_op(cpu, d, FADD, cpu->fpr[a], cpu->fpr[b]); }
void nimbus_ppc_fsubs_slow(NimbusCPU* cpu, u8 d, u8 a, u8 b) { fp_single_op(cpu, d, FSUB, cpu->fpr[a], cpu->fpr[b]); }
void nimbus_ppc_fmuls_slow(NimbusCPU* cpu, u8 d, u8 a, u8 c) {
    fp_single_op(cpu, d, FMUL, cpu->fpr[a], gekko_multiplier(cpu->fpr[c]));
}
void nimbus_ppc_fdivs(NimbusCPU* cpu, u8 d, u8 a, u8 b) { fp_single_op(cpu, d, FDIV, cpu->fpr[a], cpu->fpr[b]); }
void nimbus_ppc_fadd(NimbusCPU* cpu, u8 d, u8 a, u8 b) { fp_double_op(cpu, d, FADD, cpu->fpr[a], cpu->fpr[b]); }
void nimbus_ppc_fsub(NimbusCPU* cpu, u8 d, u8 a, u8 b) { fp_double_op(cpu, d, FSUB, cpu->fpr[a], cpu->fpr[b]); }
void nimbus_ppc_fmul(NimbusCPU* cpu, u8 d, u8 a, u8 c) { fp_double_op(cpu, d, FMUL, cpu->fpr[a], cpu->fpr[c]); }
void nimbus_ppc_fdiv(NimbusCPU* cpu, u8 d, u8 a, u8 b) { fp_double_op(cpu, d, FDIV, cpu->fpr[a], cpu->fpr[b]); }

/* frsp: a signalling NaN raises VXSNAN (and with VE leaves frD alone); any NaN clears FI/FR */
void nimbus_ppc_frsp(NimbusCPU* cpu, u8 d, u8 b) {
    const f64 v = cpu->fpr[b];
    const f32 r = nimbus_round_single(cpu->fpscr, v);
    if (!is_nan(v)) {
        fp_note_rounding(cpu, v, (f64)r);
    } else {
        const bool signalling = is_snan(v);
        if (signalling) fp_raise(cpu, FPSCR(VXSNAN));
        fp_clear_round_flags(cpu);
        if (signalling && (cpu->fpscr & FPSCR(VE))) return;
    }
    fp_store_single(cpu, d, r);
}

/* fmadd family, everything the inline fast path leaves: NaNs (operand order a, b, c), invalid products and sums,
   infinities. -b is fed in for the subtract forms; the negate forms negate a non-NaN result. */
bool nimbus_ppc_fma_slow(NimbusCPU* cpu, f64 a, f64 c, f64 b, bool single, bool subtract, bool negative, f64* out) {
    const f64 addend = subtract ? -b : b;
    f64 r = single ? (f64)(f32)fused_single(cpu, a, c, addend) : __builtin_fma(a, c, addend);
    if (is_nan(r)) {
        cpu->fpscr &= ~FPSCR_EST_STATUS;
        u32 raised = (is_snan(a) || is_snan(b) || is_snan(c)) ? FPSCR(VXSNAN) : 0u;
        if (is_nan(a)) r = quiet(a);
        else if (is_nan(b)) r = quiet(b);
        else if (is_nan(c)) r = quiet(c);
        else {
            const bool zero_times_inf = (is_inf(a) && c == 0.0) || (a == 0.0 && is_inf(c));
            raised |= zero_times_inf ? FPSCR(VXIMZ) : FPSCR(VXISI);
            r = default_nan();
        }
        if (raised != 0) {
            fp_raise(cpu, raised);
            if (cpu->fpscr & FPSCR(VE)) return false;
        }
    } else if (is_inf(a) || is_inf(b) || is_inf(c)) {
        cpu->fpscr &= ~FPSCR_EST_STATUS;
    }
    if (negative && !is_nan(r)) r = -r;
    fp_set_class(cpu, single ? nimbus_ppc_classify_f32_((f32)r) : nimbus_ppc_classify_f64_(r));
    *out = r;
    return true;
}

static f64 round_nearest_even(f64 v) { return __builtin_roundeven(v); }
static f64 round_toward_zero(f64 v) { return trunc(v); }
static f64 round_up(f64 v) { return ceil(v); }
static f64 round_down(f64 v) { return floor(v); }

/* fctiw/fctiwz: the word lands in the low half of the result; the high half reads 0xFFF80000, with bit 32 set for a
   -0 result. NaN and out-of-range values saturate and raise VXCVI. */
bool nimbus_ppc_fctiw(NimbusCPU* cpu, f64 value, bool toward_zero, u64* out) {
    static f64 (*const rounding[4])(f64) = {round_nearest_even, round_toward_zero, round_up, round_down};
    const f64 rounded = rounding[toward_zero ? 1u : (cpu->fpscr & NIMBUS_FPSCR_RN)](value);
    u32 word = 0x80000000u;
    bool in_range = false;
    if (is_nan(value)) {
        if (is_snan(value)) fp_raise(cpu, FPSCR(VXSNAN));
    } else if (rounded >= 2147483648.0) {
        word = 0x7FFFFFFFu;
    } else if (rounded >= -2147483648.0) {
        word = (u32)(s32)rounded;
        in_range = true;
    }
    cpu->fpscr &= ~FPSCR_EST_STATUS;
    if (!in_range) {
        fp_raise(cpu, FPSCR(VXCVI));
        if (cpu->fpscr & FPSCR(VE)) return false;
    } else if (rounded != value) {
        fp_raise(cpu, FPSCR(XX));
        cpu->fpscr |= FPSCR_EST_FI | (fabs(rounded) > fabs(value) ? FPSCR_EST_FR : 0u);
    }
    const u64 negative_zero = (word == 0 && signbit(value)) ? 1ull << 32 : 0;
    *out = 0xFFF8000000000000ull | negative_zero | word;
    return true;
}

/* fcmpu/fcmpo for unordered operands (and any others): FU, with VXSNAN for a signalling NaN and, for fcmpo, VXVC
   (after VXSNAN only when VE is clear) */
void nimbus_ppc_fcmp_slow(NimbusCPU* cpu, u8 crfd, f64 a, f64 b, bool ordered) {
    u32 cc;
    if (!is_nan(a) && !is_nan(b)) {
        cc = a < b ? 8u : a > b ? 4u : 2u;
    } else {
        cc = 1u;
        const bool signalling = is_snan(a) || is_snan(b);
        if (signalling) fp_raise(cpu, FPSCR(VXSNAN));
        if (ordered && (!signalling || !(cpu->fpscr & FPSCR(VE)))) fp_raise(cpu, FPSCR(VXVC));
    }
    const u32 shift = 4u * (7u - crfd);
    cpu->fpscr = (cpu->fpscr & ~NIMBUS_FPSCR_FPCC) | (cc << NIMBUS_FPSCR_FPRF_SHIFT);
    cpu->cr = (cpu->cr & ~(0xFu << shift)) | (cc << shift);
}

/* ==== reciprocal estimates =========================================================================================== */
/* The Gekko's fres and frsqrte units are piecewise linear in the leading mantissa bits, in 32 segments. The table
   gives, per segment, the estimate at its first and its last input (measured; tests/gen_estimates.c). */
typedef struct {
    s32 first, last;
} EstimateSpan;
#include "nimbus_estimates.inc" /* rsqrt_spans[32], recip_spans[32] */

/* frsqrte: 2048 inputs per segment; the estimate moves by a whole step per input */
static s64 rsqrt_mantissa(u32 index) {
    const EstimateSpan* seg = &rsqrt_spans[index / 2048u];
    const s32 step = (seg->last - seg->first) / 2047;
    return (s64)seg->first + (s64)step * (s64)(index % 2048u);
}
/* fres: 1024 inputs per segment; the estimate falls by half a step per input, rounded as (step*k + 1) / 2. The step
   is the one whose 1023-input drop gives the measured last value. */
static s64 recip_mantissa(u32 index) {
    const EstimateSpan* seg = &recip_spans[index / 1024u];
    const s32 twice_drop = 2 * (seg->first - seg->last);
    const s32 step = (twice_drop - (twice_drop % 1023 != 0)) / 1023;
    return (s64)seg->first - ((s64)step * (s64)(index % 1024u) + 1) / 2;
}

/* Both estimates test for zero with a host compare, as the runtime this one replaced did (its bit test compiled to
   one): under the host's denormals-are-zero mode (FPSCR[NI]) a denormal input counts as zero too, and the result is
   the input's bits with the exponent field set. For a true zero that is +-inf. */
static inline bool estimate_zero(f64 value) { return value == 0.0; }

f64 nimbus_ppc_approx_rsqrt(f64 value) {
    const u64 b = nimbus_f64_raw(value), sign = b & F64_SIGN;
    if (estimate_zero(value)) return f64_of(b | F64_EXP);
    if (exp_all_ones(value)) {
        if (is_nan(value)) return quiet(value);
        return sign ? default_nan() : 0.0; /* -inf -> NaN, +inf -> +0 */
    }
    if (sign) return default_nan();
    /* exponent field E and fraction, a denormal normalised first (its E falls to 1 - shift) */
    int e = (int)((b & F64_EXP) >> 52);
    u64 frac = b & F64_FRAC;
    if (e == 0) {
        const int shift = __builtin_clzll(frac) - 11;
        frac = (frac << shift) & F64_FRAC;
        e = 1 - shift;
    }
    /* 1/sqrt halves the unbiased exponent: field (3068 - E) / 2; E's parity picks the table half */
    const u32 index = ((u32)(e & 1) << 15) | (u32)(frac >> 37);
    const u64 out_exp = (u64)((3068 - e) >> 1) << 52;
    return f64_of(out_exp | ((u64)rsqrt_mantissa(index) << 26));
}

f64 nimbus_ppc_approx_reciprocal(f64 value) {
    const u64 b = nimbus_f64_raw(value), sign = b & F64_SIGN;
    const int e = (int)((b & F64_EXP) >> 52);
    if (estimate_zero(value)) return f64_of(b | F64_EXP);
    if (e == 0x7FF) return is_nan(value) ? quiet(value) : f64_of(sign); /* +-inf -> +-0 */
    if (e < 895) return f64_of(sign | 0x47EFFFFFE0000000ull);          /* too small: the largest single */
    if (e >= 1149) return f64_of(sign);                                 /* too large: zero */
    const u32 index = (u32)((b & F64_FRAC) >> 37);
    return f64_of(sign | ((u64)(2045 - e) << 52) | ((u64)recip_mantissa(index) << 29));
}

/* Status of a scalar estimate's input, checked in the unit's order; returns false when an enabled exception
   suppresses the result. A special input also drops the estimate status. */
static bool estimate_input_ok(NimbusCPU* cpu, f64 v, bool rsqrt) {
    u32 raised = 0, enable = 0;
    if (rsqrt && v < 0.0) raised = FPSCR(VXSQRT), enable = FPSCR(VE);
    else if (v == 0.0) raised = FPSCR(ZX), enable = FPSCR(ZE);
    else if (is_snan(v)) raised = FPSCR(VXSNAN), enable = FPSCR(VE);
    else if (!exp_all_ones(v)) return true;
    if (raised != 0) fp_raise(cpu, raised);
    cpu->fpscr &= ~FPSCR_EST_STATUS;
    return (cpu->fpscr & enable) == 0;
}

bool nimbus_ppc_fres(NimbusCPU* cpu, f64 value, f64* result) {
    if (!estimate_input_ok(cpu, value, false)) return false;
    *result = nimbus_ppc_approx_reciprocal(value);
    fp_set_class(cpu, nimbus_ppc_classify_f32_((f32)*result));
    return true;
}

bool nimbus_ppc_frsqrte(NimbusCPU* cpu, f64 value, f64* result) {
    if (!estimate_input_ok(cpu, value, true)) return false;
    *result = nimbus_ppc_approx_rsqrt(value);
    fp_set_class(cpu, nimbus_ppc_classify_f64_(*result));
    return true;
}

/* Paired estimates: both lanes estimated, status from either lane, FPRF from lane 0, never suppressed. */
static void pair_estimate_status(NimbusCPU* cpu, f64 a, f64 b, bool rsqrt) {
    if (a == 0.0 || b == 0.0) {
        fp_raise(cpu, FPSCR(ZX));
        cpu->fpscr &= ~FPSCR_EST_STATUS;
    }
    if (rsqrt && (a < 0.0 || b < 0.0)) {
        fp_raise(cpu, FPSCR(VXSQRT));
        cpu->fpscr &= ~FPSCR_EST_STATUS;
    }
    if (is_snan(a) || is_snan(b)) fp_raise(cpu, FPSCR(VXSNAN));
    if (exp_all_ones(a) || exp_all_ones(b)) cpu->fpscr &= ~FPSCR_EST_STATUS;
}

void nimbus_ppc_ps_res(NimbusCPU* cpu, f64 a, f64 b, f64* result_a, f64* result_b) {
    pair_estimate_status(cpu, a, b, false);
    *result_a = nimbus_ppc_approx_reciprocal(a);
    *result_b = nimbus_ppc_approx_reciprocal(b);
    fp_set_class(cpu, nimbus_ppc_classify_f32_((f32)*result_a));
}

void nimbus_ppc_ps_rsqrte(NimbusCPU* cpu, f64 a, f64 b, f64* result_a, f64* result_b) {
    pair_estimate_status(cpu, a, b, true);
    *result_a = nimbus_ppc_approx_rsqrt(a);
    *result_b = nimbus_ppc_approx_rsqrt(b);
    fp_set_class(cpu, nimbus_ppc_classify_f32_((f32)*result_a));
}

/* ==== paired-single arithmetic ======================================================================================= */
/* Each lane rounds to single; FPRF follows lane 0; no exception bits change. Lane NaN rules: nimbus_lane2/3. */
#define lane_result2 nimbus_lane2
#define lane_result3 nimbus_lane3
static void write_pair(NimbusCPU* cpu, u8 d, f64 lane0, f64 lane1) {
    const f32 s0 = (f32)lane0, s1 = (f32)lane1;
    cpu->fpr[d] = (f64)s0;
    cpu->ps1[d] = (f64)s1;
    fp_set_class(cpu, nimbus_ppc_classify_f32_(s0));
}

#define PAIRED_BINARY(name, OP)                                                                                         \
    void nimbus_ppc_##name(NimbusCPU* cpu, u8 d, u8 a, u8 b) {                                                         \
        const f64 a0 = cpu->fpr[a], a1 = cpu->ps1[a], b0 = cpu->fpr[b], b1 = cpu->ps1[b];                              \
        write_pair(cpu, d, lane_result2(a0, b0, a0 OP b0), lane_result2(a1, b1, a1 OP b1));                             \
    }
PAIRED_BINARY(ps_add_op, +)
PAIRED_BINARY(ps_sub_op, -)
PAIRED_BINARY(ps_div_op, /)
#undef PAIRED_BINARY

void nimbus_ppc_ps_mul_op(NimbusCPU* cpu, u8 d, u8 a, u8 c) {
    const f64 a0 = cpu->fpr[a], a1 = cpu->ps1[a], c0 = cpu->fpr[c], c1 = cpu->ps1[c];
    write_pair(cpu, d, lane_result2(a0, c0, a0 * gekko_multiplier(c0)), lane_result2(a1, c1, a1 * gekko_multiplier(c1)));
}

/* ps_muls0/ps_muls1: both lanes of frA times one lane of frC */
static void paired_scale(NimbusCPU* cpu, u8 d, u8 a, f64 s) {
    const f64 a0 = cpu->fpr[a], a1 = cpu->ps1[a], m = gekko_multiplier(s);
    write_pair(cpu, d, lane_result2(a0, s, a0 * m), lane_result2(a1, s, a1 * m));
}
void nimbus_ppc_ps_muls0(NimbusCPU* cpu, u8 d, u8 a, u8 c) { paired_scale(cpu, d, a, cpu->fpr[c]); }
void nimbus_ppc_ps_muls1(NimbusCPU* cpu, u8 d, u8 a, u8 c) { paired_scale(cpu, d, a, cpu->ps1[c]); }

/* ps_sum0: lane 0 = a0 + b1, lane 1 = c1; ps_sum1: lane 0 = c0, lane 1 = a0 + b1 */
void nimbus_ppc_ps_sum0(NimbusCPU* cpu, u8 d, u8 a, u8 c, u8 b) {
    const f64 x = cpu->fpr[a], y = cpu->ps1[b];
    write_pair(cpu, d, lane_result2(x, y, x + y), cpu->ps1[c]);
}
void nimbus_ppc_ps_sum1(NimbusCPU* cpu, u8 d, u8 a, u8 c, u8 b) {
    const f64 x = cpu->fpr[a], y = cpu->ps1[b];
    write_pair(cpu, d, cpu->fpr[c], lane_result2(x, y, x + y));
}

/* multiply-add lanes: x * multiplier(m) +- z with the single rounding rules; NaN order x, z, m */
static inline f64 madd_lane(const NimbusCPU* cpu, f64 x, f64 m, f64 z, bool subtract) {
    return lane_result3(x, z, m, fused_single(cpu, x, m, subtract ? -z : z));
}
void nimbus_ppc_ps_madd_op(NimbusCPU* cpu, u8 d, u8 a, u8 c, u8 b, bool subtract, bool negative) {
    f64 lane[2] = {madd_lane(cpu, cpu->fpr[a], cpu->fpr[c], cpu->fpr[b], subtract),
                   madd_lane(cpu, cpu->ps1[a], cpu->ps1[c], cpu->ps1[b], subtract)};
    if (negative) {
        /* the negate forms round first, then flip the sign of a non-NaN */
        for (int i = 0; i < 2; i++) {
            lane[i] = (f64)(f32)lane[i];
            if (!is_nan(lane[i])) lane[i] = -lane[i];
        }
    }
    write_pair(cpu, d, lane[0], lane[1]);
}
/* ps_madds0/ps_madds1: one lane of frC is the multiplier for both lanes */
static void paired_madd_scalar(NimbusCPU* cpu, u8 d, u8 a, f64 m, u8 b) {
    write_pair(cpu, d, madd_lane(cpu, cpu->fpr[a], m, cpu->fpr[b], false), madd_lane(cpu, cpu->ps1[a], m, cpu->ps1[b], false));
}
void nimbus_ppc_ps_madds0(NimbusCPU* cpu, u8 d, u8 a, u8 c, u8 b) { paired_madd_scalar(cpu, d, a, cpu->fpr[c], b); }
void nimbus_ppc_ps_madds1(NimbusCPU* cpu, u8 d, u8 a, u8 c, u8 b) { paired_madd_scalar(cpu, d, a, cpu->ps1[c], b); }

/* ps_res/ps_rsqrte on registers: both lanes of frB are read before frD is written (frD may be frB) */
void nimbus_ppc_ps_res_op(NimbusCPU* cpu, u8 d, u8 b) {
    const f64 lane0 = cpu->fpr[b], lane1 = cpu->ps1[b];
    nimbus_ppc_ps_res(cpu, lane0, lane1, &cpu->fpr[d], &cpu->ps1[d]);
}
void nimbus_ppc_ps_rsqrte_op(NimbusCPU* cpu, u8 d, u8 b) {
    const f64 lane0 = cpu->fpr[b], lane1 = cpu->ps1[b];
    nimbus_ppc_ps_rsqrte(cpu, lane0, lane1, &cpu->fpr[d], &cpu->ps1[d]);
}

/* ==== quantized loads and stores, with every check =================================================================== */
/* The unit must be on: HID2[PSE], and HID2[LSQE] for the non-indexed forms. */
static bool psq_unit_on(NimbusCPU* cpu, bool indexed, u32 cia) {
    const bool on = (cpu->hid2 & NIMBUS_PPC_HID2_PSE) && (indexed || (cpu->hid2 & NIMBUS_PPC_HID2_LSQE));
    if (!on) nimbus_ppc_program_exception(cpu, NIMBUS_PPC_PROGRAM_ILLEGAL, cia);
    return on;
}
/* one element's checks: types 1-3 are illegal; a float element must be word aligned */
static bool psq_element_ok(NimbusCPU* cpu, u32 type, u32 ea, u32 cia) {
    if (type - 1u < 3u) {
        nimbus_ppc_program_exception(cpu, NIMBUS_PPC_PROGRAM_ILLEGAL, cia);
        return false;
    }
    if (type == 0 && (ea & 3u) != 0) {
        nimbus_ppc_alignment_exception(cpu, ea, cia);
        return false;
    }
    return true;
}
static f64 psq_read_element(NimbusCPU* cpu, u32 ea, u32 type, s32 scale) {
    const u32 raw = (u32)own_load(cpu, ea, nimbus_psq_size(type));
    return type == 0 ? nimbus_psq_f32(raw) : nimbus_psq_dequantize(raw, type, scale);
}
static void psq_write_element(NimbusCPU* cpu, u32 ea, u32 type, s32 scale, f64 value) {
    const u32 raw = type == 0 ? nimbus_psq_store_f32(value) : nimbus_psq_quantize(value, type, scale);
    own_store(cpu, ea, nimbus_psq_size(type), raw);
}

bool nimbus_ppc_psq_load(NimbusCPU* cpu, u8 frd, u32 ea, bool w, u8 gqr_index, bool indexed, u32 cia) {
    if (!psq_unit_on(cpu, indexed, cia)) return false;
    const u32 gqr = cpu->gqr[gqr_index & 7u], type = NIMBUS_PSQ_LOAD_TYPE(gqr);
    const s32 scale = NIMBUS_PSQ_LOAD_SCALE(gqr);
    if (!psq_element_ok(cpu, type, ea, cia)) return false;
    cpu->fpr[frd] = psq_read_element(cpu, ea, type, scale);
    if (w) {
        cpu->ps1[frd] = 1.0; /* a single-element load sets lane 1 to 1.0 */
        return true;
    }
    const u32 ea1 = ea + nimbus_psq_size(type);
    if (!psq_element_ok(cpu, type, ea1, cia)) return false;
    cpu->ps1[frd] = psq_read_element(cpu, ea1, type, scale);
    return true;
}

bool nimbus_ppc_psq_store(NimbusCPU* cpu, u8 frs, u32 ea, bool w, u8 gqr_index, bool indexed, u32 cia) {
    if (!psq_unit_on(cpu, indexed, cia)) return false;
    const u32 gqr = cpu->gqr[gqr_index & 7u], type = NIMBUS_PSQ_STORE_TYPE(gqr);
    const s32 scale = NIMBUS_PSQ_STORE_SCALE(gqr);
    if (!psq_element_ok(cpu, type, ea, cia)) return false;
    psq_write_element(cpu, ea, type, scale, cpu->fpr[frs]);
    if (w) return true;
    const u32 ea1 = ea + nimbus_psq_size(type);
    if (!psq_element_ok(cpu, type, ea1, cia)) return false;
    psq_write_element(cpu, ea1, type, scale, cpu->ps1[frs]);
    return true;
}

/* ==== out-of-line copies of the inline fast paths ==================================================================== */
/* Callers built with NIMBUS_CPU_INLINE_FP / _FMA = 0 call these. In play mode (nimbus_ppc_set_fp_status_exact(0))
   the finite single-precision results keep their exact values (rounding, NI flush, multiplier rounding, the tie
   correction) but skip the FPSCR result-status upkeep (FI, FR, XX/FX, FPRF). Exceptions, NaNs and infinities always
   take the exact paths. The default is exact. */
static int fp_status_exact = 1;
void nimbus_ppc_set_fp_status_exact(int on) { fp_status_exact = on ? 1 : 0; }

/* play mode: store a finite single result's value only; false when v is not finite */
static inline bool values_only(NimbusCPU* cpu, u8 d, f64 v) {
    if (!NIMBUS_PPC_F64_FINITE_(v)) return false;
    cpu->fpr[d] = cpu->ps1[d] = (f64)nimbus_round_single(cpu->fpscr, v);
    return true;
}

void nimbus_ppc_fadds_ool(NimbusCPU* cpu, u8 d, u8 a, u8 b) {
    if (!fp_status_exact && values_only(cpu, d, cpu->fpr[a] + cpu->fpr[b])) return;
    nimbus_ppc_fadds_fast_(cpu, d, a, b);
}
void nimbus_ppc_fsubs_ool(NimbusCPU* cpu, u8 d, u8 a, u8 b) {
    if (!fp_status_exact && values_only(cpu, d, cpu->fpr[a] - cpu->fpr[b])) return;
    nimbus_ppc_fsubs_fast_(cpu, d, a, b);
}
void nimbus_ppc_fmuls_ool(NimbusCPU* cpu, u8 d, u8 a, u8 c) {
    if (!fp_status_exact) {
        const u64 cb = f64_bits(cpu->fpr[c]);
        if (!nimbus_f64_denormal_bits(cb) && values_only(cpu, d, cpu->fpr[a] * nimbus_multiplier25(cb))) return;
    }
    nimbus_ppc_fmuls_fast_(cpu, d, a, c);
}
void nimbus_ppc_fcmp_ool(NimbusCPU* cpu, u8 crfd, f64 a, f64 b, bool ordered) {
    nimbus_ppc_fcmp_fast_(cpu, crfd, a, b, ordered);
}
bool nimbus_ppc_fma_ool(NimbusCPU* cpu, f64 a, f64 c, f64 b, bool single, bool subtract, bool negative, f64* out) {
    if (fp_status_exact) return nimbus_ppc_fma_fast_(cpu, a, c, b, single, subtract, negative, out);
    const u64 cb = f64_bits(c);
    const bool finite = !exp_all_ones(a) && !exp_all_ones(b) && !exp_all_ones(c);
    if (!finite || (single && nimbus_f64_denormal_bits(cb)))
        return nimbus_ppc_fma_fast_(cpu, a, c, b, single, subtract, negative, out);
    const f64 addend = subtract ? -b : b;
    f64 r;
    if (!single) {
        r = __builtin_fma(a, c, addend);
    } else {
        r = __builtin_fma(a, nimbus_multiplier25(cb), addend);
        if ((cpu->fpscr & NIMBUS_FPSCR_RN) == 0 && (f64_bits(r) & 0x1FFFFFFFull) == 0x10000000ull)
            return nimbus_ppc_fma_fast_(cpu, a, c, b, single, subtract, negative, out);
        r = (f64)(f32)r;
    }
#if defined(__aarch64__)
    __asm__("" : "+w"(r));   /* AArch64 selects -fma() as fnmadd, which gives +0 on an exact zero where PowerPC and x86 give -0 */
#endif
    *out = negative ? -r : r;
    return true;
}
