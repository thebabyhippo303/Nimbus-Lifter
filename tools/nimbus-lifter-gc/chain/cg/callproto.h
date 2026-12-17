// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* ---- tools/cg/callproto.py: indirect calls through the DC protocol --------------------------
   blrl/bctrl sites call the target in place, with exactly SAGAS_DC_TRY's checks (allow byte, leaf
   replacement path, depth, budget, hook, downcount slice, return test). The function is the one the
   dispatcher runs for that address (dolrecomp_find_original, which sagas_tree_dispatch.c's table is
   verified against before any allow byte is set), cached per site. 0 = not called (or not
   returned to RET): the site returns to the dispatcher as before. -DCG_CP_NO_ICALL turns it off. */
#define CP_SD_WORDS ((DOLRECOMP_LOOKUP_PAGES << DOLRECOMP_LOOKUP_PAGE_SHIFT) >> 2)
typedef struct { u32 t; void (*f)(CPUState*); } cp_ic_t;
void (*cp_icall_miss(u32 target, cp_ic_t* ic))(CPUState*);
static inline __attribute__((always_inline)) int cp_icall_body(CPUState* ctx, u32 target, u32 ret, cp_ic_t* ic) {
    const u32 w = (target - DOLRECOMP_LOOKUP_BASE) >> 2;
    if (__builtin_expect(w >= CP_SD_WORDS || (target & 3u), 0)) return 0;
    if (__builtin_expect(!sagas_dc_allow[w], 0))
        return sagas_dc_leaf[w] ? sagas_dc_leaf_call(ctx, target, ret) : 0;
    void (*fn)(CPUState*) = __builtin_expect(ic->t == target, 1) ? ic->f : cp_icall_miss(target, ic);
    if (__builtin_expect(!fn, 0)) return 0;
    if (sagas_dc_depth >= SAGAS_DC_MAX_DEPTH || ctx->downcount <= -(s64)SAGAS_DC_BUDGET) return 0;
    s64 before = ctx->downcount;
    ctx->downcount = 0;
    sagas_dc_depth++;
#ifndef CG_DC_NO_HOOK
    if (sagas_dc_hook) sagas_dc_hook(ctx, target);
#endif
    fn(ctx);
    sagas_dc_depth--;
    ctx->downcount += before;
    return ctx->pc == ret && !ctx->exception && ctx->downcount > -(s64)SAGAS_DC_BUDGET;
}
/* out of line (callproto_rt.c, in the tree's sagas_dc_leaf.c): a site is then a few stores, a call
   and its RET entry loads */
int cp_icall_do(CPUState* ctx, u32 target, u32 ret, cp_ic_t* ic);
static inline __attribute__((always_inline)) int cp_icall(CPUState* ctx, u32 target, u32 ret, cp_ic_t* ic) {
#ifdef CG_CP_NO_ICALL
    (void)ctx; (void)target; (void)ret; (void)ic; return 0;
#else
    return cp_icall_do(ctx, target, ret, ic);
#endif
}
/* `bl` to a hybrid replacement (callproto.py --repl hint: the core's replacement addresses): the
   allow byte is 0 there, so test it expecting 0 and run sagas_dc_leaf.c's sagas_dc_leaf_call inline
   (same checks, same order; the pass verifies the tree's sagas_dc_leaf.c has exactly that body).
   The hint only picks the layout: any byte values take the same paths as SAGAS_DC_TRY.
   -DCG_CP_NO_LEAF_INLINE calls sagas_dc_leaf_call instead. */
int sagas_hybrid_dc_call(CPUState* ctx, u32 pc);
static inline __attribute__((always_inline)) int cp_dc_try_r(CPUState* ctx, u32 target, void (*fn)(CPUState*), u32 ret) {
    const u32 w = (target - DOLRECOMP_LOOKUP_BASE) >> 2;
    if (__builtin_expect(!sagas_dc_allow[w], 1)) {
        if (__builtin_expect(!sagas_dc_leaf[w], 0)) return 0;
#ifdef CG_CP_NO_LEAF_INLINE
        return sagas_dc_leaf_call(ctx, target, ret);
#else
        if (sagas_dc_depth >= SAGAS_DC_MAX_DEPTH || ctx->downcount <= -(s64)SAGAS_DC_BUDGET) return 0;
        s64 before = ctx->downcount;
        ctx->downcount = 0;
        sagas_dc_depth++;
        int ran = sagas_hybrid_dc_call(ctx, target);
        sagas_dc_depth--;
        ctx->downcount += before;
        if (!ran) { ctx->pc = target; return 0; }
        return ctx->pc == ret && !ctx->exception && ctx->downcount > -(s64)SAGAS_DC_BUDGET;
#endif
    }
    return sagas_dc_try(ctx, target, fn, ret);
}
#define CP_DC_TRY_R(ctx, target, fn, ret) cp_dc_try_r((ctx), (target), (fn), (ret))
