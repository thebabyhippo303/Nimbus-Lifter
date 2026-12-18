#pragma GCC visibility push(default)
/* hy_rt.c: hybrid runtime (guest calls from tweaked code through chassis dispatch, T4).
 * Compiled once per build against the pf run's generated.h (-I<run>/generated). */
#include "/home/charles-ruble/sagas-gpu-test/llvm-core-20261022/sources/deps/d09f80048ab0/generated.h"
#include "/home/charles-ruble/sagas-gpu-test/llvm-core-20261022/compile_sources/opus-276726d50ce6/fastdeps/274a4f35bdf7/hy_rt.h"
#include <stdio.h>

HyCallHook hy_call_hook = 0;
int hy_call_nint = 0, hy_call_nflt = 0;
HyStepHook hy_step_hook = 0;
unsigned long hy_assert_failures = 0;
int hy_depth = 0;  /* hy_call frames pending on the current host stack (boot chassis keeps it per guest thread) */

int hy_run_until(CPUState* ctx, u32 stop, unsigned long max_blocks) {
    unsigned long blocks = 0;
    while (ctx->pc != stop) {
        if (ctx->exception) return 0;
        if (max_blocks && blocks >= max_blocks) return 0;
        if (hy_step_hook) {
            if (!hy_step_hook(ctx)) return 0;
            blocks++;
            continue;
        }
        ctx->downcount = 0;
        if (!dolrecomp_call(ctx, ctx->pc)) return 0;
        blocks++;
    }
    return 1;
}

unsigned long hy_fp_claims;
static void hy_call_core(CPUState* ctx, u32 target, int nint, const u32* iargs, int nflt, const f64* fargs);
/* Take the FP-unavailable trap the hybrid C's own FP access would have taken: run 80011D34
   `stfs f0,3528(r3); blr` (one FP instruction, writes no register) with r3 aimed below the stack
   pointer (dead memory). The bridge parks this fiber, the host runs the OS handler (it loads this
   thread's FPU context and sets MSR.FP), the store executes and blr returns here. Without the bridge
   (no call hook) nothing is done, as before. */
void hy_fp_claim_slow(CPUState* ctx) {
    if (!hy_call_hook || ctx->exception) return;
    const u32 r3 = ctx->gpr[3], pc = ctx->pc;
    const u32 scratch = (ctx->gpr[1] - 512u) & ~7u;
    ++hy_fp_claims;
    const u32 a = scratch - 3528u;
    hy_call_core(ctx, 0x80011D34u, 1, &a, 0, 0);
    ctx->gpr[3] = r3; ctx->pc = pc;
}

static void hy_marshal_args(CPUState* ctx, int nint, const u32* iargs, int nflt, const f64* fargs) {
    if (nflt > 0) hy_fp_claim(ctx);  /* before the integer arguments: the claim borrows r3 */
    for (int i = 0; i < nint && i < 8; i++) ctx->gpr[3 + i] = iargs[i];
    /* Grok review #13 (paired-single half): a single-precision argument in the
       DOL arrives via lfs/frsp/single ops, which mirror ps0 into ps1
       (cpu.c write_single_result). Mirror here too, or a paired-single
       callee reads a stale ps1 lane. For an f64 argument the ps1 lane is
       not part of the value; mirroring is the same choice the f32 return
       path in tweak.py already makes. */
    for (int i = 0; i < nflt && i < 8; i++) { ctx->fpr[1 + i] = fargs[i]; ctx->ps1[1 + i] = fargs[i]; }
}

static void hy_call_core(CPUState* ctx, u32 target, int nint, const u32* iargs, int nflt, const f64* fargs) {
    if (hy_depth >= HY_MAX_CALL_DEPTH) {
        fprintf(stderr, "hy: call depth limit at %08X\n", target);
        ctx->exception |= 0x40000000u;
        return;
    }
    target &= ~3u;  /* bctrl/blrl ignore the low bits, as the generated code does */
    u32 save_lr = ctx->lr;
    hy_marshal_args(ctx, nint, iargs, nflt, fargs);
    ctx->lr = HY_RET_SENTINEL;
    ctx->pc = target;
    hy_depth++;
    hy_call_nint = nint; hy_call_nflt = nflt;
    if (hy_call_hook) hy_call_hook(ctx, target);
    else hy_run_until(ctx, HY_RET_SENTINEL, 0);
    hy_depth--;
    ctx->lr = save_lr;
}

unsigned long hy_dl_attempts, hy_dl_completed, hy_dl_finished, hy_dl_fallbacks;
/* Returns 1 when the bridge ran the callee in place (completed outright or finished through
   its park-aware loop); 0 = not started, nothing guest-visible changed except the argument
   registers (re-marshalled identically by hy_call_core). hy_depth mirrors hy_call_core. */
static int hy_dl_try(CPUState* ctx, u32 target, void* fn, int is_repl, int nint, const u32* iargs, int nflt, const f64* fargs) {
    if (!fn || !sagas_hy_direct_run) return 0;
    if (hy_depth >= HY_MAX_CALL_DEPTH) return 0;  /* hy_call_core raises the exact depth error */
    if (ctx->exception) return 0;
    target &= ~3u;
    u32 save_lr = ctx->lr;
    hy_marshal_args(ctx, nint, iargs, nflt, fargs);
    hy_depth++;
    hy_call_nint = nint; hy_call_nflt = nflt;
    hy_dl_attempts++;
    int done = sagas_hy_direct_run(ctx, target, fn, is_repl);
    hy_depth--;
    ctx->lr = save_lr;
    if (done) hy_dl_completed++; else hy_dl_fallbacks++;
    return done;
}

u32 hy_call_i_dl(CPUState* ctx, u32 target, void* fn, int is_repl, int nint, const u32* iargs, int nflt, const f64* fargs) {
    if (hy_dl_try(ctx, target, fn, is_repl, nint, iargs, nflt, fargs)) return ctx->gpr[3];
    hy_call_core(ctx, target, nint, iargs, nflt, fargs);
    return ctx->gpr[3];
}

u64 hy_call_l_dl(CPUState* ctx, u32 target, void* fn, int is_repl, int nint, const u32* iargs, int nflt, const f64* fargs) {
    if (hy_dl_try(ctx, target, fn, is_repl, nint, iargs, nflt, fargs)) return ((u64)ctx->gpr[3] << 32) | ctx->gpr[4];
    hy_call_core(ctx, target, nint, iargs, nflt, fargs);
    return ((u64)ctx->gpr[3] << 32) | ctx->gpr[4];
}

f64 hy_call_f_dl(CPUState* ctx, u32 target, void* fn, int is_repl, int nint, const u32* iargs, int nflt, const f64* fargs) {
    if (!hy_dl_try(ctx, target, fn, is_repl, nint, iargs, nflt, fargs)) hy_call_core(ctx, target, nint, iargs, nflt, fargs);
    hy_fp_claim(ctx);  /* the callee may have switched threads after computing f1 */
    return ctx->fpr[1];
}

void hy_call_v_dl(CPUState* ctx, u32 target, void* fn, int is_repl, int nint, const u32* iargs, int nflt, const f64* fargs) {
    if (hy_dl_try(ctx, target, fn, is_repl, nint, iargs, nflt, fargs)) return;
    hy_call_core(ctx, target, nint, iargs, nflt, fargs);
}

u32 hy_call_i(CPUState* ctx, u32 target, int nint, const u32* iargs, int nflt, const f64* fargs) {
    hy_call_core(ctx, target, nint, iargs, nflt, fargs);
    return ctx->gpr[3];
}

u64 hy_call_l(CPUState* ctx, u32 target, int nint, const u32* iargs, int nflt, const f64* fargs) {
    hy_call_core(ctx, target, nint, iargs, nflt, fargs);
    return ((u64)ctx->gpr[3] << 32) | ctx->gpr[4];
}

f64 hy_call_f(CPUState* ctx, u32 target, int nint, const u32* iargs, int nflt, const f64* fargs) {
    hy_call_core(ctx, target, nint, iargs, nflt, fargs);
    hy_fp_claim(ctx);
    return ctx->fpr[1];
}

void hy_call_v(CPUState* ctx, u32 target, int nint, const u32* iargs, int nflt, const f64* fargs) {
    hy_call_core(ctx, target, nint, iargs, nflt, fargs);
}

#pragma GCC visibility pop
