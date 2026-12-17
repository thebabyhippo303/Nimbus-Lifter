// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// ADR-1 v1 (supersedes DRAFT v0, see games/ULUS10537/ADR-1-core-abi.md). Per-guest-thread CPU context for the statically
// recompiled Allegrex (MIPS32r2 + VFPU) code. Modelled on nimbus_agb_cpu.h: generated code touches ONLY this struct, guest
// memory through ctx->mem, and the runtime entry points declared in nimbus_psp_hle.h / nimbus_psp_program.h. No global
// mutable state anywhere in the core, so up to four consoles live in one process (4-player design B, ADR-3).
//
// Resumability invariant (ADR-4): at every call, HLE call and budget check the emitter has written every guest register it
// caches in host locals back into this struct. The complete guest state of a thread is therefore {this struct, guest RAM};
// nothing on the host stack is needed to resume it at ctx->pc. Save states and thread re-creation rely on this.
#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { NIMBUS_PSP_CTX_ABI = 1 };               /* bump on ANY layout or semantic change after the freeze; the core and host must agree.
                                                   (The DRAFT v0 layout was never consumed by a shipped core, so the first frozen layout is 1.) */

/* VFPU control registers (VFPU cr 128..143). Index into NimbusPspCtx.vfpu_ctrl. */
enum NimbusPspVfpuCtrl {
  NPV_PFXS = 0, NPV_PFXT = 1, NPV_PFXD = 2, NPV_CC = 3, NPV_INF4 = 4, NPV_RSV5 = 5, NPV_RSV6 = 6, NPV_REV = 7,
  NPV_RCX0 = 8, NPV_RCX1, NPV_RCX2, NPV_RCX3, NPV_RCX4, NPV_RCX5, NPV_RCX6, NPV_RCX7  /* VRSEED/VRND state lives in RCX0..7 */
};
/* ctx->flags bits (runtime-owned; generated code never reads them: unwinding is signalled by budget <= 0, see
 * nimbus_psp_lift.h and ADR-4). */
enum {
  NIMBUS_PSP_CTX_F_VFPU = 1u,                  /* the thread touched the VFPU (lazy claim; saved either way) */
  NIMBUS_PSP_CTX_F_UNWIND = 2u,                /* an unwind to the dispatcher is in progress (diagnostic) */
  NIMBUS_PSP_CTX_F_IN_CALLBACK = 4u,           /* running a guest callback/interrupt handler under a sentinel return address */
  NIMBUS_PSP_CTX_F_DELAY_SLOT_TRAP = 8u        /* a trap was raised from a delay slot (pc = branch address) */
};

struct NimbusPspMachine;                       /* opaque to the core: memory, clock, scheduler, HLE tables, trace hooks */

typedef struct NimbusPspCtx {
  uint32_t r[32];                              /* GPRs; r[0] is always 0 (the emitter never writes it) */
  uint32_t hi, lo;
  uint32_t pc;                                 /* resume address; meaningful at call/return/HLE/budget boundaries only */
  uint32_t fcr31;                              /* FPU control/status: rounding mode bits 0-1, condition bit 23, flush bit 24 */
  float    f[32];                              /* single-precision FPU (Allegrex has no doubles). Serialised as raw bits */
  float    v[128];                             /* VFPU: 8 matrices x 16; index = m*16 + col*4 + row. Serialised as raw bits */
  uint32_t vfpu_ctrl[16];                      /* enum NimbusPspVfpuCtrl */
  uint32_t ll_bit;                             /* LL/SC link state (0/1) */
  uint32_t thread_id;                          /* guest thread UID (HLE ThreadMan); 0 = interrupt/boot context */
  uint32_t flags;                              /* NIMBUS_PSP_CTX_F_* */
  uint32_t reserved0;                          /* keeps budget 8-aligned; must be 0 */
  int64_t  budget;                             /* cycles left in this slice; decremented by the block cost at back-edges/calls */
  /* ---- host-only (never serialised; rebuilt on load) ---- */
  uint8_t* mem;                                /* fastmem base (same value as NimbusPspMachineHead.mem_base): guest address a
                                                  lives at mem + (a & NIMBUS_PSP_ADDR_MASK); saves the generated code a load */
  struct NimbusPspMachine* m;
} NimbusPspCtx;

/* Serialised (guest-visible) prefix: everything before `mem`. The state codec writes it field by field, little-endian;
 * the static offsets below only guard the in-memory layout the generated code is compiled against. */
enum { NIMBUS_PSP_CTX_GUEST_BYTES = 872, NIMBUS_PSP_CTX_STATE_BYTES = 872 };
#define NIMBUS_PSP_CTX_ASSERT(c, m) _Static_assert(c, m)
#ifdef __cplusplus
#undef NIMBUS_PSP_CTX_ASSERT
#define NIMBUS_PSP_CTX_ASSERT(c, m) static_assert(c, m)
#endif
NIMBUS_PSP_CTX_ASSERT(sizeof(float) == 4, "float must be IEEE binary32");
NIMBUS_PSP_CTX_ASSERT(offsetof(NimbusPspCtx, hi) == 128, "ctx layout: hi");
NIMBUS_PSP_CTX_ASSERT(offsetof(NimbusPspCtx, pc) == 136, "ctx layout: pc");
NIMBUS_PSP_CTX_ASSERT(offsetof(NimbusPspCtx, f) == 144, "ctx layout: f");
NIMBUS_PSP_CTX_ASSERT(offsetof(NimbusPspCtx, v) == 272, "ctx layout: v");
NIMBUS_PSP_CTX_ASSERT(offsetof(NimbusPspCtx, vfpu_ctrl) == 784, "ctx layout: vfpu_ctrl");
NIMBUS_PSP_CTX_ASSERT(offsetof(NimbusPspCtx, budget) == 864, "ctx layout: budget");
NIMBUS_PSP_CTX_ASSERT(offsetof(NimbusPspCtx, mem) == NIMBUS_PSP_CTX_GUEST_BYTES, "ctx layout: host part");

/* Memory access contract (generated code). Guest addresses fold with NIMBUS_PSP_ADDR_MASK (0x3FFFFFFF, the value of DRAFT v0;
 * nimbus_psp_lift.h does not define it), which removes the uncached (0x40000000) and kernel (0x80000000) alias bits; the kernel-uncached
 * alias 0xA0000000 lands at 0x20000000.. and is folded by the fault handler (user code is not expected to use it). The
 * machine reserves 1 GB of host address space per console and commits only:
 *   0x00010000 scratchpad 16 KB | 0x04000000 VRAM 2 MB (mirrors 0x04200000/0x04400000/0x04600000: fault path, ADR-2)
 *   0x08000000 RAM 32 MB (kernel-reserved 0x08000000-0x083FFFFF stays committed but unused by HLE objects;
 *              volatile partition 0x08400000-0x087FFFFF; user 0x08800000-0x09FFFFFF)
 * Little-endian: loads/stores are plain host accesses at mem + (addr & mask). Anything uncommitted faults into the machine's
 * fault handler (PSP variant of host-n6/nimbushost_fastmem_decode.h), which decodes, emulates or traps loudly. */
#define NIMBUS_PSP_ADDR_MASK 0x3FFFFFFFu
#define NIMBUS_PSP_SPACE_BYTES 0x40000000u
#define NIMBUS_PSP_SCRATCH_BASE 0x00010000u
#define NIMBUS_PSP_SCRATCH_BYTES 0x00004000u
#define NIMBUS_PSP_VRAM_BASE 0x04000000u
#define NIMBUS_PSP_VRAM_BYTES 0x00200000u
#define NIMBUS_PSP_RAM_BASE 0x08000000u
#define NIMBUS_PSP_RAM_BYTES 0x02000000u
#define NIMBUS_PSP_USER_BASE 0x08800000u
#define NIMBUS_PSP_VOLATILE_BASE 0x08400000u
#define NIMBUS_PSP_VOLATILE_BYTES 0x00400000u
static inline uint8_t* nimbus_psp_host(const NimbusPspCtx* c, uint32_t a) { return c->mem + (a & NIMBUS_PSP_ADDR_MASK); }
#ifdef __cplusplus
}
#endif
