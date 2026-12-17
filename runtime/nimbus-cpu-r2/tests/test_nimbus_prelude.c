// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* test_nimbus_prelude.c - unit tests for nimbus_prelude.h and
 * nimbus_fp_inline.h.
 *
 * Run on the mini or desktop, never on the laptop:
 *   cc -std=c11 -Wall -Wextra -Werror -I include \
 *      tests/test_nimbus_prelude.c -o /tmp/test_nimbus_prelude -lm
 *   /tmp/test_nimbus_prelude
 *
 * Expected values below are IEEE-754 results worked out from the bit
 * layouts (normals and denormals cross-checked against exact widening,
 * inf/NaN against the bit-placement rules in the headers). The exhaustive
 * comparison against the old build lives in prelude_oracle_diff.c.
 */
/* Keep the prelude's CPU-state include light in this standalone test. */
#define NIMBUS_CPU_STATE_HEADER "cpu/nimbus_types.h"

#include "nimbus_fp_inline.h"

#include <stdio.h>
#include <stdlib.h>

unsigned nimbus_call_depth = 0;

static int failures = 0;

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                           \
            failures += 1;                                                                                             \
        }                                                                                                              \
    } while (0)

#define CHECK_U64(got, want)                                                                                           \
    do {                                                                                                               \
        const u64 g_ = (got), w_ = (want);                                                                             \
        if (g_ != w_) {                                                                                                \
            fprintf(stderr, "FAIL %s:%d: got 0x%016llx want 0x%016llx\n", __FILE__, __LINE__,                          \
                    (unsigned long long)g_, (unsigned long long)w_);                                                   \
            failures += 1;                                                                                             \
        }                                                                                                              \
    } while (0)

#define CHECK_U32(got, want)                                                                                           \
    do {                                                                                                               \
        const u32 g_ = (got), w_ = (want);                                                                             \
        if (g_ != w_) {                                                                                                \
            fprintf(stderr, "FAIL %s:%d: got 0x%08x want 0x%08x\n", __FILE__, __LINE__, g_, w_);                      \
            failures += 1;                                                                                             \
        }                                                                                                              \
    } while (0)

static u64 widened(u32 bits) { return nimbus_f64_bits(nimbus_f64_from_f32_bits(bits)); }

static f64 from_f64_bits(u64 bits) { return nimbus_f64_from_bits(bits); }

/* Slow one-bit-at-a-time rotate: the reference for PRE-3. */
static u32 rotl_ref(u32 v, u32 shift) {
    u32 s = shift & 31u;
    while (s-- > 0u) v = (u32)((v << 1) | (v >> 31));
    return v;
}

static void test_depth(void) {
    /* PRE-2: 24 enters succeed, the 25th fails and changes nothing, leave
     * at 0 stays 0, and enter succeeds again after a leave. */
    nimbus_call_depth = 0;
    for (int i = 0; i < 24; i++) CHECK(nimbus_depth_enter() == 1);
    CHECK(nimbus_call_depth == 24u);
    CHECK(nimbus_depth_enter() == 0);
    CHECK(nimbus_call_depth == 24u);
    nimbus_depth_leave();
    CHECK(nimbus_call_depth == 23u);
    CHECK(nimbus_depth_enter() == 1);
    CHECK(nimbus_call_depth == 24u);
    nimbus_call_depth = 0;
    nimbus_depth_leave();
    CHECK(nimbus_call_depth == 0u);
    CHECK(NIMBUS_MAX_CALL_DEPTH == 24);
    CHECK(NIMBUS_LOOP_BUDGET == 256);
}

static void test_rotl(void) {
    /* PRE-3: every shift against the slow reference. */
    static const u32 values[] = {0u, 1u, 0x80000001u, 0xDEADBEEFu, 0xFFFFFFFFu};
    for (unsigned vi = 0; vi < sizeof values / sizeof values[0]; vi++) {
        for (u32 s = 0; s < 64u; s++) CHECK_U32(nimbus_rotl32(values[vi], s), rotl_ref(values[vi], s));
    }
    CHECK_U32(nimbus_rotl32(0xDEADBEEFu, 0u), 0xDEADBEEFu);
    CHECK_U32(nimbus_rotl32(0x80000001u, 1u), 0x00000003u);
}

static void test_widen(void) {
    /* PRE-4 vectors: input single bits -> output double bits. */
    CHECK_U64(widened(0x00000000u), 0x0000000000000000ull); /* +0 */
    CHECK_U64(widened(0x80000000u), 0x8000000000000000ull); /* -0 */
    CHECK_U64(widened(0x3F800000u), 0x3FF0000000000000ull); /* 1.0 */
    CHECK_U64(widened(0xBF800000u), 0xBFF0000000000000ull); /* -1.0 */
    CHECK_U64(widened(0xC0200000u), 0xC004000000000000ull); /* -2.5 */
    CHECK_U64(widened(0x00800000u), 0x3810000000000000ull); /* smallest normal */
    CHECK_U64(widened(0x7F7FFFFFu), 0x47EFFFFFE0000000ull); /* largest normal */
    CHECK_U64(widened(0xFF7FFFFFu), 0xC7EFFFFFE0000000ull);
    /* Denormals normalise exactly. */
    CHECK_U64(widened(0x00000001u), 0x36A0000000000000ull); /* 2^-149 */
    CHECK_U64(widened(0x00000002u), 0x36B0000000000000ull); /* 2^-148 */
    CHECK_U64(widened(0x00400000u), 0x3800000000000000ull); /* 2^-127 */
    CHECK_U64(widened(0x007FFFFFu), 0x380FFFFFC0000000ull); /* largest denormal */
    /* Inf and NaN are placed by bits; signaling payloads survive. */
    CHECK_U64(widened(0x7F800000u), 0x7FF0000000000000ull); /* +inf */
    CHECK_U64(widened(0xFF800000u), 0xFFF0000000000000ull); /* -inf */
    CHECK_U64(widened(0x7FC00000u), 0x7FF8000000000000ull); /* quiet NaN */
    CHECK_U64(widened(0x7F800001u), 0x7FF0000020000000ull); /* signaling, payload 1 */
    CHECK_U64(widened(0xFFA00000u), 0xFFF4000000000000ull); /* signaling, -1 payload bit */
}

static void test_narrow(void) {
    /* PRE-5 vectors: input double bits -> stored single bits. */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x3FF0000000000000ull)), 0x3F800000u); /* 1.0 */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0xBFF8000000000000ull)), 0xBFC00000u); /* -1.5 */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x4000000000000000ull)), 0x40000000u); /* 2.0 */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x3FE0000000000000ull)), 0x3F000000u); /* 0.5 */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x0000000000000000ull)), 0x00000000u); /* +0 */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x8000000000000000ull)), 0x80000000u); /* -0 */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x3810000000000000ull)), 0x00800000u); /* 2^-126 */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x47EFFFFFE0000000ull)), 0x7F7FFFFFu); /* max normal */
    /* Denormal window, E 874..896. */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x3800000000000000ull)), 0x00400000u); /* 2^-127, E 896 */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x36A0000000000000ull)), 0x00000001u); /* 2^-149, E 874 */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x3730000000000000ull)), 0x00000200u); /* E 883 */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0xB7D0000000000000ull)), 0x80080000u); /* E 893, sign */
    /* Below 874 the bit-selection formula still applies. */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x35F0000000000000ull)), 0x2F800000u); /* E 863 */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x0000000000000001ull)), 0x00000000u); /* double denormal */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x8000000000000001ull)), 0x80000000u);
    /* Inf/NaN keep their payload bits; nothing is quieted. */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x7FF0000000000000ull)), 0x7F800000u); /* +inf */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x7FF8000000000000ull)), 0x7FC00000u); /* quiet NaN */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0xFFF8000000000000ull)), 0xFFC00000u);
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x7FF0000000000001ull)), 0x7F800000u); /* signaling */
    CHECK_U32(nimbus_f32_bits_from_f64(from_f64_bits(0x7FEFFFFFFFFFFFFFull)), 0x7F7FFFFFu); /* E 2046 */
    /* Widening then narrowing is the identity on single bit patterns that
     * a single load can produce, NaN payloads included. */
    static const u32 singles[] = {0x00000000u, 0x80000000u, 0x3F800000u, 0x00000001u, 0x007FFFFFu,
                                  0x7F800000u, 0x7FC00000u, 0x7F800001u, 0xFFA00000u};
    for (unsigned i = 0; i < sizeof singles / sizeof singles[0]; i++) {
        CHECK_U32(nimbus_f32_bits_from_f64(nimbus_f64_from_f32_bits(singles[i])), singles[i]);
    }
}

static void test_bit_casts(void) {
    /* PRE-6: raw copies round-trip; paired wrappers match PRE-4/PRE-5. */
    CHECK_U64(nimbus_f64_bits(nimbus_f64_from_bits(0x7FF0000000000001ull)), 0x7FF0000000000001ull);
    CHECK_U64(nimbus_f64_bits(nimbus_f64_from_bits(0x8000000000000000ull)), 0x8000000000000000ull);
    CHECK_U64(nimbus_f64_bits(nimbus_ps_f64_from_f32_bits(0x3F800000u)),
              nimbus_f64_bits(nimbus_f64_from_f32_bits(0x3F800000u)));
    CHECK_U32(nimbus_ps_f32_bits_from_f64(1.0), nimbus_f32_bits_from_f64(1.0));
}

static void test_fp_inline(void) {
    /* HLP-2: quieting, the default NaN, NaN operand order, classification,
     * multiplier rounding and the paired operations on values. */
    const f64 snan = from_f64_bits(0x7FF0000000000001ull);
    const f64 qnan = from_f64_bits(0x7FF8000000000000ull);
    CHECK_U64(nimbus_f64_bits(nimbus_fp_quieten(snan)), 0x7FF8000000000001ull);
    CHECK_U64(nimbus_f64_bits(nimbus_fp_default_nan()), 0x7FF8000000000000ull);
    CHECK_U64(nimbus_f64_bits(nimbus_fp_lane2(snan, 1.0, 2.0)), 0x7FF8000000000001ull);
    CHECK_U64(nimbus_f64_bits(nimbus_fp_lane2(1.0, snan, 2.0)), 0x7FF8000000000001ull);
    CHECK_U64(nimbus_f64_bits(nimbus_fp_lane2(1.0, 2.0, qnan)), 0x7FF8000000000000ull);
    CHECK_U64(nimbus_f64_bits(nimbus_fp_lane3(1.0, 2.0, snan, 3.0)), 0x7FF8000000000001ull);
    CHECK(nimbus_fp_is_nan(qnan) && !nimbus_fp_is_nan(1.0));

    CHECK_U32(nimbus_fp_classify_f32(0.0f), 0x02u);
    CHECK_U32(nimbus_fp_classify_f32(-0.0f), 0x12u);
    CHECK_U32(nimbus_fp_classify_f32(1.0f), 0x04u);
    CHECK_U32(nimbus_fp_classify_f32(-1.0f), 0x08u);
    CHECK_U32(nimbus_fp_set_fprf(0xFFFFFFFFu, 0x04u), 0xFFFE4FFFu);

    /* Multiplier rounding to 25 bits: pi keeps 0x400921FB50000000. */
    CHECK_U64(nimbus_f64_bits(nimbus_fp_round_multiplier(3.141592653589793)), 0x400921FB50000000ull);
    CHECK_U64(nimbus_f64_bits(nimbus_fp_round_multiplier(1.0)), nimbus_f64_bits(1.0));
    CHECK_U64(nimbus_f64_bits(nimbus_fp_round_multiplier(0.1)), 0x3FB99999A0000000ull);

    /* Paired add/mul/muls0/madd on values, FPRF from lane 0 (+normal). */
    f64 d0, d1;
    u32 fprf;
    nimbus_fp_ps_add(1.0, 2.0, 3.0, 4.0, &d0, &d1, &fprf);
    CHECK(d0 == 4.0 && d1 == 6.0 && fprf == 0x04u);
    nimbus_fp_ps_sub(1.0, 2.0, 3.0, 4.0, &d0, &d1, &fprf);
    CHECK(d0 == -2.0 && d1 == -2.0);
    nimbus_fp_ps_mul(2.0, 3.0, 4.0, 5.0, &d0, &d1, &fprf);
    CHECK(d0 == 8.0 && d1 == 15.0);
    nimbus_fp_ps_muls0(2.0, 3.0, 4.0, &d0, &d1, &fprf);
    CHECK(d0 == 8.0 && d1 == 12.0);
    nimbus_fp_ps_madd(0, 2.0, 3.0, 4.0, 5.0, 1.0, 1.0, 0, 0, &d0, &d1, &fprf);
    CHECK(d0 == 9.0 && d1 == 16.0);
    nimbus_fp_ps_madd(0, 2.0, 3.0, 4.0, 5.0, 1.0, 1.0, 1, 0, &d0, &d1, &fprf);
    CHECK(d0 == 7.0 && d1 == 14.0);
    nimbus_fp_ps_madd(0, 2.0, 3.0, 4.0, 5.0, 1.0, 1.0, 0, 1, &d0, &d1, &fprf);
    CHECK(d0 == -9.0 && d1 == -16.0);
    /* A NaN lane propagates through a paired operation; the per-lane
     * single rounding keeps only the top payload bits, so this signaling
     * payload (bit 0) becomes the quiet NaN pattern. */
    nimbus_fp_ps_add(snan, 1.0, 1.0, 1.0, &d0, &d1, &fprf);
    CHECK_U64(nimbus_f64_bits(d0), 0x7FF8000000000000ull);
    CHECK(d1 == 2.0);
    /* FMA single value in the ordinary case: 2*3+1, already single-exact. */
    CHECK(nimbus_fp_fma_single_value(0, 2.0, 3.0, 1.0) == 7.0);
}

int main(void) {
    test_depth();
    test_rotl();
    test_widen();
    test_narrow();
    test_bit_casts();
    test_fp_inline();
    if (failures != 0) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return EXIT_FAILURE;
    }
    printf("all nimbus prelude checks passed\n");
    return EXIT_SUCCESS;
}
