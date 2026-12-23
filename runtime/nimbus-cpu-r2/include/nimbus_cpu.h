// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* nimbus_cpu.h - the Nimbus CPU runtime interface: guest CPU state, guest memory access and the helpers recompiled
 * GameCube/Wii code calls. The out-of-line half is src/nimbus_cpu.c.
 *
 * Targets: x86-64 Linux (fastmem with a disp32 window), aarch64 (fastmem with a base register) and a portable
 * fallback (guest RAM at a fixed host address, no fastmem).
 *
 * What other code binds to:
 *   - struct NimbusCPU: field names, order and types. The host, save states and recompiled code use the layout.
 *   - nimbus_mem_*, nimbus_ppc_*, NIMBUS_*: the helpers and constants below.
 *   - Host-shared symbols, which keep their established names: sagas_gp_buf, sagas_gp_n, sagas_gp_direct, sagas_vmem,
 *     sagas_fm_dep, and the cg_extable section.
 * Code written against the older names includes cpu/cpu.h, which maps every one of them onto this header.
 */
#ifndef NIMBUS_CPU_H
#define NIMBUS_CPU_H

#include <string.h>

#include "nimbus_types.h"

/* ==== compiler and bit helpers ======================================================================================= */
#define NIMBUS_LIKELY(x) __builtin_expect(!!(x), 1)
#define NIMBUS_UNLIKELY(x) __builtin_expect(!!(x), 0)
#define NIMBUS_INLINE inline __attribute__((always_inline))
/* A rarely taken call that keeps every register of its caller, so the hot code around it spills nothing.
   On x86-64, clang (seen with 20 and 21) restores the 256-bit registers in such a function and then puts a vzeroupper
   in front of the return, which clears the upper half of all of them: guest registers the caller kept there became
   zero. The tuning for a processor that wants no vzeroupper takes the instruction away and changes no result. */
#if defined(__clang__) && defined(__x86_64__)
#define NIMBUS_KEEPS_REGISTERS preserve_all, target("tune=knl")
#define NIMBUS_COLD_HELPER __attribute__((noinline, cold, unused, preserve_all, target("tune=knl")))
#elif defined(__clang__) && defined(__aarch64__)
#define NIMBUS_KEEPS_REGISTERS preserve_all
#define NIMBUS_COLD_HELPER __attribute__((noinline, cold, unused, preserve_all))
#else
#define NIMBUS_KEEPS_REGISTERS cold
#define NIMBUS_COLD_HELPER __attribute__((noinline, cold, unused))
#endif

/* host value <-> big-endian guest value */
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define NIMBUS_BE8(v) (v)
#define NIMBUS_BE16(v) (v)
#define NIMBUS_BE32(v) (v)
#define NIMBUS_BE64(v) (v)
#else
#define NIMBUS_BE8(v) (v)
#define NIMBUS_BE16(v) __builtin_bswap16(v)
#define NIMBUS_BE32(v) __builtin_bswap32(v)
#define NIMBUS_BE64(v) __builtin_bswap64(v)
#endif

/* PowerPC documents bits from the most significant end: bit 0 of a word is 0x80000000. */
#define NIMBUS_PPC_BIT(n) (0x80000000u >> (n))

/* ==== guest address map ============================================================================================== */
/* GameCube main RAM appears at two addresses (cached and uncached); Wii MEM2 likewise. */
#define NIMBUS_GC_MAIN_RAM_SIZE (24u << 20)
#define NIMBUS_GC_RAM_BASE 0x80000000u
#define NIMBUS_GC_RAM_UNCACHED 0xC0000000u
#define NIMBUS_WII_MEM2_SIZE (64u << 20)
#define NIMBUS_WII_MEM2_BASE 0x90000000u
#define NIMBUS_WII_MEM2_UNCACHED 0xD0000000u
/* the bit that tells the two views apart */
#define NIMBUS_UNCACHED_VIEW_BIT 0x40000000u

/* ==== exceptions ===================================================================================================== */
/* NimbusCPU.exception collects one flag per exception class the guest has taken since the host last cleared it. */
#define NIMBUS_PPC_EXC_PROGRAM (1u << 0)
#define NIMBUS_PPC_EXC_DSI (1u << 1)
#define NIMBUS_PPC_EXC_ALIGNMENT (1u << 2)
#define NIMBUS_PPC_EXC_SYSTEM_CALL (1u << 3)
#define NIMBUS_PPC_EXC_MACHINE_CHECK (1u << 4)
#define NIMBUS_PPC_EXC_FP_UNAVAILABLE (1u << 5)

/* Vector offsets are multiples of 0x100 (the 750CL vector table); MSR[IP] relocates the table to 0xFFF00000. */
#define NIMBUS_PPC_VECTOR(slot) ((u32)(slot) << 8)
#define NIMBUS_PPC_VECTOR_MACHINE_CHECK NIMBUS_PPC_VECTOR(0x2)
#define NIMBUS_PPC_VECTOR_DSI NIMBUS_PPC_VECTOR(0x3)
#define NIMBUS_PPC_VECTOR_ALIGNMENT NIMBUS_PPC_VECTOR(0x6)
#define NIMBUS_PPC_VECTOR_PROGRAM NIMBUS_PPC_VECTOR(0x7)
#define NIMBUS_PPC_VECTOR_FP_UNAVAILABLE NIMBUS_PPC_VECTOR(0x8)
#define NIMBUS_PPC_VECTOR_SYSTEM_CALL NIMBUS_PPC_VECTOR(0xC)

/* Program-exception causes as SRR1 reports them: floating-point enabled, illegal, privileged, trap (bits 11-14). */
#define NIMBUS_PPC_PROGRAM_FP NIMBUS_PPC_BIT(11)
#define NIMBUS_PPC_PROGRAM_ILLEGAL NIMBUS_PPC_BIT(12)
#define NIMBUS_PPC_PROGRAM_PRIV NIMBUS_PPC_BIT(13)
#define NIMBUS_PPC_PROGRAM_TRAP NIMBUS_PPC_BIT(14)
/* DSISR for an eciwx/ecowx while EAR[E] is clear */
#define NIMBUS_PPC_DSI_EAR_DISABLED NIMBUS_PPC_BIT(11)

/* ==== Gekko registers ================================================================================================ */
#define NIMBUS_MSR_FP NIMBUS_PPC_BIT(18)
/* HID2 bits: paired-single load/store enable (0), paired singles (2), locked cache (3), DMA cache-hit error (8) and
   its interrupt enable (12) */
#define NIMBUS_PPC_HID2_LSQE NIMBUS_PPC_BIT(0)
#define NIMBUS_PPC_HID2_PSE NIMBUS_PPC_BIT(2)
#define NIMBUS_PPC_HID2_LCE NIMBUS_PPC_BIT(3)
#define NIMBUS_PPC_HID2_DCHERR NIMBUS_PPC_BIT(8)
#define NIMBUS_PPC_HID2_DCHEE NIMBUS_PPC_BIT(12)
/* processor version a Gekko reports */
#define NIMBUS_PPC_GEKKO_PVR 0x00083214u

/* ==== host hooks ===================================================================================================== */
typedef struct NimbusCPU NimbusCPU;
typedef u64 (*NimbusPPCExternalRead)(NimbusCPU* cpu, u32 addr, u8 size);                 /* MMIO / unmapped load */
typedef void (*NimbusPPCExternalWrite)(NimbusCPU* cpu, u32 addr, u64 value, u8 size);    /* MMIO / unmapped store */
typedef u32 (*NimbusPPCExternalRead32)(NimbusCPU* cpu, u32 addr, u8 resource);           /* eciwx */
typedef void (*NimbusPPCExternalWrite32)(NimbusCPU* cpu, u32 addr, u32 value, u8 resource); /* ecowx */
typedef void* (*NimbusPPCExternalPointer)(NimbusCPU* cpu, u32 addr, u32 size);
typedef void (*NimbusPPCInstructionFallback)(NimbusCPU* cpu, u32 instruction, u32 cia); /* instruction left out */
typedef bool (*NimbusPPCHostCall)(NimbusCPU* cpu, u32 address);
typedef u32 (*NimbusPPCSPRRead)(NimbusCPU* cpu, u16 spr, u32 cia);
typedef void (*NimbusPPCSPRWrite)(NimbusCPU* cpu, u16 spr, u32 value, u32 cia);
typedef void (*NimbusPPCCacheControl)(NimbusCPU* cpu, u8 operation, u32 ea, u32 cia);

/* The native-region query: host_call(cpu, NIMBUS_PPC_HOST_CALL_NATIVE_REGION_QUERY) with the guest range in
   [external_addr, external_value]. The host answers by setting external_rid to ..._HANDLED and returns true to
   refuse native code for that range. */
#define NIMBUS_PPC_HOST_CALL_NATIVE_REGION_QUERY 0xFFFFFFFCu
#define NIMBUS_PPC_NATIVE_REGION_QUERY_PENDING 0xFEu
#define NIMBUS_PPC_NATIVE_REGION_QUERY_HANDLED 0xFFu

/* cache_control operation codes */
#define NIMBUS_PPC_CACHE_DCBST 0
#define NIMBUS_PPC_CACHE_DCBF 1
#define NIMBUS_PPC_CACHE_DCBI 2
#define NIMBUS_PPC_CACHE_ICBI 3

/* ==== CPU state ====================================================================================================== */
/* ABI: the order and types of these fields are fixed. The host reads and writes them, save states copy everything
   before external_read, and tests/abi_layout.c pins every offset. */
struct NimbusCPU {
    /* --- architected user state --- */
    u32 gpr[32];
    f64 fpr[32]; /* paired-single lane 0 */
    f64 ps1[32]; /* paired-single lane 1 */
    u32 pc, lr, ctr, cr, xer, fpscr;
    /* --- architected supervisor state --- */
    u32 msr, srr0, srr1, dar, dsisr, ear, hid2;
    u64 timebase;
    u32 sr[16];
    u32 gqr[8];
    /* --- runtime bookkeeping --- */
    u32 exception;         /* NIMBUS_PPC_EXC_* flags */
    u32 program_exception; /* NIMBUS_PPC_PROGRAM_* causes seen */
    u32 tlb_last_vps, tlb_last_index, tlb_invalidate_count;
    u32 external_addr, external_value; /* eciwx/ecowx operands; the native-region query range */
    u8 external_rid, external_read_count, external_write_count;
    u32 reserve_addr; /* lwarx/stwcx. */
    bool reserve_valid;
    u32 locked_cache_tag[512]; /* dcbz_l blocks, direct-mapped */
    bool locked_cache_valid[512];
    /* --- host hooks --- */
    NimbusPPCExternalRead external_read;
    NimbusPPCExternalWrite external_write;
    NimbusPPCExternalRead32 external_read32;
    NimbusPPCExternalWrite32 external_write32;
    NimbusPPCInstructionFallback instruction_fallback;
    NimbusPPCHostCall host_call;
    void* external_user_data;
    /* --- memory --- */
    u8* ram;
    u32 ram_size;
    NimbusPPCExternalPointer external_pointer;
    s64 downcount;
    s64 cycle_budget;
    union {
        u8* exram;
        u8* mem2;
    };
    union {
        u32 exram_size;
        u32 mem2_size;
    };
    NimbusPPCSPRRead spr_read;
    NimbusPPCSPRWrite spr_write;
    NimbusPPCCacheControl cache_control;
    /* Counts guest stores that land in main RAM while non-NULL (nimbus_ppc_set_mem_write_counter). Kept last so a
       save state that copies the leading part leaves it alone. */
    u64* ram_write_counter;
};

/* ==== out-of-line runtime (nimbus_cpu.c) ============================================================================= */
/* lifetime */
bool nimbus_cpu_init(NimbusCPU*);
bool nimbus_cpu_alloc_mem2(NimbusCPU*, u32);
void nimbus_cpu_free(NimbusCPU*);
void nimbus_cpu_reset(NimbusCPU*);

/* store observers: a process-wide journal of main-RAM stores, and a per-CPU store counter */
typedef void (*NimbusPPCMemWriteJournal)(u32 offset, u32 size, void* user);
extern NimbusPPCMemWriteJournal nimbus_ppc_mem_write_journal;
extern void* nimbus_ppc_mem_write_journal_user;
void nimbus_ppc_set_mem_write_journal(NimbusPPCMemWriteJournal, void*);
void nimbus_ppc_set_mem_write_counter(NimbusCPU*, u64*);
#define NIMBUS_PPC_HAVE_MEM_WRITE_COUNTER 1

/* Complete guest accesses: both RAM views, MEM2, MMIO through external_read/external_write, the reservation, the
   journal and the counter. The inline nimbus_mem_* accessors fall back to these. */
u64 nimbus_ppc_mem_read64_slow(NimbusCPU*, u32);
u32 nimbus_ppc_mem_read32_slow(NimbusCPU*, u32);
u16 nimbus_ppc_mem_read16_slow(NimbusCPU*, u32);
u8 nimbus_ppc_mem_read8_slow(NimbusCPU*, u32);
void nimbus_ppc_mem_write64_slow(NimbusCPU*, u32, u64);
void nimbus_ppc_mem_write32_slow(NimbusCPU*, u32, u32);
void nimbus_ppc_mem_write16_slow(NimbusCPU*, u32, u16);
void nimbus_ppc_mem_write8_slow(NimbusCPU*, u32, u8);

/* floating point: estimates */
f64 nimbus_ppc_approx_reciprocal(f64);
f64 nimbus_ppc_approx_rsqrt(f64);
bool nimbus_ppc_fres(NimbusCPU*, f64, f64*);
bool nimbus_ppc_frsqrte(NimbusCPU*, f64, f64*);
void nimbus_ppc_ps_res(NimbusCPU*, f64, f64, f64*, f64*);
void nimbus_ppc_ps_rsqrte(NimbusCPU*, f64, f64, f64*, f64*);
/* floating point: scalar arithmetic and conversion */
bool nimbus_ppc_fma_slow(NimbusCPU*, f64, f64, f64, bool, bool, bool, f64*);
bool nimbus_ppc_fctiw(NimbusCPU*, f64, bool, u64*);
void nimbus_ppc_fcmp_slow(NimbusCPU*, u8, f64, f64, bool);
void nimbus_ppc_fadds_slow(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_fsubs_slow(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_fmuls_slow(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_fdivs(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_fadd(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_fsub(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_fmul(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_fdiv(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_frsp(NimbusCPU*, u8, u8);
/* floating point: paired singles on registers */
void nimbus_ppc_ps_add_op(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_ps_sub_op(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_ps_mul_op(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_ps_div_op(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_ps_madd_op(NimbusCPU*, u8, u8, u8, u8, bool, bool);
void nimbus_ppc_ps_madds0(NimbusCPU*, u8, u8, u8, u8);
void nimbus_ppc_ps_madds1(NimbusCPU*, u8, u8, u8, u8);
void nimbus_ppc_ps_sum0(NimbusCPU*, u8, u8, u8, u8);
void nimbus_ppc_ps_sum1(NimbusCPU*, u8, u8, u8, u8);
void nimbus_ppc_ps_muls0(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_ps_muls1(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_ps_res_op(NimbusCPU*, u8, u8);
void nimbus_ppc_ps_rsqrte_op(NimbusCPU*, u8, u8);
/* floating point: FPSCR */
void nimbus_ppc_fpscr_updated(NimbusCPU*);
void nimbus_ppc_fpscr_control_updated(NimbusCPU*);
void nimbus_ppc_mtfsb0_op(NimbusCPU*, u8);
void nimbus_ppc_mtfsb1_op(NimbusCPU*, u8);
/* FPSCR result-status upkeep on the finite fast paths: 1 (default) = exact, 0 = values only (play mode) */
void nimbus_ppc_set_fp_status_exact(int);

/* integer, system, storage */
void nimbus_ppc_stwcx_op(NimbusCPU*, u8, u32, u32);
bool nimbus_ppc_add_overflowed(u32, u32, u32);
bool nimbus_ppc_trap_condition(u8, u32, u32);
void nimbus_ppc_set_xer_ov(NimbusCPU*, bool);
void nimbus_ppc_take_exception(NimbusCPU*, u32, u32, u32, u32);
void nimbus_ppc_program_exception(NimbusCPU*, u32, u32);
void nimbus_ppc_system_call_exception(NimbusCPU*, u32);
void nimbus_ppc_dsi_exception(NimbusCPU*, u32, u32, u32);
void nimbus_ppc_alignment_exception(NimbusCPU*, u32, u32);
bool nimbus_ppc_fp_available(NimbusCPU*, u32);
void nimbus_ppc_fallback_instruction(NimbusCPU*, u32, u32);
bool nimbus_ppc_host_call(NimbusCPU*, u32);
bool nimbus_ppc_native_region_available(NimbusCPU*, u32, u32);
u32 nimbus_ppc_mftb(NimbusCPU*, u16, u32);
u32 nimbus_ppc_mfspr(NimbusCPU*, u16, u32);
void nimbus_ppc_mtspr(NimbusCPU*, u16, u32, u32);
void nimbus_ppc_rfi(NimbusCPU*, u32);
void nimbus_ppc_dcbz_l(NimbusCPU*, u32, u32);
bool nimbus_ppc_psq_load(NimbusCPU*, u8, u32, bool, u8, bool, u32);
bool nimbus_ppc_psq_store(NimbusCPU*, u8, u32, bool, u8, bool, u32);
u32 nimbus_ppc_eciwx(NimbusCPU*, u32, u32);
void nimbus_ppc_ecowx(NimbusCPU*, u32, u32, u32);
void nimbus_ppc_tlbie(NimbusCPU*, u32, u32);
void nimbus_ppc_lswx(NimbusCPU*, u8, u8, u8, u32);
void nimbus_ppc_cache_control(NimbusCPU*, u8, u32, u32);
void nimbus_ppc_memory_fence(void);

/* ==== guest memory: inline accessors ================================================================================= */
/* Main-RAM offset of a guest address through either view. Clearing the uncached-view bit folds 0xC0000000 onto
   0x80000000; every address outside RAM ends up 0x20000000 or more past the base, beyond any RAM size. */
static NIMBUS_INLINE u32 nimbus_ppc_ram_offset(u32 addr) {
    return (addr & ~NIMBUS_UNCACHED_VIEW_BIT) - NIMBUS_GC_RAM_BASE;
}

/* A store to the reserved 32-byte granule, through either view, cancels a lwarx reservation. Native units that
   store to guest RAM themselves call this. */
static NIMBUS_INLINE void nimbus_ppc_store_clears_reservation(NimbusCPU* cpu, u32 addr) {
    const u32 granule_diff = (cpu->reserve_addr ^ addr) & ~NIMBUS_UNCACHED_VIEW_BIT;
    if (NIMBUS_UNLIKELY(cpu->reserve_valid) && granule_diff < 32u) cpu->reserve_valid = false;
}

/* The standalone host maps guest RAM at a fixed host address, so a RAM access needs no NimbusCPU load. */
#ifndef NIMBUS_FIXED_RAM_BASE
#if defined(__aarch64__)
#define NIMBUS_FIXED_RAM_BASE 0x3000000000ull
#else
#define NIMBUS_FIXED_RAM_BASE 0x7E0000000000ull
#endif
#endif
#define NIMBUS_FIXED_RAM_SIZE NIMBUS_GC_MAIN_RAM_SIZE
#define NIMBUS_FIXED_RAM ((u8*)(uintptr_t)NIMBUS_FIXED_RAM_BASE)

/* GX gather pipe (0xCC008000): while the host has the CP link on (sagas_gp_direct) and the shared buffer has room,
   a store appends to it; otherwise the store goes out of line through the MMIO hook. */
#define NIMBUS_GP_CAP 4096u
extern unsigned char sagas_gp_buf[];
extern unsigned sagas_gp_n;
extern int sagas_gp_direct;
#define NIMBUS_IS_GP(addr) (((addr) & 0x0FFFF000u) == 0x0C008000u)
#define NIMBUS_GP_TRY(addr, bytes, be_value)                                                                            \
    if (NIMBUS_IS_GP(addr) && sagas_gp_direct && sagas_gp_n <= NIMBUS_GP_CAP - (bytes)) {                               \
        memcpy(sagas_gp_buf + sagas_gp_n, &(be_value), (bytes));                                                       \
        sagas_gp_n += (bytes);                                                                                          \
        return;                                                                                                         \
    }

/* The 32 MiB virtual-memory window at 0x7E000000 is flat host memory published in sagas_vmem (NULL: out of line).
   The portable accessors use it; under fastmem the host maps it into the window instead. */
extern unsigned char* sagas_vmem;
#define NIMBUS_VMEM_BASE 0x7E000000u
#define NIMBUS_VMEM_SIZE 0x02000000u
#define NIMBUS_VMEM_OFF(addr, n) ((u32)((addr) - NIMBUS_VMEM_BASE) <= NIMBUS_VMEM_SIZE - (n) && sagas_vmem)

/* The locked half of the L1 data cache, 16 KiB of scratch memory at 0xE0000000 (LCEnable; video decoders write their
   pixels through it). A host that keeps it as flat memory publishes the address in sagas_lcache, and the slow paths
   reach it directly; NULL (a host that does not know the symbol) sends every access to the MMIO hooks. */
extern unsigned char* sagas_lcache;
#define NIMBUS_LCACHE_BASE 0xE0000000u
#define NIMBUS_LCACHE_SIZE 0x4000u
#define NIMBUS_LCACHE_OFF(addr, n) ((u32)((addr) - NIMBUS_LCACHE_BASE) <= NIMBUS_LCACHE_SIZE - (n) && sagas_lcache)

/* hardware registers: 0xCC000000 and the views of it (0x0C.., 0x4C.., 0x8C..) */
#define NIMBUS_IS_IO(addr) ((((addr) >> 24) | 0xC0u) == 0xCCu)
/* The embedded frame buffer window, 0xC8000000, and its views (0x08.., 0x48.., 0x88..): the CPU's peeks and pokes of the
   EFB. Neither window is RAM, so every access of either one faults on the fastmem mapping. The MMIO-first accessors
   (_io) send both straight to the out-of-line handler the fault would call, with no fault. Together the top byte
   & 0x3B == 0x08 (0x08 0x0C 0x48 0x4C 0x88 0x8C 0xC8 0xCC). */
#define NIMBUS_IS_SLOW_IO(addr) ((((addr) >> 24) & 0x3Bu) == 0x08u)

#if !defined(NIMBUS_NO_FASTMEM) && !defined(SAGAS_NO_FASTMEM) && (defined(__x86_64__) || defined(__aarch64__))
/* ---- fastmem ----
   The host reserves 4 GiB of address space at NIMBUS_FM_BASE and maps guest RAM there at its physical, 0x80000000
   and 0xC0000000 addresses, plus the VMEM window; every other guest address stays unmapped. An access is a single
   load or store at NIMBUS_FM_BASE + addr, emitted as an asm goto that records its instruction address and its
   slow-path label in the cg_extable section (two self-relative 32-bit words). The host's SIGSEGV handler finds the
   faulting instruction there and resumes at the label. */
#if defined(__x86_64__)
#if defined(__ANDROID__)
#error "nimbus-cpu: the x86-64 fastmem window at 1 GiB is for Linux hosts"
#endif
/* at 1 GiB every access encodes as a disp32 form, e.g. movbe 0x40000000(%rsi) */
#define NIMBUS_FM_BASE 0x40000000ull
#define NIMBUS_FM_BASE_OPERAND "i"(NIMBUS_FM_BASE)
#else
/* aarch64: at 128 GiB, clear of ART's heap in the low 4 GiB; the base travels in a register */
#define NIMBUS_FM_BASE 0x2000000000ull
#define NIMBUS_FM_BASE_OPERAND "r"(NIMBUS_FM)
#endif
#define NIMBUS_FM ((u8*)(uintptr_t)NIMBUS_FM_BASE)
/* Loads list sagas_fm_dep as a memory input and stores as an output, which orders guest accesses among themselves and
   against calls while NimbusCPU fields stay in registers. */
extern char sagas_fm_dep;
#define NIMBUS_FM_EXTABLE                                                                                               \
    ".pushsection cg_extable,\"a\"\n\t.balign 4\n\t.long 1b - .\n\t.long %l[slow] - .\n\t.popsection"
/* Contract for every user of these two macros: operands [v] value, [b] base, [a] guest address (a local named
   `addr`), and a label named `slow`. */
#define NIMBUS_FM_LOAD(insn, out, T)                                                                                    \
    __asm__ goto("1: " insn "\n\t" NIMBUS_FM_EXTABLE                                                                   \
                 : [v] "=r"(out)                                                                                        \
                 : [b] NIMBUS_FM_BASE_OPERAND, [a] "r"((u64)addr), "m"(sagas_fm_dep)                                    \
                 :                                                                                                      \
                 : slow)
#define NIMBUS_FM_STORE(insn, val)                                                                                      \
    __asm__ goto("1: " insn "\n\t" NIMBUS_FM_EXTABLE                                                                   \
                 : "+m"(sagas_fm_dep)                                                                                   \
                 : [v] "r"(val), [b] NIMBUS_FM_BASE_OPERAND, [a] "r"((u64)addr)                                         \
                 :                                                                                                      \
                 : slow)
/* Addresses the compiler can prove constant and in hardware space go straight to the slow path: MMIO polls, and
   gather-pipe stores (also tested at run time on the slow path, since a fault per FIFO store costs microseconds). */
#define NIMBUS_MMIO_CONST(addr) (__builtin_constant_p(addr) && ((addr) >> 24) == 0xCCu)
#define NIMBUS_GP_CONST(addr) (NIMBUS_IS_GP(addr) || NIMBUS_MMIO_CONST(addr))

#if defined(__x86_64__) && defined(__MOVBE__)
/* movbe byte-swaps inside the access, so values pass through unchanged */
#define NIMBUS_FM_LD64 "movbeq %c[b](%[a]), %q[v]"
#define NIMBUS_FM_LD32 "movbel %c[b](%[a]), %k[v]"
#define NIMBUS_FM_LD16 "movzwl %c[b](%[a]), %k[v]"
#define NIMBUS_FM_LD8 "movzbl %c[b](%[a]), %k[v]"
#define NIMBUS_FM_ST64 "movbeq %q[v], %c[b](%[a])"
#define NIMBUS_FM_ST32 "movbel %k[v], %c[b](%[a])"
#define NIMBUS_FM_ST16 "movbew %w[v], %c[b](%[a])"
#define NIMBUS_FM_ST8 "movb %b[v], %c[b](%[a])"
#define NIMBUS_FM_SV64(v) (v)
#define NIMBUS_FM_SV32(v) (v)
#define NIMBUS_FM_SV16(v) (v)
#define NIMBUS_FM_SV8(v) (v)
#define NIMBUS_FM_LV64(v) (v)
#define NIMBUS_FM_LV32(v) (v)
#elif defined(__x86_64__)
/* x86-64 without movbe (x86-64-v2 builds: AMD FX, older Intel): a plain access, wide loads swapped with bswap after
   it (the faulting instruction is still the first one, at label 1), stores take an already swapped register */
/* The host decodes only the movbe / movzx forms of a faulting access; for these plain ones it resumes at the slow
   label through cg_extable, so the table must survive --gc-sections (lld drops a section that only __start_ /
   __stop_ symbols reach): SHF_GNU_RETAIN ("R") keeps it. */
#undef NIMBUS_FM_EXTABLE
#define NIMBUS_FM_EXTABLE                                                                                               \
    ".pushsection cg_extable,\"aR\"\n\t.balign 4\n\t.long 1b - .\n\t.long %l[slow] - .\n\t.popsection"
#define NIMBUS_FM_LD64 "movq %c[b](%[a]), %q[v]\n\tbswapq %q[v]"
#define NIMBUS_FM_LD32 "movl %c[b](%[a]), %k[v]\n\tbswapl %k[v]"
#define NIMBUS_FM_LD16 "movzwl %c[b](%[a]), %k[v]"
#define NIMBUS_FM_LD8 "movzbl %c[b](%[a]), %k[v]"
#define NIMBUS_FM_ST64 "movq %q[v], %c[b](%[a])"
#define NIMBUS_FM_ST32 "movl %k[v], %c[b](%[a])"
#define NIMBUS_FM_ST16 "movw %w[v], %c[b](%[a])"
#define NIMBUS_FM_ST8 "movb %b[v], %c[b](%[a])"
#define NIMBUS_FM_SV64(v) NIMBUS_BE64(v)
#define NIMBUS_FM_SV32(v) NIMBUS_BE32(v)
#define NIMBUS_FM_SV16(v) ((u32)NIMBUS_BE16(v))
#define NIMBUS_FM_SV8(v) (v)
#define NIMBUS_FM_LV64(v) (v)
#define NIMBUS_FM_LV32(v) (v)
#else
/* aarch64: wide loads swap with rev after the access; stores take an already swapped register.
   2026-10-31 (Android RP5 groundwork): the table must survive --gc-sections here too (the first ARM64 core linked with
   "a" alone had 0 entries: lld dropped the section), so SHF_GNU_RETAIN ("R") as for the plain x86-64 forms above. */
#undef NIMBUS_FM_EXTABLE
#define NIMBUS_FM_EXTABLE                                                                                               \
    ".pushsection cg_extable,\"aR\"\n\t.balign 4\n\t.long 1b - .\n\t.long %l[slow] - .\n\t.popsection"
#if defined(NIMBUS_FM_NAKED_A64)
/* The Android release recipe: one load or store with no slow label and no byte swap, so the compiler sees the swap as C
   and can fold it. A miss faults and the host decodes this exact form (host-n6/nimbushost_fm_a64.h). */
#define NIMBUS_FM_LD64 "ldr %x[v], [%x[b], %w[a], uxtw]"
#define NIMBUS_FM_LD32 "ldr %w[v], [%x[b], %w[a], uxtw]"
#define NIMBUS_FM_LD16 "ldrh %w[v], [%x[b], %w[a], uxtw]"
#define NIMBUS_FM_LD8 "ldrb %w[v], [%x[b], %w[a], uxtw]"
#define NIMBUS_FM_ST64 "str %x[v], [%x[b], %w[a], uxtw]"
#define NIMBUS_FM_ST32 "str %w[v], [%x[b], %w[a], uxtw]"
#define NIMBUS_FM_ST16 "strh %w[v], [%x[b], %w[a], uxtw]"
#define NIMBUS_FM_ST8 "strb %w[v], [%x[b], %w[a], uxtw]"
#else
#define NIMBUS_FM_LD64 "ldr %x[v], [%x[b], %x[a]]\n\trev %x[v], %x[v]"
#define NIMBUS_FM_LD32 "ldr %w[v], [%x[b], %x[a]]\n\trev %w[v], %w[v]"
#define NIMBUS_FM_LD16 "ldrh %w[v], [%x[b], %x[a]]"
#define NIMBUS_FM_LD8 "ldrb %w[v], [%x[b], %x[a]]"
#define NIMBUS_FM_ST64 "str %x[v], [%x[b], %x[a]]"
#define NIMBUS_FM_ST32 "str %w[v], [%x[b], %x[a]]"
#define NIMBUS_FM_ST16 "strh %w[v], [%x[b], %x[a]]"
#define NIMBUS_FM_ST8 "strb %w[v], [%x[b], %x[a]]"
#endif
#define NIMBUS_FM_SV64(v) NIMBUS_BE64(v)
#define NIMBUS_FM_SV32(v) NIMBUS_BE32(v)
#define NIMBUS_FM_SV16(v) ((u32)NIMBUS_BE16(v))
#define NIMBUS_FM_SV8(v) ((u32)(v))
#define NIMBUS_FM_LV64(v) (v)
#define NIMBUS_FM_LV32(v) (v)
#endif

/* Loads. The narrow forms load into a 32-bit register (16-bit swapped after the access).
   NIMBUS_FM_NAKED_PLAIN (opt-in, 2026-10-30): the same for x86-64 WITHOUT movbe (x86-64-v2 base cores): the accesses are the plain
   mov + bswap forms above, and the host (nimbus-host-ee.basefm and later) decodes them in its fault handler like the movbe ones. The
   CFG is then the movbe core's (no asm goto), so the release IR profile applies, and BOLT is safe: no cg_extable is involved. Hosts
   without that decoder (the live host before basefm) crash on a fault in such a core; builds without the define are unchanged.
   NIMBUS_FM_NAKED (x86-64 movbe): the asm has no slow label. A miss is completed by the
   host decode-and-emulate handler, which runs the same slow functions. Constant MMIO still
   calls slow directly. The in-function call edge is what forced spills on the hit path. */
#if defined(NIMBUS_FM_NAKED_A64)
/* The "memory" clobber keeps guest accesses ordered among themselves and against calls at the machine level too: volatile
   alone let store pairing move a NimbusCPU field across an access. It adds no instructions: volatile asm already reads and
   writes all memory as far as the optimizer is concerned. */
#define NIMBUS_FM_LOAD_NAKED(insn, out) __asm__ volatile(insn : [v] "=r"(out) : [b] "r"(NIMBUS_FM), [a] "r"(addr) : "memory")
#define NIMBUS_FM_STORE_NAKED(insn, val) __asm__ volatile(insn : : [v] "r"(val), [b] "r"(NIMBUS_FM), [a] "r"(addr) : "memory")
#define NIMBUS_FM_A64_FIX64(v) NIMBUS_BE64(v)
#define NIMBUS_FM_A64_FIX32(v) NIMBUS_BE32(v)
#define NIMBUS_FM_A64_FIX16(v) __builtin_bswap16((u16)(v))
#define NIMBUS_FM_A64_FIX8(v) ((u8)(v))
#define NIMBUS_FM_READ(n, T, REG, FIX)                                                                                  \
    static NIMBUS_INLINE T nimbus_mem_read##n(NimbusCPU* cpu, u32 addr) {                                              \
        if (NIMBUS_MMIO_CONST(addr)) return nimbus_ppc_mem_read##n##_slow(cpu, addr);                                   \
        REG v;                                                                                                          \
        NIMBUS_FM_LOAD_NAKED(NIMBUS_FM_LD##n, v);                                                                       \
        return NIMBUS_FM_A64_FIX##n(v);                                                                                 \
    }
#elif defined(NIMBUS_FM_NAKED) && defined(__x86_64__) && (defined(__MOVBE__) || defined(NIMBUS_FM_NAKED_PLAIN))
#define NIMBUS_FM_LOAD_NAKED(insn, out)                                                                                 \
    __asm__ volatile(insn                                                                                               \
                     : [v] "=r"(out)                                                                                    \
                     : [b] NIMBUS_FM_BASE_OPERAND, [a] "r"((u64)addr), "m"(sagas_fm_dep))
#define NIMBUS_FM_STORE_NAKED(insn, val)                                                                                \
    __asm__ volatile(insn                                                                                               \
                     : "+m"(sagas_fm_dep)                                                                               \
                     : [v] "r"(val), [b] NIMBUS_FM_BASE_OPERAND, [a] "r"((u64)addr))
#define NIMBUS_FM_READ(n, T, REG, FIX)                                                                                  \
    static NIMBUS_INLINE T nimbus_mem_read##n(NimbusCPU* cpu, u32 addr) {                                              \
        if (NIMBUS_MMIO_CONST(addr)) return nimbus_ppc_mem_read##n##_slow(cpu, addr);                                   \
        REG v;                                                                                                          \
        NIMBUS_FM_LOAD_NAKED(NIMBUS_FM_LD##n, v);                                                                       \
        return FIX(v);                                                                                                  \
    }
#else
#define NIMBUS_FM_READ(n, T, REG, FIX)                                                                                  \
    static NIMBUS_INLINE T nimbus_mem_read##n(NimbusCPU* cpu, u32 addr) {                                              \
        if (NIMBUS_MMIO_CONST(addr)) goto slow;                                                                         \
        REG v;                                                                                                          \
        NIMBUS_FM_LOAD(NIMBUS_FM_LD##n, v, REG);                                                                        \
        return FIX(v);                                                                                                  \
    slow:                                                                                                               \
        return nimbus_ppc_mem_read##n##_slow(cpu, addr);                                                                \
    }
#endif
#define NIMBUS_FM_KEEP(v) (v)
#define NIMBUS_FM_SWAP16(v) __builtin_bswap16((u16)(v))
#define NIMBUS_FM_LOW8(v) ((u8)(v))
NIMBUS_FM_READ(64, u64, u64, NIMBUS_FM_KEEP)
NIMBUS_FM_READ(32, u32, u32, NIMBUS_FM_KEEP)
NIMBUS_FM_READ(16, u16, u32, NIMBUS_FM_SWAP16)
NIMBUS_FM_READ(8, u8, u32, NIMBUS_FM_LOW8)
/* Stores. One that misses the window tries the gather pipe, then the complete slow path.
   Naked: a variable address is the movbe alone. NIMBUS_FM_BARE_STORE deletes the runtime
   gather-pipe test too, so that call is not an edge in the caller. A FIFO or MMIO address
   faults and the host emulates it (GP_TRY, then the same slow store). A compile-time constant
   FIFO or MMIO address still calls slow directly, with no runtime branch.
   NIMBUS_FM_PRESERVE_STORE keeps the runtime gather-pipe test and calls nimbus_fm_store_cold*
   (NIMBUS_KEEPS_REGISTERS) for it, so the call does not spill the hot function. */
#if defined(NIMBUS_FM_PRESERVE_STORE)
__attribute__((NIMBUS_KEEPS_REGISTERS, cold, noinline)) void nimbus_fm_store_cold64(NimbusCPU*, u32, u64);
__attribute__((NIMBUS_KEEPS_REGISTERS, cold, noinline)) void nimbus_fm_store_cold32(NimbusCPU*, u32, u32);
__attribute__((NIMBUS_KEEPS_REGISTERS, cold, noinline)) void nimbus_fm_store_cold16(NimbusCPU*, u32, u16);
__attribute__((NIMBUS_KEEPS_REGISTERS, cold, noinline)) void nimbus_fm_store_cold8(NimbusCPU*, u32, u8);
#endif
#if defined(NIMBUS_FM_NAKED_A64)
/* one bit on the hot path: clear for every RAM view, set for the FIFO, MMIO, EFB and VMEM windows */
#define NIMBUS_FM_COLD_STORE(addr) ((addr) & 0x08000000u)
#else
#define NIMBUS_FM_COLD_STORE(addr) NIMBUS_IS_GP(addr)
#endif
#if defined(NIMBUS_FM_NAKED_A64) || (defined(NIMBUS_FM_NAKED) && defined(__x86_64__) && (defined(__MOVBE__) || defined(NIMBUS_FM_NAKED_PLAIN)))
#if defined(NIMBUS_FM_BARE_STORE)
#define NIMBUS_FM_WRITE(n, T)                                                                                           \
    static NIMBUS_INLINE void nimbus_mem_write##n(NimbusCPU* cpu, u32 addr, T value) {                                 \
        if (__builtin_constant_p(addr) && NIMBUS_GP_CONST(addr)) {                                                      \
            const T guest_order = NIMBUS_BE##n(value);                                                                  \
            NIMBUS_GP_TRY(addr, n / 8, guest_order)                                                                     \
            nimbus_ppc_mem_write##n##_slow(cpu, addr, value);                                                           \
            return;                                                                                                     \
        }                                                                                                               \
        NIMBUS_FM_STORE_NAKED(NIMBUS_FM_ST##n, NIMBUS_FM_SV##n(value));                                                 \
    }
#elif defined(NIMBUS_FM_PRESERVE_STORE)
#define NIMBUS_FM_WRITE(n, T)                                                                                           \
    static NIMBUS_INLINE void nimbus_mem_write##n(NimbusCPU* cpu, u32 addr, T value) {                                 \
        if (__builtin_constant_p(addr) && NIMBUS_GP_CONST(addr)) {                                                      \
            const T guest_order = NIMBUS_BE##n(value);                                                                  \
            NIMBUS_GP_TRY(addr, n / 8, guest_order)                                                                     \
            nimbus_ppc_mem_write##n##_slow(cpu, addr, value);                                                           \
            return;                                                                                                     \
        }                                                                                                               \
        if (NIMBUS_FM_COLD_STORE(addr)) {                                                                               \
            nimbus_fm_store_cold##n(cpu, addr, value);                                                                  \
            return;                                                                                                     \
        }                                                                                                               \
        NIMBUS_FM_STORE_NAKED(NIMBUS_FM_ST##n, NIMBUS_FM_SV##n(value));                                                 \
    }
#else
#define NIMBUS_FM_WRITE(n, T)                                                                                           \
    static NIMBUS_INLINE void nimbus_mem_write##n(NimbusCPU* cpu, u32 addr, T value) {                                 \
        if (NIMBUS_GP_CONST(addr)) {                                                                                    \
            const T guest_order = NIMBUS_BE##n(value);                                                                  \
            NIMBUS_GP_TRY(addr, n / 8, guest_order)                                                                     \
            nimbus_ppc_mem_write##n##_slow(cpu, addr, value);                                                           \
            return;                                                                                                     \
        }                                                                                                               \
        NIMBUS_FM_STORE_NAKED(NIMBUS_FM_ST##n, NIMBUS_FM_SV##n(value));                                                 \
    }
#endif
#define NIMBUS_FM_WRITE_NOGP(n, T)                                                                                      \
    static NIMBUS_INLINE void nimbus_mem_write##n##_nogp(NimbusCPU* cpu, u32 addr, T value) {                          \
        NIMBUS_FM_STORE_NAKED(NIMBUS_FM_ST##n, NIMBUS_FM_SV##n(value));                                                 \
    }
#else
#define NIMBUS_FM_WRITE(n, T)                                                                                           \
    static NIMBUS_INLINE void nimbus_mem_write##n(NimbusCPU* cpu, u32 addr, T value) {                                 \
        if (NIMBUS_GP_CONST(addr)) goto slow;                                                                           \
        NIMBUS_FM_STORE(NIMBUS_FM_ST##n, NIMBUS_FM_SV##n(value));                                                       \
        return;                                                                                                         \
    slow : {                                                                                                            \
        const T guest_order = NIMBUS_BE##n(value);                                                                      \
        NIMBUS_GP_TRY(addr, n / 8, guest_order)                                                                         \
    }                                                                                                                   \
        nimbus_ppc_mem_write##n##_slow(cpu, addr, value);                                                               \
    }
/* Stores based on r1 (stack) or r2/r13 (small-data areas) skip the gather-pipe test: those registers never point at
   the FIFO, and if one did, the store would fault and the host would still emulate it exactly. */
#define NIMBUS_FM_WRITE_NOGP(n, T)                                                                                      \
    static NIMBUS_INLINE void nimbus_mem_write##n##_nogp(NimbusCPU* cpu, u32 addr, T value) {                          \
        NIMBUS_FM_STORE(NIMBUS_FM_ST##n, NIMBUS_FM_SV##n(value));                                                       \
        return;                                                                                                         \
    slow:                                                                                                               \
        nimbus_mem_write##n(cpu, addr, value);                                                                          \
    }
#endif
NIMBUS_FM_WRITE(64, u64)
NIMBUS_FM_WRITE(32, u32)
NIMBUS_FM_WRITE(16, u16)
NIMBUS_FM_WRITE(8, u8)
/* Stack and small-data stores skip the compile-time gather-pipe test. A FIFO address in one of
   those registers faults, and the host emulates that store exactly. */
NIMBUS_FM_WRITE_NOGP(64, u64)
NIMBUS_FM_WRITE_NOGP(32, u32)
NIMBUS_FM_WRITE_NOGP(16, u16)
NIMBUS_FM_WRITE_NOGP(8, u8)

#else
/* ---- portable: fixed-address RAM first, then the VMEM window, then out of line ---- */
#define NIMBUS_PORTABLE_ACCESS(n, T)                                                                                    \
    static NIMBUS_INLINE T nimbus_mem_read##n(NimbusCPU* cpu, u32 addr) {                                              \
        const u32 off = nimbus_ppc_ram_offset(addr);                                                                    \
        const u8* src = NULL;                                                                                           \
        if (NIMBUS_LIKELY(off <= NIMBUS_FIXED_RAM_SIZE - (n / 8))) src = NIMBUS_FIXED_RAM + off;                        \
        else if (NIMBUS_UNLIKELY(NIMBUS_VMEM_OFF(addr, n / 8))) src = sagas_vmem + (addr - NIMBUS_VMEM_BASE);           \
        if (src == NULL) return nimbus_ppc_mem_read##n##_slow(cpu, addr);                                               \
        T raw;                                                                                                          \
        memcpy(&raw, src, n / 8);                                                                                       \
        return NIMBUS_BE##n(raw);                                                                                       \
    }                                                                                                                   \
    static NIMBUS_INLINE void nimbus_mem_write##n(NimbusCPU* cpu, u32 addr, T value) {                                 \
        const u32 off = nimbus_ppc_ram_offset(addr);                                                                    \
        const T guest_order = NIMBUS_BE##n(value);                                                                      \
        if (NIMBUS_LIKELY(off <= NIMBUS_FIXED_RAM_SIZE - (n / 8))) {                                                    \
            memcpy(NIMBUS_FIXED_RAM + off, &guest_order, n / 8);                                                        \
            return;                                                                                                     \
        }                                                                                                               \
        NIMBUS_GP_TRY(addr, n / 8, guest_order)                                                                         \
        if (NIMBUS_UNLIKELY(NIMBUS_VMEM_OFF(addr, n / 8))) {                                                            \
            memcpy(sagas_vmem + (addr - NIMBUS_VMEM_BASE), &guest_order, n / 8);                                        \
            return;                                                                                                     \
        }                                                                                                               \
        nimbus_ppc_mem_write##n##_slow(cpu, addr, value);                                                               \
    }                                                                                                                   \
    static NIMBUS_INLINE void nimbus_mem_write##n##_nogp(NimbusCPU* cpu, u32 addr, T value) {                          \
        nimbus_mem_write##n(cpu, addr, value);                                                                          \
    }
NIMBUS_PORTABLE_ACCESS(64, u64)
NIMBUS_PORTABLE_ACCESS(32, u32)
NIMBUS_PORTABLE_ACCESS(16, u16)
NIMBUS_PORTABLE_ACCESS(8, u8)
#endif

/* MMIO-first accessors, for code that reaches hardware registers through pointers (SDK SI/VI/GX FIFO/DSP code): test
   the hardware range first instead of faulting on every access. */
#define NIMBUS_IO_ACCESS(n, T)                                                                                          \
    static NIMBUS_INLINE T nimbus_mem_read##n##_io(NimbusCPU* cpu, u32 addr) {                                         \
        return NIMBUS_UNLIKELY(NIMBUS_IS_SLOW_IO(addr)) ? nimbus_ppc_mem_read##n##_slow(cpu, addr)                           \
                                                   : nimbus_mem_read##n(cpu, addr);                                     \
    }                                                                                                                   \
    static NIMBUS_INLINE void nimbus_mem_write##n##_io(NimbusCPU* cpu, u32 addr, T value) {                            \
        if (NIMBUS_LIKELY(!NIMBUS_IS_SLOW_IO(addr))) {                                                                       \
            nimbus_mem_write##n(cpu, addr, value);                                                                      \
            return;                                                                                                     \
        }                                                                                                               \
        const T guest_order = NIMBUS_BE##n(value);                                                                      \
        NIMBUS_GP_TRY(addr, n / 8, guest_order)                                                                         \
        nimbus_ppc_mem_write##n##_slow(cpu, addr, value);                                                               \
    }
NIMBUS_IO_ACCESS(8, u8)
NIMBUS_IO_ACCESS(16, u16)
NIMBUS_IO_ACCESS(32, u32)
NIMBUS_IO_ACCESS(64, u64)

/* ==== floating point: shared definitions and inline fast paths ======================================================= */
/* FPSCR fields (bit numbers in the manual's MSB-first order) */
#define NIMBUS_FPSCR_FX NIMBUS_PPC_BIT(0)
#define NIMBUS_FPSCR_FEX NIMBUS_PPC_BIT(1)
#define NIMBUS_FPSCR_VX NIMBUS_PPC_BIT(2)
#define NIMBUS_FPSCR_XX NIMBUS_PPC_BIT(6)
#define NIMBUS_FPSCR_FR NIMBUS_PPC_BIT(13)
#define NIMBUS_FPSCR_FI NIMBUS_PPC_BIT(14)
#define NIMBUS_FPSCR_FPRF_SHIFT 12 /* FPRF is bits 15-19: the class bit then the four FPCC bits */
#define NIMBUS_FPSCR_FPRF (0x1Fu << NIMBUS_FPSCR_FPRF_SHIFT)
#define NIMBUS_FPSCR_FPCC (0x0Fu << NIMBUS_FPSCR_FPRF_SHIFT)
#define NIMBUS_FPSCR_NI NIMBUS_PPC_BIT(29)
#define NIMBUS_FPSCR_RN 0x3u /* bits 30-31 */
/* the sticky invalid-operation bits: VXSNAN..VXVC (7-12), VXSOFT (21), VXSQRT (22), VXCVI (23) */
#define NIMBUS_FPSCR_VX_ALL (0x01F80000u | 0x00000700u)

/* IEEE double fields */
#define NIMBUS_F64_EXP 0x7FF0000000000000ull
#define NIMBUS_F64_FRAC 0x000FFFFFFFFFFFFFull
static NIMBUS_INLINE u64 nimbus_ppc_f64_bits_(f64 v) {
    u64 b;
    memcpy(&b, &v, sizeof b);
    return b;
}
static NIMBUS_INLINE f64 nimbus_ppc_f64_value_(u64 b) {
    f64 v;
    memcpy(&v, &b, sizeof v);
    return v;
}
#define NIMBUS_PPC_F64_FINITE_(v) ((nimbus_ppc_f64_bits_(v) & NIMBUS_F64_EXP) != NIMBUS_F64_EXP)
static NIMBUS_INLINE bool nimbus_f64_denormal_bits(u64 b) {
    return ((b & 0x7FFFFFFFFFFFFFFFull) - 1ull) < NIMBUS_F64_FRAC;
}

/* FPRF result class, built from its five bits C (0x10), FL (0x08), FG (0x04), FE (0x02), FU (0x01):
     NaN: C|FU. Otherwise FE for a zero, else FL or FG by sign; FU added for an infinity; C added for a denormal and
     for -0. (QNaN 0x11, -inf 0x09, +inf 0x05, -denormal 0x18, +denormal 0x14, -0 0x12, +0 0x02, -normal 0x08,
     +normal 0x04.) */
static NIMBUS_INLINE u32 nimbus_fprf_class(bool neg, bool exp_max, bool exp_zero, bool frac_zero) {
    if (exp_max && !frac_zero) return 0x11u;
    const bool zero = exp_zero && frac_zero, denormal = exp_zero && !frac_zero;
    u32 cls = zero ? 0x02u : neg ? 0x08u : 0x04u;
    if (exp_max) cls |= 0x01u;
    if (denormal || (zero && neg)) cls |= 0x10u;
    return cls;
}
/* A value's bit pattern kept opaque to the optimiser, for classifying it by its bits. Without the barrier a compiler
   may rewrite "every bit but the sign is zero" as a floating compare with 0.0, which the host's denormals-are-zero
   mode (set for FPSCR[NI]) answers "zero" for a denormal. */
static NIMBUS_INLINE u64 nimbus_f64_raw(f64 v) {
    u64 b;
    memcpy(&b, &v, sizeof b);
    __asm__("" : "+r"(b));
    return b;
}
static NIMBUS_INLINE u32 nimbus_f32_raw(f32 v) {
    u32 b;
    memcpy(&b, &v, sizeof b);
    __asm__("" : "+r"(b));
    return b;
}
static NIMBUS_INLINE u32 nimbus_ppc_classify_f32_(f32 value) {
    const u32 b = nimbus_f32_raw(value);
    const u32 exp = b & 0x7F800000u, frac = b & 0x007FFFFFu;
    return nimbus_fprf_class(b >> 31, exp == 0x7F800000u, exp == 0, frac == 0);
}
static NIMBUS_INLINE u32 nimbus_ppc_classify_f64_(f64 value) {
    const u64 b = nimbus_f64_raw(value);
    const u64 exp = b & NIMBUS_F64_EXP, frac = b & NIMBUS_F64_FRAC;
    return nimbus_fprf_class(b >> 63, exp == NIMBUS_F64_EXP, exp == 0, frac == 0);
}
static NIMBUS_INLINE u32 nimbus_fpscr_with_fprf(u32 fpscr, u32 fprf) {
    return (fpscr & ~NIMBUS_FPSCR_FPRF) | (fprf << NIMBUS_FPSCR_FPRF_SHIFT);
}
/* Recompute the two summary bits: VX is the OR of the sticky invalid bits; FEX is set when any exception bit
   (VX, OX, UX, ZX, XX: bits 2-6) has its enable bit (VE, OE, UE, ZE, XE: bits 24-28) set. */
static NIMBUS_INLINE u32 nimbus_fpscr_summarise(u32 fpscr) {
    u32 out = fpscr & ~(NIMBUS_FPSCR_VX | NIMBUS_FPSCR_FEX);
    if (out & NIMBUS_FPSCR_VX_ALL) out |= NIMBUS_FPSCR_VX;
    const u32 raised = (out >> 22) & 0xF8u, enabled = out & 0xF8u;
    if (raised & enabled) out |= NIMBUS_FPSCR_FEX;
    return out;
}
/* Double -> single as the FPU rounds it. Under FPSCR[NI] a value below the single normal range, before or after
   rounding, becomes a zero of the same sign. */
static NIMBUS_INLINE f32 nimbus_round_single(u32 fpscr, f64 v) {
    if (NIMBUS_LIKELY(!(fpscr & NIMBUS_FPSCR_NI))) return (f32)v;
    const u64 vb = nimbus_ppc_f64_bits_(v);
    const u32 sign = (u32)(vb >> 32) & 0x80000000u;
    u32 out = sign; /* the flushed result */
    if ((vb & ~(1ull << 63)) >= 0x3810000000000000ull) { /* |v| >= 2^-126 */
        const f32 r = (f32)v;
        memcpy(&out, &r, sizeof out);
        if ((out & 0x7F800000u) == 0 && (out & 0x007FFFFFu) != 0) out = sign;
    }
    f32 result;
    memcpy(&result, &out, sizeof result);
    return result;
}
/* A finite single-precision arithmetic result v goes to both lanes of frD; an inexact rounding sets FI, FR (rounded
   up in magnitude) and XX (with FX when newly set); FPRF comes from the single. */
static NIMBUS_INLINE void nimbus_ppc_single_result_(NimbusCPU* cpu, u8 d, f64 v) {
    const f32 r = nimbus_round_single(cpu->fpscr, v);
    const f64 widened = (f64)r;
    u32 fpscr = cpu->fpscr & ~(NIMBUS_FPSCR_FI | NIMBUS_FPSCR_FR);
    if (NIMBUS_UNLIKELY(widened != v)) {
        const u32 newly = (fpscr & NIMBUS_FPSCR_XX) ? 0u : NIMBUS_FPSCR_FX;
        fpscr = nimbus_fpscr_summarise(fpscr | newly | NIMBUS_FPSCR_XX) | NIMBUS_FPSCR_FI;
        if (__builtin_fabs(widened) > __builtin_fabs(v)) fpscr |= NIMBUS_FPSCR_FR;
    }
    cpu->fpr[d] = cpu->ps1[d] = widened;
    cpu->fpscr = nimbus_fpscr_with_fprf(fpscr, nimbus_ppc_classify_f32_(r));
}
/* fmuls/fmadds/ps_mul* round the multiplier to 25 significant bits first (the implicit one and 24 fraction bits).
   This is that rounding for a normal or zero multiplier: half up on the magnitude, by adding bit 27's weight and
   clearing fraction bits 0-27. A carry may run into the exponent, as it does in the hardware. */
static NIMBUS_INLINE f64 nimbus_multiplier25(u64 cb) {
    return nimbus_ppc_f64_value_((cb + 0x8000000ull) & ~0xFFFFFFFull);
}

/* ---- Gekko floating-point value rules ----
   Pure functions shared by the runtime (nimbus_cpu.c) and the value-based paired-single helpers
   (nimbus_fp_inline.h), so both follow one definition. */
#define NIMBUS_F64_QUIET_BIT (1ull << 51)
static inline f64 nimbus_f64_quiet(f64 v) { return nimbus_ppc_f64_value_(nimbus_ppc_f64_bits_(v) | NIMBUS_F64_QUIET_BIT); }
static inline f64 nimbus_f64_default_nan(void) { return nimbus_ppc_f64_value_(NIMBUS_F64_EXP | NIMBUS_F64_QUIET_BIT); }

/* The multiplier operand of fmuls, fmadds and the ps_mul/ps_madd forms: a normal value keeps 25 significant bits (rounded half
   up on the magnitude). A denormal keeps its bits down to the same cut moved down by its leading zeros; one with
   nothing left below the cut is used unchanged. */
static NIMBUS_COLD_HELPER f64 nimbus_gekko_multiplier_denormal_(u64 b, f64 value) {
    const int leading_zeros = __builtin_clzll(b & NIMBUS_F64_FRAC) - 11; /* inside the 52-bit fraction */
    const int dropped = 28 - leading_zeros;
    if (dropped <= 0) return value;
    const u64 half = 1ull << (dropped - 1);
    return nimbus_ppc_f64_value_((b + half) & ~((half << 1) - 1u));
}
static inline f64 nimbus_gekko_multiplier(f64 value) {
    const u64 b = nimbus_ppc_f64_bits_(value);
    if (NIMBUS_LIKELY(!nimbus_f64_denormal_bits(b))) return nimbus_multiplier25(b);
    return nimbus_gekko_multiplier_denormal_(b, value);
}

/* Fused multiply-add for a single-precision result: a * multiplier(c) + addend in double. When the double result
   lies exactly halfway between two singles under round-to-nearest (FPSCR[RN] = 0), the later double->single
   rounding would round twice; the result then moves one ulp toward the exact sum, whose error is recovered with an
   error-free transformation. */
static NIMBUS_COLD_HELPER f64 nimbus_fused_single_tie_(f64 a, f64 m, f64 addend, f64 r, u64 rb) {
    const f64 gap = addend - r;
    const f64 error = __builtin_fma(a, m, gap) + (addend - (r + gap));
    if (error == 0.0) return r;
    const bool away_from_zero = (error > 0.0) == (r > 0.0);
    return nimbus_ppc_f64_value_(away_from_zero ? rb + 1u : rb - 1u);
}
static inline f64 nimbus_fused_single(u32 fpscr, f64 a, f64 c, f64 addend) {
    const f64 m = nimbus_gekko_multiplier(c);
    const f64 r = __builtin_fma(a, m, addend);
    const u64 rb = nimbus_ppc_f64_bits_(r);
    const bool single_tie = (rb & 0x1FFFFFFFull) == 0x10000000ull;
    if (NIMBUS_LIKELY(!single_tie || (fpscr & NIMBUS_FPSCR_RN) != 0)) return r;
    return nimbus_fused_single_tie_(a, m, addend, r, rb);
}

/* One lane of a paired-single result: the first NaN operand in operand order propagates, quietened; a NaN the
   operation creates from ordinary operands becomes the default NaN. */
static inline f64 nimbus_lane2(f64 x, f64 y, f64 r) {
    if (NIMBUS_LIKELY(!__builtin_isunordered(x, y))) return r != r ? nimbus_f64_default_nan() : r;
    return nimbus_f64_quiet(x != x ? x : y);
}
static inline f64 nimbus_lane3(f64 x, f64 y, f64 z, f64 r) {
    if (NIMBUS_LIKELY(!__builtin_isunordered(x, y) && z == z)) return r != r ? nimbus_f64_default_nan() : r;
    return nimbus_f64_quiet(x != x ? x : y != y ? y : z);
}

/* Scalar single-precision fast paths: finite results stay inline, everything else goes out of line. */
#define NIMBUS_SINGLE_FAST(name, OP)                                                                                    \
    static NIMBUS_INLINE void nimbus_ppc_##name##_fast_(NimbusCPU* cpu, u8 d, u8 a, u8 b) {                            \
        const f64 v = cpu->fpr[a] OP cpu->fpr[b];                                                                       \
        if (NIMBUS_LIKELY(NIMBUS_PPC_F64_FINITE_(v))) nimbus_ppc_single_result_(cpu, d, v);                             \
        else nimbus_ppc_##name##_slow(cpu, d, a, b);                                                                    \
    }
NIMBUS_SINGLE_FAST(fadds, +)
NIMBUS_SINGLE_FAST(fsubs, -)
#undef NIMBUS_SINGLE_FAST
/* fmuls: a denormal multiplier needs the general rounding, so it goes out of line with the non-finite results */
static NIMBUS_INLINE void nimbus_ppc_fmuls_fast_(NimbusCPU* cpu, u8 d, u8 a, u8 c) {
    const u64 cb = nimbus_ppc_f64_bits_(cpu->fpr[c]);
    if (NIMBUS_LIKELY(!nimbus_f64_denormal_bits(cb))) {
        const f64 v = cpu->fpr[a] * nimbus_multiplier25(cb);
        if (NIMBUS_LIKELY(NIMBUS_PPC_F64_FINITE_(v))) {
            nimbus_ppc_single_result_(cpu, d, v);
            return;
        }
    }
    nimbus_ppc_fmuls_slow(cpu, d, a, c);
}
/* FPCC and CR field crfd get FL (8), FG (4) or FE (2); unordered operands go out of line */
static NIMBUS_INLINE void nimbus_ppc_fcmp_fast_(NimbusCPU* cpu, u8 crfd, f64 a, f64 b, bool ordered) {
    if (NIMBUS_UNLIKELY(__builtin_isunordered(a, b))) {
        nimbus_ppc_fcmp_slow(cpu, crfd, a, b, ordered);
        return;
    }
    const u32 cc = (a < b) ? 8u : (a == b) ? 2u : 4u;
    const u32 shift = 4u * (7u - crfd);
    cpu->fpscr = (cpu->fpscr & ~NIMBUS_FPSCR_FPCC) | (cc << NIMBUS_FPSCR_FPRF_SHIFT);
    cpu->cr = (cpu->cr & ~(0xFu << shift)) | (cc << shift);
}
/* fmadd/fmsub/fnmadd/fnmsub and their single forms, inline when no operand is infinite or NaN (so neither is the
   result and no exception bit changes), a single form's multiplier is not denormal, and a round-to-nearest single
   result is not an exact tie (that needs the exact residual). Result and FPRF then equal the full path's. */
static NIMBUS_INLINE bool nimbus_ppc_fma_fast_(NimbusCPU* cpu, f64 a, f64 c, f64 b, bool single, bool subtract,
                                               bool negative, f64* out) {
    const u64 ab = nimbus_ppc_f64_bits_(a), bb = nimbus_ppc_f64_bits_(b), cb = nimbus_ppc_f64_bits_(c);
    const bool special = ((ab & NIMBUS_F64_EXP) == NIMBUS_F64_EXP) | ((bb & NIMBUS_F64_EXP) == NIMBUS_F64_EXP) |
                         ((cb & NIMBUS_F64_EXP) == NIMBUS_F64_EXP);
    if (NIMBUS_LIKELY(!special) && !(single && nimbus_f64_denormal_bits(cb))) {
        const f64 addend = subtract ? -b : b;
        f64 r = __builtin_fma(a, single ? nimbus_multiplier25(cb) : c, addend);
        const bool tie = single && (cpu->fpscr & NIMBUS_FPSCR_RN) == 0 &&
                         (nimbus_ppc_f64_bits_(r) & 0x1FFFFFFFull) == 0x10000000ull;
        if (NIMBUS_LIKELY(!tie)) {
            if (single) r = (f64)(f32)r;
#if defined(__aarch64__)
            __asm__("" : "+w"(r));   /* AArch64 selects -fma() as fnmadd, which gives +0 on an exact zero where PowerPC and x86 give -0 */
#endif
            if (negative) r = -r;
            const u32 cls = single ? nimbus_ppc_classify_f32_((f32)r) : nimbus_ppc_classify_f64_(r);
            cpu->fpscr = nimbus_fpscr_with_fprf(cpu->fpscr, cls);
            *out = r;
            return true;
        }
    }
    return nimbus_ppc_fma_slow(cpu, a, c, b, single, subtract, negative, out);
}

/* NIMBUS_CPU_INLINE_FP / NIMBUS_CPU_INLINE_FMA (default 0): 0 = every caller calls one out-of-line copy of each fast
   path (nimbus_cpu.c, *_ool), 1 = each caller gets its own inline copy. Inlining adds ~100-200 bytes per FP site and
   measured ~7% slower on gameplay. */
#if !defined(NIMBUS_CPU_INLINE_FP) && defined(SAGAS_CPU_INLINE_FP)
#define NIMBUS_CPU_INLINE_FP SAGAS_CPU_INLINE_FP
#endif
#if !defined(NIMBUS_CPU_INLINE_FMA) && defined(SAGAS_CPU_INLINE_FMA)
#define NIMBUS_CPU_INLINE_FMA SAGAS_CPU_INLINE_FMA
#endif
#ifndef NIMBUS_CPU_INLINE_FP
#define NIMBUS_CPU_INLINE_FP 0
#endif
#ifndef NIMBUS_CPU_INLINE_FMA
#define NIMBUS_CPU_INLINE_FMA 0
#endif
void nimbus_ppc_fadds_ool(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_fsubs_ool(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_fmuls_ool(NimbusCPU*, u8, u8, u8);
void nimbus_ppc_fcmp_ool(NimbusCPU*, u8, f64, f64, bool);
bool nimbus_ppc_fma_ool(NimbusCPU*, f64, f64, f64, bool, bool, bool, f64*);
#if NIMBUS_CPU_INLINE_FP
#define NIMBUS_FP_ENTRY(name) nimbus_ppc_##name##_fast_
#else
#define NIMBUS_FP_ENTRY(name) nimbus_ppc_##name##_ool
#endif
static NIMBUS_INLINE void nimbus_ppc_fadds(NimbusCPU* cpu, u8 d, u8 a, u8 b) { NIMBUS_FP_ENTRY(fadds)(cpu, d, a, b); }
static NIMBUS_INLINE void nimbus_ppc_fsubs(NimbusCPU* cpu, u8 d, u8 a, u8 b) { NIMBUS_FP_ENTRY(fsubs)(cpu, d, a, b); }
static NIMBUS_INLINE void nimbus_ppc_fmuls(NimbusCPU* cpu, u8 d, u8 a, u8 c) { NIMBUS_FP_ENTRY(fmuls)(cpu, d, a, c); }
static NIMBUS_INLINE void nimbus_ppc_fcmp(NimbusCPU* cpu, u8 crfd, f64 a, f64 b, bool ordered) {
    NIMBUS_FP_ENTRY(fcmp)(cpu, crfd, a, b, ordered);
}
#if NIMBUS_CPU_INLINE_FMA
#define NIMBUS_FMA_ENTRY nimbus_ppc_fma_fast_
#else
#define NIMBUS_FMA_ENTRY nimbus_ppc_fma_ool
#endif
static NIMBUS_INLINE bool nimbus_ppc_fma(NimbusCPU* cpu, f64 a, f64 c, f64 b, bool single, bool subtract,
                                         bool negative, f64* out) {
    return NIMBUS_FMA_ENTRY(cpu, a, c, b, single, subtract, negative, out);
}

/* MSR[FP] test ahead of an FP instruction. Forced inline: Clang otherwise left it out of line in matched C (2.2%). */
#if defined(NIMBUS_NO_INL_FPCHK) || defined(SAGAS_NO_INL_FPCHK)
#define NIMBUS_FPCHK_INLINE inline
#else
#define NIMBUS_FPCHK_INLINE NIMBUS_INLINE
#endif
static NIMBUS_FPCHK_INLINE bool nimbus_ppc_fp_available_inline(NimbusCPU* cpu, u32 cia) {
    if (NIMBUS_LIKELY(cpu->msr & NIMBUS_MSR_FP)) return true;
    return nimbus_ppc_fp_available(cpu, cia);
}

/* ==== paired-single quantization ===================================================================================== */
/* A GQR holds a store half (type in bits 29-31, scale in bits 18-23) and a load half (type in bits 13-15, scale in
   bits 2-7). Types: 0 single float, 4 u8, 5 u16, 6 s8, 7 s16; 1-3 are illegal. For the integer types bit 0 of the
   type selects 16-bit elements and bit 1 selects signed. The conversions below are pure functions of the element
   bits, shared by the inline accessors and the out-of-line ones in nimbus_cpu.c. */
static NIMBUS_INLINE f64 nimbus_pow2(s32 k) { return nimbus_ppc_f64_value_((u64)(1023 + k) << 52); }
static NIMBUS_INLINE s32 nimbus_gqr_scale(u32 field) { return nimbus_sign_extend(field & 0x3Fu, 6); }
static NIMBUS_INLINE u32 nimbus_psq_size(u32 type) { return type == 0 ? 4u : 1u << (type & 1u); }
#define NIMBUS_PSQ_LOAD_TYPE(gqr) (((gqr) >> 16) & 7u)
#define NIMBUS_PSQ_LOAD_SCALE(gqr) nimbus_gqr_scale((gqr) >> 24)
#define NIMBUS_PSQ_STORE_TYPE(gqr) ((gqr) & 7u)
#define NIMBUS_PSQ_STORE_SCALE(gqr) nimbus_gqr_scale((gqr) >> 8)

/* A single's bits widened to the double the FPR holds, by moving fields (a denormal single stays exact; a signalling
   NaN keeps its payload). */
static NIMBUS_COLD_HELPER f64 nimbus_psq_f32_slow_(u32 bits) {
    const u32 exp = (bits >> 23) & 0xFFu, frac = bits & 0x007FFFFFu;
    const u64 sign = (u64)(bits >> 31) << 63;
    if (exp == 0 && frac != 0) {
        /* normalise: lead = position of the top set bit (0..22); the value is 1.x * 2^(lead - 149) */
        const int lead = 31 - __builtin_clz(frac);
        const u64 mant = ((u64)frac << (52 - lead)) & NIMBUS_F64_FRAC;
        return nimbus_ppc_f64_value_(sign | ((u64)(1023 - 149 + lead) << 52) | mant);
    }
    /* zero keeps exponent 0; infinity and NaN take the all-ones exponent; the fraction moves up 29 bits */
    const u64 exp64 = exp ? NIMBUS_F64_EXP : 0;
    return nimbus_ppc_f64_value_(sign | exp64 | ((u64)frac << 29));
}
static inline f64 nimbus_psq_f32(u32 bits) {
    if (NIMBUS_LIKELY(((bits & 0x7F800000u) - 0x00800000u) < 0x7F000000u || (bits & 0x007FFFFFu) == 0u)) {
        f32 f;
        memcpy(&f, &bits, sizeof f);
        return (f64)f;
    }
    return nimbus_psq_f32_slow_(bits);
}
/* The bits a single-precision quantized store writes: the value rounded to single, with a single denormal written
   as +0. */
static NIMBUS_INLINE u32 nimbus_psq_store_f32(f64 value) {
    const f32 s = (f32)value;
    u32 bits;
    memcpy(&bits, &s, sizeof bits);
    const bool denormal = (bits & 0x7F800000u) == 0 && (bits & 0x007FFFFFu) != 0;
    return denormal ? 0u : bits;
}
/* integer element -> value: sign-extended for the signed types, times 2^-scale, rounded to single */
static NIMBUS_INLINE f64 nimbus_psq_dequantize(u32 raw, u32 type, s32 scale) {
    const int width = (type & 1u) ? 16 : 8;
    const s32 n = (type & 2u) ? nimbus_sign_extend(raw, width) : (s32)raw;
    return (f64)(f32)((f64)n * nimbus_pow2(-scale));
}
/* value * 2^scale truncated toward zero and saturated to [lo, hi]; NaN gives hi and infinities their own end */
static NIMBUS_INLINE s64 nimbus_psq_saturate(f64 value, s64 lo, s64 hi, s32 scale) {
    if (__builtin_isinf(value)) return value < 0.0 ? lo : hi;
    if (value != value) return hi;
    const f64 t = __builtin_trunc(value * nimbus_pow2(scale));
    return t >= (f64)hi ? hi : t <= (f64)lo ? lo : (s64)t;
}
/* value -> integer element bits for an integer type: saturated to the element's range */
static NIMBUS_INLINE u32 nimbus_psq_quantize(f64 value, u32 type, s32 scale) {
    const int width = (type & 1u) ? 16 : 8;
    const s64 span = (s64)1 << width;
    const s64 lo = (type & 2u) ? -(span >> 1) : 0;
    return (u32)nimbus_psq_saturate(value, lo, lo + span - 1, scale) & (u32)(span - 1);
}
/* the fast-path precondition for one element: unit enabled (HID2[PSE], and LSQE unless indexed), a legal type, and
   a float element 4-byte aligned */
static NIMBUS_INLINE bool nimbus_psq_element_fast(const NimbusCPU* cpu, u32 type, u32 ea, bool indexed) {
    const bool unit = (cpu->hid2 & NIMBUS_PPC_HID2_PSE) && (indexed || (cpu->hid2 & NIMBUS_PPC_HID2_LSQE));
    const bool shape = type == 0 ? (ea & 3u) == 0 : type >= 4u;
    return unit && shape;
}
#define NIMBUS_PSQ_OK(cpu, type, ea, indexed) nimbus_psq_element_fast((cpu), (type), (ea), (indexed))

#if !defined(NIMBUS_NO_PSQ_INLINE) && !defined(SAGAS_NO_PSQ_INLINE)
/* psq_l/psq_st inline: elements go through the inline nimbus_mem_* (so quantized vertex stores to the gather pipe stay
   on its fast path). Illegal types, a disabled unit and misaligned float elements go out of line, which raises. */
static NIMBUS_INLINE f64 nimbus_psq_load_value(NimbusCPU* cpu, u32 ea, u32 type, s32 scale) {
    if (type == 0) return nimbus_psq_f32(nimbus_mem_read32(cpu, ea));
    const u32 raw = (type & 1u) ? (u32)nimbus_mem_read16(cpu, ea) : (u32)nimbus_mem_read8(cpu, ea);
    return nimbus_psq_dequantize(raw, type, scale);
}
static NIMBUS_INLINE void nimbus_psq_store_value(NimbusCPU* cpu, u32 ea, u32 type, s32 scale, f64 value) {
    if (type == 0) nimbus_mem_write32(cpu, ea, nimbus_psq_store_f32(value));
    else if (type & 1u) nimbus_mem_write16(cpu, ea, (u16)nimbus_psq_quantize(value, type, scale));
    else nimbus_mem_write8(cpu, ea, (u8)nimbus_psq_quantize(value, type, scale));
}
static NIMBUS_INLINE bool nimbus_ppc_psq_load_inline(NimbusCPU* cpu, u8 frd, u32 ea, bool w, u8 gqr_index,
                                                     bool indexed, u32 cia) {
    const u32 gqr = cpu->gqr[gqr_index & 7u], type = NIMBUS_PSQ_LOAD_TYPE(gqr);
    const u32 ea1 = ea + nimbus_psq_size(type);
    const bool fast = nimbus_psq_element_fast(cpu, type, ea, indexed) &&
                      (w || nimbus_psq_element_fast(cpu, type, ea1, indexed));
    if (NIMBUS_UNLIKELY(!fast)) return nimbus_ppc_psq_load(cpu, frd, ea, w, gqr_index, indexed, cia);
    const s32 scale = NIMBUS_PSQ_LOAD_SCALE(gqr);
    const f64 lane0 = nimbus_psq_load_value(cpu, ea, type, scale);
    const f64 lane1 = w ? 1.0 : nimbus_psq_load_value(cpu, ea1, type, scale);
    cpu->fpr[frd] = lane0;
    cpu->ps1[frd] = lane1;
    return true;
}
static NIMBUS_INLINE bool nimbus_ppc_psq_store_inline(NimbusCPU* cpu, u8 frs, u32 ea, bool w, u8 gqr_index,
                                                      bool indexed, u32 cia) {
    const u32 gqr = cpu->gqr[gqr_index & 7u], type = NIMBUS_PSQ_STORE_TYPE(gqr);
    const u32 ea1 = ea + nimbus_psq_size(type);
    const bool fast = nimbus_psq_element_fast(cpu, type, ea, indexed) &&
                      (w || nimbus_psq_element_fast(cpu, type, ea1, indexed));
    if (NIMBUS_UNLIKELY(!fast)) return nimbus_ppc_psq_store(cpu, frs, ea, w, gqr_index, indexed, cia);
    const s32 scale = NIMBUS_PSQ_STORE_SCALE(gqr);
    nimbus_psq_store_value(cpu, ea, type, scale, cpu->fpr[frs]);
    if (!w) nimbus_psq_store_value(cpu, ea1, type, scale, cpu->ps1[frs]);
    return true;
}
#else
/* without the inline forms, the quantized accesses always run out of line */
#define nimbus_ppc_psq_load_inline nimbus_ppc_psq_load
#define nimbus_ppc_psq_store_inline nimbus_ppc_psq_store
#endif

#endif /* NIMBUS_CPU_H */
