/* sagas_dc.h - direct calls between generated functions (piece cpu_perf, port/ROOTCAUSE_SPEED.md B).
 *
 * DolRecomp's generated code returns to the dispatcher at every `bl`: one chassis round trip
 * (cycle accounting, hardware tick, interrupt and idle checks, HLE probe, table lookup) per guest
 * call and per return. A tree transformed with perf/xform (mode `direct`, cmake SAGAS_DIRECT_CALLS)
 * instead calls the target's C function in place:
 *
 *     ctx->lr = RET; ctx->pc = TARGET;
 *     if (SAGAS_DC_TRY(ctx, TARGET, func_TARGET, RET)) goto label_RET;
 *     return;                                  // the dispatcher continues at ctx->pc, as before
 *
 * The callee runs exactly the code the dispatcher would have run (entered through its pc switch);
 * when it comes back to RET the caller continues without a round trip. Anything else - direct
 * calls off, the target is HLE'd or has a store-D replacement (the shim clears its byte), the
 * callee raised an exception, left for another address (task switch, longjmp), or the chain used
 * more than SAGAS_DC_BUDGET cycles (so the hardware tick, interrupts and events run at least that
 * often), or the host call depth limit - returns to the dispatcher with ctx->pc / ctx->lr as the
 * untransformed code leaves them. Guest-visible difference: interrupts and timed events are
 * checked per budget instead of per block, so play mode diverges in timing from the trace mode;
 * with direct calls off (the default unless the core enables them) execution is identical.
 */
#ifndef SAGAS_DC_H
#define SAGAS_DC_H
#ifndef SAGAS_DC_BUDGET
#define SAGAS_DC_BUDGET 4096          /* guest cycles between dispatcher visits, at most (+ one block) */
#endif
#ifndef SAGAS_DC_MAX_DEPTH
#define SAGAS_DC_MAX_DEPTH 48         /* host frames of nested direct calls */
#endif
extern unsigned char sagas_dc_allow[];    /* per word of the lookup range; all 0 = off (sagas_tree_dispatch.c) */
extern unsigned sagas_dc_depth;
extern void (*sagas_dc_hook)(CPUState* ctx, u32 target);   /* trace mode call accounting, NULL in play mode */

/* core-opt dcx: a `bl` to a hybrid replacement without guest calls (a leaf, which the hybrid
   dispatcher runs on the host stack anyway) calls it in place instead of returning to the
   dispatcher twice (once for the call, once for the return). sagas_dc_leaf.c. */
extern unsigned char sagas_dc_leaf[];
int sagas_dc_leaf_call(CPUState* ctx, u32 target, u32 ret);

static inline __attribute__((always_inline)) int sagas_dc_try(CPUState* ctx, u32 target, void (*fn)(CPUState*), u32 ret) {
    if (__builtin_expect(!sagas_dc_allow[(target - DOLRECOMP_LOOKUP_BASE) >> 2], 0))
        return sagas_dc_leaf[(target - DOLRECOMP_LOOKUP_BASE) >> 2] ? sagas_dc_leaf_call(ctx, target, ret) : 0;
    if (sagas_dc_depth >= SAGAS_DC_MAX_DEPTH || ctx->downcount <= -(s64)SAGAS_DC_BUDGET) return 0;
    s64 before = ctx->downcount;
    ctx->downcount = 0;                /* the callee's loops get their own slice, as from the dispatcher */
    sagas_dc_depth++;
    if (sagas_dc_hook) sagas_dc_hook(ctx, target);
    fn(ctx);
    sagas_dc_depth--;
    ctx->downcount += before;
    return ctx->pc == ret && !ctx->exception && ctx->downcount > -(s64)SAGAS_DC_BUDGET;
}
/* core-opt opt4: lfs/lfsu/lfsx/psq scalar loads. A normal single (exponent 1..254) widens to
   exactly the double that dolrecomp_f32_from_bits builds bit by bit; NaN/Inf/denormals keep it. */
static inline __attribute__((always_inline)) f64 sagas_f32_from_bits(u32 bits) {
    if (__builtin_expect(((bits >> 23) & 0xFFu) - 1u < 254u, 1)) { float f; memcpy(&f, &bits, 4); return (f64)f; }
    return dolrecomp_f32_from_bits(bits);
}
#define SAGAS_DC_TRY(ctx, target, fn, ret) sagas_dc_try((ctx), (target), (fn), (ret))
#endif
