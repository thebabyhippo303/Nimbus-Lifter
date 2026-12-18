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
/* Nimbus adaptive budget (A/B flag, off by default). -DCG_ADAPTIVE_BUDGET: loops and direct-call chains leave for the
   dispatcher after sagas_cg_budget guest cycles instead of the constant 4096; the host sets it before each dispatch to
   the distance to the next event, clamped (SAGAS_CG_BUDGET_MIN/MAX). Loops and chains must share one bound. */
#ifdef CG_ADAPTIVE_BUDGET
#include <stdint.h>
extern int64_t sagas_cg_budget;
#ifndef SAGAS_DC_BUDGET
#define SAGAS_DC_BUDGET sagas_cg_budget
#endif
#ifndef CG_LOOP_BUDGET
#define CG_LOOP_BUDGET sagas_cg_budget
#endif
#endif
#ifndef SAGAS_DC_BUDGET
#define SAGAS_DC_BUDGET 4096          /* guest cycles between dispatcher visits, at most (+ one block) */
#endif
#ifndef SAGAS_DC_MAX_DEPTH
#define SAGAS_DC_MAX_DEPTH 48         /* host frames of nested direct calls */
#endif
extern unsigned char sagas_dc_allow[];    /* per word of the lookup range; all 0 = off (sagas_tree_dispatch.c) */
extern unsigned sagas_dc_depth;
extern void (*sagas_dc_hook)(CPUState* ctx, u32 target);   /* trace mode call accounting, NULL in play mode */
#ifdef CG_DC_NO_HOOK   /* tools/cg/callproto.py: play-only builds may drop the trace hook (the standalone
                          host never sets it; the hy_boot chassis / tools/gate.py do, in trace mode) */
#define sagas_dc_hook ((void (*)(CPUState*, u32))0)
#endif

/* core-opt dcx: a `bl` to a hybrid replacement without guest calls (a leaf, which the hybrid
   dispatcher runs on the host stack anyway) calls it in place instead of returning to the
   dispatcher twice (once for the call, once for the return). sagas_dc_leaf.c. */
extern unsigned char sagas_dc_leaf[];
int sagas_dc_leaf_call(CPUState* ctx, u32 target, u32 ret);
extern int sagas_cg_inline;

/* core-opt cg13: matched-C (hybrid) callees called straight from a per-word table filled by the bridge
   (index + 1 into hy_fn_table, 0x8000 = has guest calls; only when the bridge can run it in place), instead
   of sagas_dc_leaf_call -> sagas_hybrid_dc_call -> replacement lookup. sagas_dc_leaf.c. */
extern unsigned short sagas_dc_hy[];
int sagas_dc_hy_call(CPUState* ctx, u32 target, unsigned h, u32 ret);
/* core-opt cg15 (Nimbus rsc_80240FFC): RenderState__Change (matched C, ~48M calls per 90 s, mostly from DrawGeometry)
   usually finds the state already set: record 0x803B1848 + 12*idx = {dirty, value, locked}, no change when locked or
   (value equal and not dirty). hy_80240FFC then only does downcount -= 187, pc = lr & ~3. When the table entry is
   hy_80240FFC and every check sagas_dc_hy_call makes would pass, this applies exactly those effects in place (the
   call's downcount save/restore nets to the same value); in any other case it changes nothing and the call runs. */
extern int hy_80240FFC(CPUState*) __attribute__((weak));
extern int (*const hy_fn_table[])(CPUState*) __attribute__((weak));
extern int hy_depth __attribute__((weak));
static inline __attribute__((always_inline)) int sagas_rsc_noop(CPUState* ctx, unsigned h, u32 ret) {
    if (!hy_80240FFC || !hy_fn_table || !&hy_depth || hy_fn_table[(h & 0x7FFFu) - 1] != hy_80240FFC) return 0;
    if (sagas_dc_depth >= SAGAS_DC_MAX_DEPTH || ctx->downcount <= -(s64)SAGAS_DC_BUDGET) return 0;
    if ((h & 0x8000u) && hy_depth >= 8) return 0;
    if ((ctx->lr & ~3u) != ret || ctx->exception || ctx->gpr[3] >= 64u) return 0;
    const s64 dc = ctx->downcount - 187;
    if (dc <= -(s64)SAGAS_DC_BUDGET) return 0;
    const u32 e = 0x803B1848u + ctx->gpr[3] * 12u;     /* RAM for idx < 64 */
    if (mem_read32(ctx, e + 8u) == 0 && (mem_read32(ctx, e + 4u) != ctx->gpr[4] || mem_read32(ctx, e) != 0)) return 0;
    ctx->downcount = dc; ctx->pc = ret;
    return 1;
}
/* core-opt cg15 (Opus): Matrix__Copy4x4 (80158644) is 16 x (lfs fX, 4i(r4); stfs fX, 4i(r9)) with r9 = r3. Its inline
   copies (cg-inline kind=repl, 18 sites, ~10% of DrawGeometry) convert every word single->double->single and check
   MSR[FP] and the address per instruction. dolrecomp_f32_to_bits(sagas_f32_from_bits(b)) == b for all 2^32 b
   (exhaustive check, Opus 2026-10-22), so the pairs store exactly the loaded words: with MSR[FP] set and both 64-byte
   ranges word-aligned plain RAM, copy the words in program order (load i, store i: overlap behaves as the guest loop)
   and hand back words 14/15 for the final f13/f0 (and ps1) values. 0 = not taken, nothing touched. */
static inline __attribute__((always_inline)) int sagas_cp44(CPUState* ctx, u32 src, u32 dst, u32* w14, u32* w15) {
    if (!(ctx->msr & 0x2000u) || ((src | dst) & 3u)) return 0;
    if ((u32)((src & 0xBFFFFFFFu) - 0x80000000u) > 0x01800000u - 64u || (u32)((dst & 0xBFFFFFFFu) - 0x80000000u) > 0x01800000u - 64u) return 0;
#ifndef SAGAS_NO_FASTMEM
    const u8* s = (const u8*)(uintptr_t)(SAGAS_FM_BASE + (u64)src); u8* d = (u8*)(uintptr_t)(SAGAS_FM_BASE + (u64)dst);
#else
    const u8* s = SAGAS_FIXED_RAM + ppc_ram_offset(src); u8* d = SAGAS_FIXED_RAM + ppc_ram_offset(dst);
#endif
    u32 w = 0;
    for (int i = 0; i < 16; i++) { memcpy(&w, s + 4 * i, 4); memcpy(d + 4 * i, &w, 4); if (i == 14) *w14 = PPC_BE32(w); }
    *w15 = PPC_BE32(w);
    return 1;
}
static inline __attribute__((always_inline)) int sagas_dc_try(CPUState* ctx, u32 target, void (*fn)(CPUState*), u32 ret) {
    if (__builtin_expect(!sagas_dc_allow[(target - DOLRECOMP_LOOKUP_BASE) >> 2], 0)) {
        const unsigned h = sagas_dc_hy[(target - DOLRECOMP_LOOKUP_BASE) >> 2];
        if (target == 0x80240FFCu && h && sagas_rsc_noop(ctx, h, ret)) return 1;
        if (h) return sagas_dc_hy_call(ctx, target, h, ret);
        return sagas_dc_leaf[(target - DOLRECOMP_LOOKUP_BASE) >> 2] ? sagas_dc_leaf_call(ctx, target, ret) : 0;
    }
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

/* ---- code generator (tools/cg): value-based FP fast paths --------------------------------
   Same arithmetic as cpu.c's *_ool paths with FPSCR status off (sagas_fp_fast, set by the
   standalone host with ppc_set_fp_status_exact(0)); anything else returns 0 / calls the
   original out of line, so the registers of the caller stay in host registers on the hot path. */
extern int sagas_fp_fast;
static inline __attribute__((always_inline)) u64 cg_bits(f64 v) { u64 b; memcpy(&b, &v, 8); return b; }
static inline __attribute__((always_inline)) f64 cg_val(u64 b) { f64 v; memcpy(&v, &b, 8); return v; }
#define CG_FINITE(v) ((cg_bits(v) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)
/* single-precision result as cpu.c's single_result_nostatus: with FPSCR[NI] (the game sets it at boot),
   a result below the smallest normal single becomes a signed zero; (f32) of anything larger is normal */
static inline __attribute__((always_inline)) f64 cg_single(CPUState* cpu, f64 v) {
    if ((cpu->fpscr & 0x4u) && (cg_bits(v) & 0x7FFFFFFFFFFFFFFFull) < 0x3810000000000000ull)
        return cg_val(cg_bits(v) & 0x8000000000000000ull);
    return (f64)(f32)v;
}
static inline __attribute__((always_inline)) int cg_fadds(CPUState* cpu, f64 a, f64 b, f64* out) {
    if (__builtin_expect(sagas_fp_fast, 1)) {
        const f64 v = a + b;
        if (__builtin_expect(CG_FINITE(v), 1)) { *out = cg_single(cpu, v); return 1; }
    }
    return 0;
}
static inline __attribute__((always_inline)) int cg_fsubs(CPUState* cpu, f64 a, f64 b, f64* out) {
    if (__builtin_expect(sagas_fp_fast, 1)) {
        const f64 v = a - b;
        if (__builtin_expect(CG_FINITE(v), 1)) { *out = cg_single(cpu, v); return 1; }
    }
    return 0;
}
static inline __attribute__((always_inline)) int cg_fmuls(CPUState* cpu, f64 a, f64 c, f64* out) {
    if (__builtin_expect(sagas_fp_fast, 1)) {
        const u64 cb = cg_bits(c);
        if ((cb & 0x7FF0000000000000ull) != 0 || (cb & 0x000FFFFFFFFFFFFFull) == 0) {
            const f64 v = a * cg_val((cb & 0xFFFFFFFFF8000000ull) + (cb & 0x0000000008000000ull));
            if (__builtin_expect(CG_FINITE(v), 1)) { *out = cg_single(cpu, v); return 1; }
        }
    }
    return 0;
}
static inline __attribute__((always_inline)) bool cg_fma(CPUState* cpu, f64 a, f64 c, f64 b, bool single,
                                                        bool subtract, bool negative, f64* output) {
    if (__builtin_expect(sagas_fp_fast, 1)) {
        const u64 ab = cg_bits(a), bb = cg_bits(b), cb = cg_bits(c), E = 0x7FF0000000000000ull;
        if ((ab & E) != E && (bb & E) != E && (cb & E) != E &&
            (!single || (cb & E) != 0 || (cb & 0x000FFFFFFFFFFFFFull) == 0)) {
            const f64 addend = subtract ? -b : b;
            f64 r;
            if (!single) r = __builtin_fma(a, c, addend);
            else {
                r = __builtin_fma(a, cg_val((cb & 0xFFFFFFFFF8000000ull) + (cb & 0x0000000008000000ull)), addend);
                if (__builtin_expect((cpu->fpscr & 3u) == 0 && (cg_bits(r) & 0x000000001FFFFFFFull) == 0x0000000010000000ull, 0))
                    return ppc_fma_ool(cpu, a, c, b, single, subtract, negative, output);
                r = (f64)(f32)r;
            }
            *output = negative ? -r : r;
            return true;
        }
    }
    return ppc_fma_ool(cpu, a, c, b, single, subtract, negative, output);
}


/* tools/cg/loopbudget.py: loops leave for the dispatcher after this many guest cycles */
#ifndef CG_LOOP_BUDGET
#define CG_LOOP_BUDGET SAGAS_DC_BUDGET
#endif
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

#endif
