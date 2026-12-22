// Copyright (c) 2026 The Nimbus Project. All rights reserved.

/* ---- tools/cg/fpfast.py: FP fast paths, part 2 (appended after cg_fp.h) ------------------------------
   Each helper computes exactly what cpu.c computes for the cases it accepts and leaves everything else to
   the original code (the generator's slow branch, ppc_fma_ool, ppc_fctiw, ppc_fdivs, dolrecomp_f32_from_bits).
   The game runs with FPSCR[NI] = 1 (OSInit -> mtfsb1 29; FPSCR 0x82004004 in gameplay), where cg_fp.h's
   cg_fadds/cg_fsubs/cg_fmuls always refuse; the cgf_ versions accept both NI settings.
   The code is compiled without -frounding-math, so gcc folds as if rounding were to nearest; values it
   could know at compile time (the NI-flushed zeros) are hidden behind empty asm statements. */
#define CGF_AI static inline __attribute__((always_inline))
#ifndef NIMBUS_FP_BARRIER
#if defined(__x86_64__) || defined(__i386__)
#define NIMBUS_FP_BARRIER(v) __asm__("" : "+x"(v))
#elif defined(__aarch64__)
#define NIMBUS_FP_BARRIER(v) __asm__("" : "+w"(v))
#else
#define NIMBUS_FP_BARRIER(v) __asm__("" : "+g"(v))
#endif
#endif

/* single_result_nostatus() (cpu.c, play mode) on a value: 1 = *out set, 0 = v is Inf/NaN.
   2^-126 <= |v| < Inf: (f32)v. force_single's NI flush cannot apply there: rounding is monotonic and
   2^-126 is a single, so the rounded single is normal under every rounding mode (and host FTZ, which
   follows NI, does not fire either). |v| < 2^-126: NI -> zero with v's sign (force_single), else (f32)v. */
CGF_AI int cgf_round_single(const CPUState* cpu, f64 v, f64* out) {
    const u64 b = cg_bits(v);
    /* |v| in [2^-126, Inf) <=> the high word without sign in [0x38100000, 0x7FF00000) (both bounds have a
       zero low word), so one 32-bit compare without 64-bit immediates */
    const u32 hi = (u32)(b >> 32) & 0x7FFFFFFFu;
    if (__builtin_expect(hi - 0x38100000u < 0x47E00000u, 1)) { *out = (f64)(f32)v; return 1; }
    if (hi >= 0x7FF00000u) return 0;
    if (cpu->fpscr & 0x4u) {
        /* the flushed zero goes through an empty asm: gcc folds e.g. x - fabs(z) -> x for a known zero z,
           which is only right under round-to-nearest (FPSCR RN=3: +0 - +0 = -0) */
        f64 z = cg_val(b & 0x8000000000000000ull); NIMBUS_FP_BARRIER(z); *out = z; return 1;
    }
    *out = (f64)(f32)v; return 1;
}
/* ppc_fadds_ool / ppc_fsubs_ool / ppc_fmuls_ool with play-mode status (sagas_fp_fast); same accept set:
   finite v (fmuls: and a multiplier that is not denormal, force_25_bit). The _k forms take the
   play-mode flag as an argument: 1 inside functions versioned on sagas_fp_fast (fpfast.py "ver"). */
CGF_AI int cgf_fadds_k(int fast, CPUState* cpu, f64 a, f64 b, f64* out) {
    return __builtin_expect(fast, 1) ? cgf_round_single(cpu, a + b, out) : 0;
}
CGF_AI int cgf_fsubs_k(int fast, CPUState* cpu, f64 a, f64 b, f64* out) {
    return __builtin_expect(fast, 1) ? cgf_round_single(cpu, a - b, out) : 0;
}
CGF_AI int cgf_fmuls_k(int fast, CPUState* cpu, f64 a, f64 c, f64* out) {
    if (__builtin_expect(fast, 1)) {
        const u64 cb = cg_bits(c);
        if (__builtin_expect((cb & 0x7FF0000000000000ull) != 0, 1) || (cb & 0x000FFFFFFFFFFFFFull) == 0)
            return cgf_round_single(cpu, a * cg_val((cb & 0xFFFFFFFFF8000000ull) + (cb & 0x0000000008000000ull)), out);
    }
    return 0;
}
#define cgf_fadds(cpu, a, b, out) cgf_fadds_k(sagas_fp_fast, cpu, a, b, out)
#define cgf_fsubs(cpu, a, b, out) cgf_fsubs_k(sagas_fp_fast, cpu, a, b, out)
#define cgf_fmuls(cpu, a, c, out) cgf_fmuls_k(sagas_fp_fast, cpu, a, c, out)
#define cgfv_fadds(cpu, a, b, out) cgf_fadds_k(1, cpu, a, b, out)
#define cgfv_fsubs(cpu, a, b, out) cgf_fsubs_k(1, cpu, a, b, out)
#define cgfv_fmuls(cpu, a, c, out) cgf_fmuls_k(1, cpu, a, c, out)
/* cg_fp.h's cg_fma with the play-mode flag known to be set (versioned functions): the same code with
   the sagas_fp_fast test removed */
CGF_AI bool cgfv_fma(CPUState* cpu, f64 a, f64 c, f64 b, bool single, bool subtract, bool negative, f64* output) {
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
        /* AArch64 selects -fma() as fnmadd, which gives +0 on an exact zero where PowerPC and x86 give -0 */
        NIMBUS_FP_BARRIER(r);
        *output = negative ? -r : r;
        return true;
    }
    return ppc_fma_ool(cpu, a, c, b, single, subtract, negative, output);
}
/* cg_fma (= ppc_fma_ool's play-mode fast path) with the same accept set, tested more cheaply:
   single forms need a normal or zero multiplier up front (force_25_bit; this also keeps a NaN c from
   being rounded into a finite value); then a finite result implies finite a, b, c (Inf or NaN anywhere
   gives an Inf or NaN result), and a non-finite result is accepted only when a, b, c are all finite
   (overflow), exactly as cg_fma/ppc_fma_ool accept it. Refused cases call ppc_fma_ool, as cg_fma does. */
CGF_AI bool cgf_fma(CPUState* cpu, f64 a, f64 c, f64 b, bool single, bool subtract, bool negative, f64* output) {
    if (__builtin_expect(sagas_fp_fast, 1)) {
        const u64 E = 0x7FF0000000000000ull, cb = cg_bits(c);
        if (!single || __builtin_expect((cb & E) - 0x0010000000000000ull < 0x7FE0000000000000ull, 1) || (cb << 1) == 0) {
            const f64 rc = single ? cg_val((cb & 0xFFFFFFFFF8000000ull) + (cb & 0x0000000008000000ull)) : c;
            f64 r = __builtin_fma(a, rc, subtract ? -b : b);
            const u64 rb = cg_bits(r);
            if (__builtin_expect((rb & E) != E, 1) ||
                ((cg_bits(a) & E) != E && (cg_bits(b) & E) != E && (cb & E) != E)) {
                if (single) {
                    if (__builtin_expect((rb & 0x000000001FFFFFFFull) == 0x0000000010000000ull, 0) && (cpu->fpscr & 3u) == 0)
                        return ppc_fma_ool(cpu, a, c, b, single, subtract, negative, output);
                    r = (f64)(f32)r;
                }
                NIMBUS_FP_BARRIER(r);
                *output = negative ? -r : r;
                return true;
            }
        }
    }
    return ppc_fma_ool(cpu, a, c, b, single, subtract, negative, output);
}
/* lfs widening: sagas_f32_from_bits plus +-0 on the fast path (cvtss2sd of a zero is exact, also under
   DAZ); denormal, Inf and NaN bits go out of line to dolrecomp_f32_from_bits. */
static __attribute__((noinline, cold)) f64 cgf_f32_from_bits_slow(u32 bits) { return dolrecomp_f32_from_bits(bits); }
CGF_AI f64 cgf_f32_from_bits(u32 bits) {
    if (__builtin_expect(((bits >> 23) & 0xFFu) - 1u < 254u, 1) || (bits << 1) == 0) { float f; memcpy(&f, &bits, 4); return (f64)f; }
#ifdef CGF_LFS_INLINE_SLOW
    return dolrecomp_f32_from_bits(bits);
#else
    return cgf_f32_from_bits_slow(bits);
#endif
}
/* fctiwz: ppc_fctiw(toward_zero) for a value whose truncation fits s32 (a NaN fails the range test):
   the same steps and status (FI/FR at DolRecomp's 0x4000/0x2000, set_fp_exception(XX) with FX and the
   ppc_fpscr_updated summaries); the same host operations (roundsd, ucomisd), so DAZ treats a denormal
   value the same way. Everything else: ppc_fctiw. */
CGF_AI bool cgf_fctiwz(CPUState* cpu, f64 value, u64* output) {
    const f64 rounded = __builtin_trunc(value);
    if (__builtin_expect(rounded < 2147483648.0 && !(rounded < -2147483648.0), 1)) {
        const u32 result = (u32)(s32)rounded;
        u32 fpscr = cpu->fpscr & ~0x00006000u;
        if (rounded != value) {
            if (!(fpscr & 0x02000000u)) fpscr |= 0x80000000u;
            fpscr |= 0x02000000u;
            fpscr = (fpscr & ~0x20000000u) | ((fpscr & 0x01F80700u) ? 0x20000000u : 0u);
            fpscr = (fpscr & ~0x40000000u) | ((((fpscr >> 22) & fpscr & 0x000000F8u) != 0) ? 0x40000000u : 0u);
            fpscr |= 0x00004000u;
            if (__builtin_fabs(rounded) > __builtin_fabs(value)) fpscr |= 0x00002000u;
        }
        cpu->fpscr = fpscr;
        *output = 0xFFF8000000000000ull | result | ((result == 0 && __builtin_signbit(value)) ? 0x100000000ull : 0ull);
        return true;
    }
    return ppc_fctiw(cpu, value, true, output);
}
/* fdivs: binary_single(FP_DIV) for a finite quotient is cpu.h's ppc_single_result_ (force_single,
   set_fi_fr, write fpr/ps1, FPRF): no exception bit can change, so binary_result_enabled passes.
   An Inf/NaN quotient (divide by zero, NaN operands, overflow to Inf) calls ppc_fdivs. */
CGF_AI void cgf_fdivs(CPUState* cpu, u8 d, u8 a, u8 b) {
    const f64 v = cpu->fpr[a] / cpu->fpr[b];
    if (__builtin_expect((cg_bits(v) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull, 1)) {
        ppc_single_result_(cpu, d, v);
        /* the caller reloads fpr[d]/ps1[d]: keep gcc from forwarding a known (NI-flushed) zero into
           round-to-nearest-only folds (see cgf_round_single) */
        __asm__("" : : "r"(cpu) : "memory");
    } else ppc_fdivs(cpu, d, a, b);
}
