// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// ADR-PS2-1 v1 (Draft v0 candidate for orchestrator freeze). Per-guest-thread CPU context for statically
// recompiled Emotion Engine (MIPS R5900 + MMI 128-bit SIMD + COP1 FPU + COP2 VU0 Macro/Micro) code.
// Modelled directly on nimbus_psp_ctx.h: generated code touches ONLY this struct, guest memory through
// ctx->mem, and the runtime entry points declared in nimbus_ps2_hle.h / nimbus_ps2_program.h.
//
// Resumability invariant: at every call, HLE call, syscall and budget check the emitter writes every
// cached guest register back into this struct. The complete guest state of a thread is {this struct, guest RAM}.
#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

enum { NIMBUS_PS2_CTX_ABI = 1 };

/* 128-bit register union for R5900 GPRs, HI/LO, and VU0 vector registers.
 * CRITICAL R5900 INVARIANT:
 *  - Standard 64-bit MIPS ops (daddu, ld, sd, movz, movn, or) read/write ONLY u64[0] (bits 63..0)
 *    and MUST preserve u64[1] (bits 127..64)!
 *  - Standard 32-bit MIPS ops (addu, addiu, lw, lh, lb, sll) sign-extend bit 31 into s64[0] (bits 63..0)
 *    and MUST preserve u64[1] (bits 127..64)!
 *  - Only 128-bit ops (lq, sq, pcpyld, pcpyud, and MMI p* instructions) read or write u64[1]. */
typedef struct NimbusPs2Reg128 {
  union {
    uint64_t u64[2];
    int64_t  s64[2];
    uint32_t u32[4];
    int32_t  s32[4];
    uint16_t u16[8];
    int16_t  s16[8];
    uint8_t  u8[16];
    int8_t   s8[16];
    float    f32[4];
  };
} NimbusPs2Reg128;

/* COP2 (VU0) architectural state. Also used for VU1 state in the machine.
 * vf[0] is permanently {0.0f, 0.0f, 0.0f, 1.0f} (u32: 0, 0, 0, 0x3F800000).
 * vi[0] is permanently 0.
 * r is the 23-bit LFSR pseudo-random float register (0x3F800000 | mantissa), used by BT3 Rand_Float01. */
typedef struct NimbusPs2VuRegs {                /* 608 bytes */
  NimbusPs2Reg128 vf[32];                       /* 512 B: vf00..vf31 */
  NimbusPs2Reg128 acc;                          /* 16 B:  XYZW float accumulator */
  uint16_t        vi[16];                       /* 32 B:  vi00..vi15 */
  uint32_t        q;                            /* 4 B:   FDIV/FSQRT/FRSQRT quotient register (raw bits) */
  uint32_t        p;                            /* 4 B:   EFU result register (VU1 only; 0 on VU0) */
  uint32_t        i;                            /* 4 B:   LOI float immediate register (raw bits) */
  uint32_t        r;                            /* 4 B:   23-bit LFSR random register (0x3F800000 | mant23) */
  uint32_t        status;                       /* 4 B:   vi16 STATUS flags (Z/S/U/O + sticky) */
  uint32_t        mac;                          /* 4 B:   vi17 MAC per-lane flags */
  uint32_t        clip;                         /* 4 B:   vi18 24-bit clipping history */
  uint32_t        cmsar0;                       /* 4 B:   vi27 microprogram start address */
  uint32_t        vpu_stat;                     /* 4 B:   vi29 VPU-STAT */
  uint32_t        reserved[3];                  /* 12 B:  16-byte alignment padding; must be 0 */
} NimbusPs2VuRegs;

enum {
  NIMBUS_PS2_CTX_F_VU0 = 1u,                    /* thread touched VU0 */
  NIMBUS_PS2_CTX_F_UNWIND = 2u,                 /* unwind to dispatcher in progress */
  NIMBUS_PS2_CTX_F_IN_CALLBACK = 4u,            /* running INTC/DMAC/Alarm/SIF callback under sentinel ra */
  NIMBUS_PS2_CTX_F_DELAY_SLOT_TRAP = 8u
};

struct NimbusPs2Machine;

typedef struct NimbusPs2Ctx {
  NimbusPs2Reg128 r[32];                        /* 512 B: 128-bit GPRs; r[0] is always 0 */
  NimbusPs2Reg128 hi;                           /* 16 B:  hi.u64[0] = HI0 (pipe 0), hi.u64[1] = HI1 (pipe 1 / MMI) */
  NimbusPs2Reg128 lo;                           /* 16 B:  lo.u64[0] = LO0 (pipe 0), lo.u64[1] = LO1 (pipe 1 / MMI) */
  uint32_t        pc;                           /* 4 B:   resume guest address */
  uint32_t        sa;                           /* 4 B:   funnel shift amount register (mtsa/mtsab/mtsah/qfsrv) */
  uint32_t        f[32];                        /* 128 B: COP1 32-bit FPU registers (stored as raw u32 bits: PS2 non-IEEE float) */
  uint32_t        facc;                         /* 4 B:   COP1 32-bit accumulator (adda.s/madd.s/msub.s, raw u32 bits) */
  uint32_t        fcsr;                         /* 4 B:   COP1 FCR31 control/status (condition bit 23, flags) */
  uint32_t        thread_id;                    /* 4 B:   guest thread ID (EE kernel); 0 = boot/interrupt context */
  uint32_t        flags;                        /* 4 B:   NIMBUS_PS2_CTX_F_* */
  int64_t         budget;                       /* 8 B:   cycles remaining in slice; <= 0 signals unwind */
  NimbusPs2VuRegs vu0;                          /* 608 B: COP2 / VU0 state (16-byte aligned at offset 704) */
  /* ---- host-only (never serialised; rebuilt on load) ---- */
  uint8_t*        mem;                          /* fastmem base (2 GB reservation per console) */
  struct NimbusPs2Machine* m;
} NimbusPs2Ctx;

enum { NIMBUS_PS2_CTX_GUEST_BYTES = 1312, NIMBUS_PS2_CTX_STATE_BYTES = 1312 };
#define NIMBUS_PS2_CTX_ASSERT(c, m) _Static_assert(c, m)
#ifdef __cplusplus
#undef NIMBUS_PS2_CTX_ASSERT
#define NIMBUS_PS2_CTX_ASSERT(c, m) static_assert(c, m)
#endif
NIMBUS_PS2_CTX_ASSERT(sizeof(NimbusPs2Reg128) == 16, "NimbusPs2Reg128 must be 16 bytes");
NIMBUS_PS2_CTX_ASSERT(sizeof(NimbusPs2VuRegs) == 608, "NimbusPs2VuRegs must be 608 bytes");
NIMBUS_PS2_CTX_ASSERT(offsetof(NimbusPs2Ctx, hi) == 512, "ctx layout: hi");
NIMBUS_PS2_CTX_ASSERT(offsetof(NimbusPs2Ctx, lo) == 528, "ctx layout: lo");
NIMBUS_PS2_CTX_ASSERT(offsetof(NimbusPs2Ctx, pc) == 544, "ctx layout: pc");
NIMBUS_PS2_CTX_ASSERT(offsetof(NimbusPs2Ctx, f) == 552, "ctx layout: f");
NIMBUS_PS2_CTX_ASSERT(offsetof(NimbusPs2Ctx, budget) == 696, "ctx layout: budget");
NIMBUS_PS2_CTX_ASSERT(offsetof(NimbusPs2Ctx, vu0) == 704, "ctx layout: vu0 (16-byte aligned)");
NIMBUS_PS2_CTX_ASSERT(offsetof(NimbusPs2Ctx, mem) == NIMBUS_PS2_CTX_GUEST_BYTES, "ctx layout: host part");

/* Memory access contract (generated code).
 * Guest addresses fold with NIMBUS_PS2_ADDR_MASK (0x7FFFFFFF) over a 2 GB reservation per console:
 *   - 0x00000000..0x01FFFFFF: 32 MB Main RAM (Cached KUSEG, and KSEG0 0x80000000 folded by mask)
 *   - 0x20000000..0x21FFFFFF: 32 MB Main RAM second memfd view (Uncached KUSEG, and KSEG1 0xA0000000 folded by mask)
 *   - 0x30000000..0x31FFFFFF: 32 MB Main RAM third memfd view (Uncached Accelerated 0x30100000)
 *   - 0x11000000..0x1100FFFF: 64 KB VU0/VU1 code & data memory
 *   - 0x70000000..0x70003FFF: 16 KB Scratchpad RAM (SPR) mapped directly at +0x70000000!
 *   - 0x10000000..0x1000FFFF (EE I/O) and 0x12000000..0x12001FFF (GS Privileged): HLE hooks / fault handler. */
#define NIMBUS_PS2_ADDR_MASK     0x7FFFFFFFu
#define NIMBUS_PS2_SPACE_BYTES   0x80000000ull
#define NIMBUS_PS2_RAM_BASE      0x00000000u
#define NIMBUS_PS2_RAM_BYTES     0x02000000u
#define NIMBUS_PS2_USER_BASE     0x00100000u
#define NIMBUS_PS2_SPR_BASE      0x70000000u
#define NIMBUS_PS2_SPR_BYTES     0x00004000u
#define NIMBUS_PS2_VUMEM_BASE    0x11000000u
#define NIMBUS_PS2_VUMEM_BYTES   0x00010000u
#define NIMBUS_PS2_VRAM_BYTES    0x00400000u /* 4 MB GS eDRAM (lives in GS/HLE model, not EE virtual space) */

static inline uint8_t* nimbus_ps2_host(const NimbusPs2Ctx* c, uint32_t a) {
  return c->mem + (a & NIMBUS_PS2_ADDR_MASK);
}
/* 128-bit LQ/SQ effective address rule: R5900 hardware silently masks off the low 4 bits. */
static inline uint8_t* nimbus_ps2_host_qword(const NimbusPs2Ctx* c, uint32_t a) {
  return c->mem + ((a & ~0xFu) & NIMBUS_PS2_ADDR_MASK);
}
#ifdef __cplusplus
}
#endif
