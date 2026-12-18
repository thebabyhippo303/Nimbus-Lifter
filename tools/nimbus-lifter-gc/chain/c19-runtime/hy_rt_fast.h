/* hy_rt.h: hybrid runtime interface shared by the chassis, tweaked functions and hy_diff. */
#ifndef HY_RT_H
#define HY_RT_H
#include "/home/charles-ruble/agentlab/luna-01-disk/workspace/dbzsagas/experiments/core-opt-20261021/inc-opt9/cpu/cpu.h"

#define HY_RET_SENTINEL 0x00000004u
#define HY_MAX_CALL_DEPTH 16

/* Guest call through the dispatcher (T4). Returns gpr[3] (or fpr[1] for _f). */
u32 hy_call_i(CPUState* ctx, u32 target, int nint, const u32* iargs, int nflt, const f64* fargs);
u64 hy_call_l(CPUState* ctx, u32 target, int nint, const u32* iargs, int nflt, const f64* fargs);  /* T8: r3:r4 return */
f64 hy_call_f(CPUState* ctx, u32 target, int nint, const u32* iargs, int nflt, const f64* fargs);
void hy_call_v(CPUState* ctx, u32 target, int nint, const u32* iargs, int nflt, const f64* fargs);

/* Muse direct-linked matched C: a hy_call whose target is statically known passes the
   callee's host entry point (generated: void func_*(CPUState*); replacement: int hy_*(CPUState*))
   and the bridge (sagas_hy_direct_run, weak: absent outside the production core, e.g. hy_diff)
   calls it in place under the SAGAS_DC_TRY protocol. 1 = handled (incl. exception/park-resume);
   0 = not started, caller falls back to hy_call_core unchanged. See MUSE_DIRECTLINK_RESULT.md. */
int sagas_hy_direct_run(CPUState* ctx, u32 target, void* fn, int is_repl) __attribute__((weak));
u32 hy_call_i_dl(CPUState* ctx, u32 target, void* fn, int is_repl, int nint, const u32* iargs, int nflt, const f64* fargs);
u64 hy_call_l_dl(CPUState* ctx, u32 target, void* fn, int is_repl, int nint, const u32* iargs, int nflt, const f64* fargs);
f64 hy_call_f_dl(CPUState* ctx, u32 target, void* fn, int is_repl, int nint, const u32* iargs, int nflt, const f64* fargs);
void hy_call_v_dl(CPUState* ctx, u32 target, void* fn, int is_repl, int nint, const u32* iargs, int nflt, const f64* fargs);
extern unsigned long hy_dl_attempts, hy_dl_completed, hy_dl_finished, hy_dl_fallbacks;

/* The difftest harness installs a recorder here; when NULL, calls run the real program. */
typedef void (*HyCallHook)(CPUState* ctx, u32 target);
extern HyCallHook hy_call_hook;
extern int hy_call_nint, hy_call_nflt;  /* arity of the hy_call in flight (for the recorder) */

/* The chassis installs its per-block step (bookkeeping + dispatch); nested guest calls made by
   tweaked code go through it too, so traces and budgets see every block. Returns 0 to stop. */
typedef int (*HyStepHook)(CPUState* ctx);
extern HyStepHook hy_step_hook;

/* Executes the guest from ctx->pc until pc == stop (used by hy_call and the harness). */
int hy_run_until(CPUState* ctx, u32 stop, unsigned long max_blocks);

extern unsigned long hy_assert_failures;
/* Nesting of hy_call frames on the current host stack. The boot chassis runs each guest thread on
   its own host coroutine and saves/restores this per coroutine. */
extern int hy_depth;
#define HY_ASSERT(ctx, cond) do { if (!(cond)) { hy_assert_failures++; (ctx)->exception |= 0x80000000u; } } while (0)


/* Lazy FPU switching (Dolphin OS): after a thread switch MSR.FP is clear and the thread's FPRs are still in
   its saved OSContext; its first FP instruction traps and the OS loads them. Hybrid C touches ctx->fpr
   without an FP instruction, so before it writes FP arguments / a float result, or reads a float result
   after a guest call, it takes that trap itself (hy_fp_claim). Without it a value written here is replaced
   by the stale saved copy at the callee's first FP instruction (C15 freeze: SwooshStreak count 0). */
void hy_fp_claim_slow(CPUState* ctx);
static inline void hy_fp_claim(CPUState* ctx) { if (__builtin_expect(!(ctx->msr & 0x2000u), 0)) hy_fp_claim_slow(ctx); }

#endif
