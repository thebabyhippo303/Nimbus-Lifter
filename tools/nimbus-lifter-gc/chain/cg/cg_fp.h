// Copyright (c) 2026 The Nimbus Project. All rights reserved.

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
