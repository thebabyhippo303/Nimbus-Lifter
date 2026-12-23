// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* test_cold_helpers: a cold helper (NIMBUS_COLD_HELPER, nimbus_fm_store_cold*) must leave what its caller keeps in
 * 256-bit registers alone. Compilers keep guest registers there when they optimise with a profile, so a helper that
 * clears the upper halves on its way out turns guest registers into zero.
 *
 * Every helper is called on an input that really reaches it, while twelve 256-bit values are live. Build it with the
 * compiler and the -march that build the cores:
 * clang -O2 -march=x86-64-v3 -std=gnu11 -ffp-contract=off -fno-strict-aliasing -DNIMBUS_NO_FASTMEM -Iinclude
 *    tests/test_cold_helpers.c tests/host_syms.c src/nimbus_cpu.c -lm */
#include <stdio.h>
#include <string.h>
#include "cpu/cpu.h"
#include "nimbus_fp_inline.h"

#if !defined(__AVX2__) || !defined(NIMBUS_FP_PAIRS)
int main(void) { puts("test_cold_helpers: SKIP, built without AVX2 and FMA3: no 256-bit registers in use"); return 0; }
#else
static volatile u64 sink;
static u32 seed[8] = {0x815D7640u, 0x80A7D9B0u, 0x80A7DE98u, 0x815D75B4u, 0x815DC25Bu, 0x815DC25Cu, 0x815D7640u, 0x00000001u};
static f64 from_bits(u64 b) { f64 d; memcpy(&d, &b, 8); return d; }
static u64 to_bits(f64 d) { u64 b; memcpy(&b, &d, 8); return b; }

/* The call runs with v[0..11] in registers; the empty asm statements keep the compiler from knowing or moving them */
#define CHECK(name, ...)                                                                                                \
    static __attribute__((noinline)) int check_##name(void) {                                                           \
        const __m256i want = _mm256_loadu_si256((const __m256i*)seed);                                                  \
        __m256i a = want, b = want, c = want, d = want, e = want, f = want, g = want, h = want, i = want, j = want,     \
                k = want, l = want;                                                                                     \
        __asm__("" : "+x"(a), "+x"(b), "+x"(c), "+x"(d), "+x"(e), "+x"(f), "+x"(g), "+x"(h), "+x"(i), "+x"(j),          \
                "+x"(k), "+x"(l));                                                                                      \
        __VA_ARGS__;                                                                                                     \
        __asm__("" : "+x"(a), "+x"(b), "+x"(c), "+x"(d), "+x"(e), "+x"(f), "+x"(g), "+x"(h), "+x"(i), "+x"(j),          \
                "+x"(k), "+x"(l));                                                                                      \
        const __m256i all[12] = {a, b, c, d, e, f, g, h, i, j, k, l};                                                   \
        int lost = 0;                                                                                                   \
        for (int n = 0; n < 12; ++n) lost += _mm256_movemask_epi8(_mm256_cmpeq_epi32(all[n], want)) != -1;              \
        printf("  %-12s %s", #name, lost ? "FAIL" : "ok");                                                              \
        if (lost) printf(", %d of 12 registers changed", lost);                                                         \
        puts("");                                                                                                       \
        return lost;                                                                                                    \
    }

/* 1 * 1 + 2^-24 lies exactly between two singles */
static volatile f64 one = 1.0, half_ulp = 0x1p-24;
static volatile u64 nan_bits = 0x7FF8000000000000ull, tiny_bits = 1ull;
static volatile u32 tiny_single = 1u;
CHECK(single_tie, sink = to_bits(nimbus_fused_single(0, one, one, half_ulp)))
CHECK(multiplier, sink = to_bits(nimbus_gekko_multiplier(from_bits(tiny_bits))))
CHECK(psq_single, sink = to_bits(nimbus_psq_f32(tiny_single)))
#define PAIR(name, CALL)                                                                                                \
    CHECK(name, { f64 d0, d1; u32 cls; const f64 x = one, n = from_bits(nan_bits); CALL; sink = to_bits(d0) + to_bits(d1) + cls; })
PAIR(ps_add, nimbus_fp_ps_add(x, n, x, x, &d0, &d1, &cls))
PAIR(ps_sub, nimbus_fp_ps_sub(x, n, x, x, &d0, &d1, &cls))
PAIR(ps_mul, nimbus_fp_ps_mul(x, n, x, x, &d0, &d1, &cls))
PAIR(ps_madd, nimbus_fp_ps_madd(0, x, n, x, x, x, x, 0, 0, &d0, &d1, &cls))

int main(void) {
    const int bad = check_single_tie() + check_multiplier() + check_psq_single() + check_ps_add() + check_ps_sub() +
                    check_ps_mul() + check_ps_madd();
    puts(bad ? "test_cold_helpers: FAIL" : "test_cold_helpers: PASS");
    return bad != 0;
}
#endif
