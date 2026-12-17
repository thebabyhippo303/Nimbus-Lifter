// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// ADR-1 v1 (supersedes DRAFT v0; NOT source compatible with it: HLE ABI 2, see ADR-1 "Changes from the DRAFT v0 headers"). HLE boundary: generated code calls imported PSP OS functions
// by NID through nimbus_psp_hle_call; the host (runtime/nimbus-psp-hle) implements them. The host binds every import of
// NimbusPspProgram.imports at core load and refuses a core with an unbound NID, naming module+name (never a silent no-op).
//
// Control-flow protocol (owned by the lifter lane, nimbus_psp_lift.h; summarised here because the HLE must honour it):
//   * c->pc carries the next guest address; c->budget <= 0 outside a hook means "unwind to the dispatcher".
//   * after a direct call the caller continues inline only if c->pc == its after-call address AND c->budget > 0;
//   * HLE: r31 = return address, c->pc = stub; nimbus_psp_hle_call(); NIMBUS_PSP_RUN continues at the return address;
//     any other result makes the generated code set c->pc = return address, c->budget = 0 and unwind. The scheduler
//     later resumes the thread at that after-call entry.
//   * Blocking: in the fiber scheduler (NIMBUS_PSP_SCHED_FIBERS) a blocking call switches fibers INSIDE the call and
//     returns NIMBUS_PSP_RUN when the thread runs again; in the unwind scheduler it returns NIMBUS_PSP_YIELD.
//   * To abandon the current host frames (thread exit, divert into a callback, trap) an HLE function sets c->pc to the
//     target and returns NIMBUS_PSP_YIELD (or NIMBUS_PSP_TRAP); generated code then overwrites c->pc with the return
//     address, so such functions record the target in the thread record and the scheduler restores it (see divert below).
#pragma once
#include "nimbus_psp_ctx.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { NIMBUS_PSP_HLE_ABI = 2 };

/* Sentinel return addresses (kernel-reserved RAM, never code). The dispatcher treats them as "return to the runtime". */
#define NIMBUS_PSP_PC_THREAD_EXIT      0x08000100u /* r31 of a fresh thread: returning = sceKernelExitThread($v0) */
#define NIMBUS_PSP_PC_CALLBACK_RETURN  0x08000110u /* r31 of a guest callback run from a *CB wait */
#define NIMBUS_PSP_PC_INTERRUPT_RETURN 0x08000120u /* r31 of a GE/vblank handler run in interrupt context */
#define NIMBUS_PSP_PC_HALT             0x08000130u /* the console stopped (trap/fault/exit) */

/* HLE implementation table row (host side). Arguments: $a0..$a3, $t0..$t3, then the guest stack; result $v0 (and $v1 for
 * 64-bit results). Rule HLE-1 (ADR-4): an implementation that blocks finishes ALL guest-visible side effects before it
 * blocks, or the waker does them, so a thread resumed at the after-call entry needs no host frame. */
enum {
  NIMBUS_PSP_HLE_F_BLOCKS = 1u,                /* may switch threads */
  NIMBUS_PSP_HLE_F_UNWINDS = 2u,               /* may divert/exit the calling thread */
  NIMBUS_PSP_HLE_F_NET = 4u,                   /* ad-hoc / virtual network (design B: deterministic vnet, ADR-3) */
  NIMBUS_PSP_HLE_F_TRACE = 8u                  /* logged in the syscall trace used for oracle diffs */
};
enum { NIMBUS_PSP_RUN = 0, NIMBUS_PSP_YIELD = 1, NIMBUS_PSP_TRAP = 2 };
typedef struct NimbusPspHleFn {
  uint32_t nid;                                /* first 4 bytes of SHA-1(symbol name), little-endian */
  const char* module; const char* name;        /* "ThreadManForUser", "sceKernelCreateThread" */
  int (*fn)(NimbusPspCtx*);                    /* returns NIMBUS_PSP_RUN / YIELD / TRAP */
  uint32_t flags;                              /* NIMBUS_PSP_HLE_F_* */
  uint32_t cost;                               /* virtual cycles charged to the caller (cost model, ADR-4) */
} NimbusPspHleFn;
typedef struct NimbusPspHle {
  uint32_t abi_version, struct_size;
  const NimbusPspHleFn* fns; uint32_t fn_count; /* sorted by nid (NID collisions across modules: resolved by stub, see ADR-1) */
} NimbusPspHle;

/* Called by generated code for `jal <import stub>`. */
int nimbus_psp_hle_call(NimbusPspCtx*, uint32_t nid);

/* ---- runtime entry points used by the HLE layer ---- */
/* Overlay load hook (ADR-4): called by sceKernelIcacheInvalidateRange, sceKernelDcacheWriteback*, and every HLE path that
 * writes guest memory (memcpy/memset/IoRead/GE transfer) when [addr, addr+bytes) intersects the overlay region
 * (bytes == 0: everything). Sets NimbusPspMachineHead.active_overlay = 0 so the next dispatch into the region
 * re-identifies the slot contents (nimbus_psp_lift.h). */
void nimbus_psp_overlay_invalidate(struct NimbusPspMachine*, uint32_t addr, uint32_t bytes);
/* Divert the current thread into guest code at `entry` (callback, interrupt handler) WITHOUT nesting host frames: the
 * runtime saves the thread's resumable context (ctx + wait) in the ThreadMan thread record, and when the thread is next
 * dispatched it starts at `entry` with r31 = `sentinel` and $a0..$a3 = args. When the guest returns to the sentinel the
 * runtime restores the saved context and re-evaluates the interrupted wait. The calling HLE function returns
 * NIMBUS_PSP_YIELD after this. Save states stay legal throughout (ADR-4). */
void nimbus_psp_divert(NimbusPspCtx*, uint32_t entry, uint32_t sentinel, const uint32_t args[4]);
/* Boot / contract tests only: run `entry` to completion as a nested host call (module_start before the scheduler starts). */
void nimbus_psp_run_guest_nested(NimbusPspCtx*, uint32_t entry, uint32_t sentinel);
#ifdef __cplusplus
}
#endif
