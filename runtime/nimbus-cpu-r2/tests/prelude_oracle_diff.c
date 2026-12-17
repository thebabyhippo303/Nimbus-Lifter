// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* prelude_oracle_diff.c - exhaustive PRE-4 / structured PRE-5 comparison of
 * the clean-room conversions against the old build, used as a black-box
 * oracle (its outputs only; its source is never read).
 *
 * Run on the mini or desktop, never on the laptop. Link it with an object
 * from the old build that provides the two old conversion entry points
 * under the names the existing fast-path headers already call:
 *
 *   cc -std=c11 -Wall -Wextra -Werror -I include \
 *      tests/prelude_oracle_diff.c <old-build-object> -o /tmp/prelude_oracle_diff -lm
 *   /tmp/prelude_oracle_diff widen   # all 2^32 single patterns (a few seconds)
 *   /tmp/prelude_oracle_diff narrow  # every exponent x fraction set, both signs
 *
 * Exit status is 0 on a full match. On a mismatch the first differing input
 * is printed (that value is what the rewrite report must name) and the exit
 * status is 1.
 */
#define NIMBUS_CPU_STATE_HEADER "cpu/nimbus_types.h"

#include "nimbus_prelude.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The old build's conversions, named as the existing fast-path headers
 * (sagas_dc.h and friends) already name them. */
extern f64 dolrecomp_f32_from_bits(u32 bits);
extern u32 dolrecomp_f32_to_bits(f64 value);

unsigned nimbus_call_depth = 0;

static int diff_widen(void) {
    for (u64 i = 0; i <= 0xFFFFFFFFull; i++) {
        const u32 bits = (u32)i;
        const u64 got = nimbus_f64_bits(nimbus_f64_from_f32_bits(bits));
        const u64 want = nimbus_f64_bits(dolrecomp_f32_from_bits(bits));
        if (got != want) {
            printf("first widening difference: input 0x%08x new 0x%016llx old 0x%016llx\n", bits,
                   (unsigned long long)got, (unsigned long long)want);
            return 1;
        }
    }
    printf("widening: all 4294967296 inputs match\n");
    return 0;
}

/* One fraction pattern per interesting shape: zero, all ones, each single
 * bit, the tie patterns, and a fixed pseudo-random walk. */
static int diff_narrow_one(u64 bits) {
    const f64 v = nimbus_f64_from_bits(bits);
    const u32 got = nimbus_f32_bits_from_f64(v);
    const u32 want = dolrecomp_f32_to_bits(v);
    if (got != want) {
        printf("first narrowing difference: input 0x%016llx new 0x%08x old 0x%08x\n",
               (unsigned long long)bits, got, want);
        return 1;
    }
    return 0;
}

static int diff_narrow(void) {
    u64 tested = 0;
    for (u32 sign = 0; sign <= 1u; sign++) {
        for (u32 exp = 0; exp <= 0x7FFu; exp++) {
            const u64 base = ((u64)sign << 63) | ((u64)exp << 52);
            u64 fracs[64];
            unsigned n = 0;
            fracs[n++] = 0u;
            fracs[n++] = 0x000FFFFFFFFFFFFFull;
            for (unsigned b = 0; b < 52u; b++) fracs[n++] = 1ull << b;
            fracs[n++] = 0x0008000000000000ull; /* quiet bit */
            fracs[n++] = 0x0000000000000001ull; /* lowest payload bit */
            u64 walk = 0x9E3779B97F4A7C15ull ^ base;
            for (unsigned k = 0; k < 8u; k++) {
                walk = walk * 6364136223846793005ull + 1442695040888963407ull;
                fracs[n++] = walk & 0x000FFFFFFFFFFFFFull;
            }
            for (unsigned i = 0; i < n; i++) {
                if (diff_narrow_one(base | fracs[i])) return 1;
                tested += 1;
            }
        }
    }
    printf("narrowing: %llu inputs match\n", (unsigned long long)tested);
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "widen") == 0) return diff_widen() ? EXIT_FAILURE : EXIT_SUCCESS;
    if (argc == 2 && strcmp(argv[1], "narrow") == 0) return diff_narrow() ? EXIT_FAILURE : EXIT_SUCCESS;
    fprintf(stderr, "usage: %s widen|narrow\n", argv[0]);
    return EXIT_FAILURE;
}
