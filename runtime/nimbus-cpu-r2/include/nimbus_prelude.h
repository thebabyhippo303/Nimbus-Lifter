// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* nimbus_prelude.h - support header included at the top of every recompiled
 * guest function file.
 *
 * Our own replacement for the generated prelude (licence chosen by the owner;
 * no GPL code). Written from the interface cards in "Prelude license map
 * (redacted)" and the PowerPC Programming Environments manual (Appendix D
 * load/store conversions, chapter 4 rotates). No GPL source was consulted.
 *
 * Contents: build knobs (PRE-1), the host call-depth guard (PRE-2), a 32-bit
 * rotate (PRE-3), the single<->double bit conversions behind lfs/stfs and
 * psq_l/psq_st float (PRE-4/PRE-5), and raw bit casts plus paired-single
 * wrappers for those conversions (PRE-6).
 *
 * Targets Android arm64-v8a (NDK r29) and Linux x86_64, plain C, no asm and
 * no x86-only intrinsics. Intended flags: -Wall -Wextra -Werror.
 *
 * nimbus-cpu r2: the CPU state comes from nimbus_cpu.h. Until the emitter
 * spells the Nimbus names, the older names are mapped too (cpu/cpu.h);
 * define NIMBUS_NO_LEGACY_NAMES to build without them.
 */
#ifndef NIMBUS_PRELUDE_H
#define NIMBUS_PRELUDE_H

#include <math.h>
#include <string.h>

#include "nimbus_types.h"

/* Forced inlining for the hot helpers. Clang PGO left the store conversion out of line (4.5% + 1.8% of the
 * Sagas CPU thread spent in calls), and the small helpers gain nothing from a call. The load conversion is not
 * forced: its denormal loop is large, and loads already take sagas_dc.h's inline normal-value path.
 * -DNIMBUS_NO_INL_TOBITS leaves the store conversion a plain inline (for A/B runs). */
#if defined(__GNUC__) || defined(__clang__)
#define NIMBUS_HOT static inline __attribute__((always_inline))
#else
#define NIMBUS_HOT static inline
#endif
#if defined(NIMBUS_NO_INL_TOBITS) || defined(SAGAS_NO_INL_TOBITS)
#define NIMBUS_STORE_CVT static inline
#else
#define NIMBUS_STORE_CVT NIMBUS_HOT
#endif

/* ---- PRE-1: build knobs -------------------------------------------------- */
/* The target CPU is a Gekko and is named as such to the runtime. The
 * CPU-state header path is overridable so a tree laid out differently can
 * point the prelude at its own copy; the default matches the nimbus-cpu
 * include layout. The loop budget bounds how many guest cycles a loop may
 * run before control returns to the dispatcher. */
#define NIMBUS_CPU_IS_GEKKO 1
#define NIMBUS_CPU_NAME "gekko"
#ifndef NIMBUS_CPU_STATE_HEADER
#define NIMBUS_CPU_STATE_HEADER "nimbus_cpu.h"
#endif
#include NIMBUS_CPU_STATE_HEADER
#ifndef NIMBUS_NO_LEGACY_NAMES
#include "cpu/cpu.h"
#endif
#ifndef NIMBUS_LOOP_BUDGET
#define NIMBUS_LOOP_BUDGET 256
#endif

/* ---- PRE-2: host call-depth guard ---------------------------------------- */
/* Direct chunk-to-chunk calls nest on the host stack. Guest call chains can
 * be arbitrarily deep, so nesting past the limit refuses the direct call;
 * the caller then returns to the dispatcher, which runs the target itself,
 * so refusal never changes guest behaviour. The counter lives in the
 * runtime (one definition) and is only touched on the single CPU thread. */
#ifndef NIMBUS_MAX_CALL_DEPTH
#define NIMBUS_MAX_CALL_DEPTH 24
#endif
extern unsigned nimbus_call_depth;

NIMBUS_HOT int nimbus_depth_enter(void) {
    if (nimbus_call_depth >= (unsigned)NIMBUS_MAX_CALL_DEPTH) return 0;
    nimbus_call_depth += 1u;
    return 1;
}

NIMBUS_HOT void nimbus_depth_leave(void) {
    if (nimbus_call_depth > 0u) nimbus_call_depth -= 1u;
}

/* ---- PRE-3: 32-bit rotate left ------------------------------------------- */
/* The shift is taken mod 32; a shift of 0 returns the value unchanged and
 * never shifts by 32. Compilers turn this into one rotate instruction on
 * x86_64 and arm64. Used by rlwinm, rlwnm and rlwimi. */
NIMBUS_HOT u32 nimbus_rotl32(u32 value, u32 shift) {
    const u32 s = shift & 31u;
    return (u32)((value << s) | (value >> ((0u - s) & 31u)));
}

/* ---- PRE-6 (part): raw 64-bit bit casts ----------------------------------- */
/* Plain 8-byte copies: no conversion, no NaN handling of any kind. */
NIMBUS_HOT f64 nimbus_f64_from_bits(u64 bits) {
    f64 v;
    memcpy(&v, &bits, 8);
    return v;
}

NIMBUS_HOT u64 nimbus_f64_bits(f64 v) {
    u64 bits;
    memcpy(&bits, &v, 8);
    return bits;
}

/* ---- PRE-4: single -> double widening (lfs / psq_l float) ----------------- */
/* The value an FPR holds after a single-precision load. A normal single
 * widens exactly, which a C cast does; the cast is only used there, because
 * on the zero/infinity/NaN path a cast would quiet a signaling NaN and the
 * stored payload must survive bit for bit. A denormal single is normalised
 * by shifting its fraction left until the leading 1 reaches the hidden-bit
 * position, dropping the exponent by one per shift from the double exponent
 * of 2^-126. Zero, infinity and NaN are assembled by placing bits: sign and
 * the top exponent bit at the top, the next three exponent bits set for
 * inf/NaN and clear for zero, and the low 30 bits of the single shifted up
 * by 29. */
static inline f64 nimbus_f64_from_f32_bits(u32 bits) {
    const u32 exp = (bits >> 23) & 0xFFu;
    const u32 frac = bits & 0x007FFFFFu;
    if (exp >= 1u && exp <= 254u) {
        f32 f;
        memcpy(&f, &bits, 4);
        return (f64)f;
    }
    if (exp == 0u && frac != 0u) {
        u32 f = frac;
        u32 shift = 0u;
        while ((f & 0x00800000u) == 0u) {
            f <<= 1;
            shift += 1u;
        }
        const u64 out = ((u64)(bits >> 31) << 63) | ((u64)(897u - shift) << 52) |
                        ((u64)(f & 0x007FFFFFu) << 29);
        return nimbus_f64_from_bits(out);
    }
    {
        const u64 out = ((u64)(bits & 0xC0000000u) << 32) |
                        ((u64)(exp >> 7) * 0x3800000000000000ull) |
                        ((u64)(bits & 0x3FFFFFFFu) << 29);
        return nimbus_f64_from_bits(out);
    }
}

/* ---- PRE-5: double -> single narrowing (stfs / psq_st float) ------------- */
/* The 32 bits a single-precision store writes. No rounding happens here:
 * the value was already rounded when it was computed, and a C cast would
 * both round and quiet NaNs, so the result is selected bit by bit. With E
 * the 11-bit double exponent:
 *   - E above 896 (a normal single, or inf/NaN) or a signed zero, and every
 *     E below 874 (undefined in the manual; the hardware behaviour matched
 *     here uses the same selection): take the top 2 bits of the double,
 *     then the 30 bits just below its top 4 exponent bits. For a normal
 *     single this drops the constant top exponent bits of E - 896 and
 *     leaves the single exponent and the top 23 fraction bits in place.
 *   - E from 874 to 896: the value becomes a single denormal. Put an
 *     explicit leading 1 in front of the top 31 fraction bits, shift right
 *     by 905 - E, and OR in the sign. */
NIMBUS_HOT u32 nimbus_f32_bits_select_(u64 bits) {
    return (u32)(((bits >> 32) & 0xC0000000ull) | ((bits >> 29) & 0x3FFFFFFFull));
}

NIMBUS_STORE_CVT u32 nimbus_f32_bits_from_f64(f64 value) {
    const u64 bits = nimbus_f64_bits(value);
    const u32 exp = (u32)((bits >> 52) & 0x7FFu);
    if (exp > 896u || (bits & 0x7FFFFFFFFFFFFFFFull) == 0u) {
        return nimbus_f32_bits_select_(bits);
    }
    if (exp >= 874u) {
        const u32 significand = 0x80000000u | (u32)((bits >> 21) & 0x7FFFFFFFull);
        return ((u32)(bits >> 32) & 0x80000000u) | (significand >> (905u - exp));
    }
    return nimbus_f32_bits_select_(bits);
}

/* ---- PRE-6 (part): paired-single wrappers --------------------------------- */
/* The paired-single load/store float conversions are the PRE-4 and PRE-5
 * conversions under their own names. New generated code may call the PRE-4
 * and PRE-5 helpers directly and drop these. */
static inline f64 nimbus_ps_f64_from_f32_bits(u32 bits) { return nimbus_f64_from_f32_bits(bits); }

static inline u32 nimbus_ps_f32_bits_from_f64(f64 value) { return nimbus_f32_bits_from_f64(value); }

#endif /* NIMBUS_PRELUDE_H */
