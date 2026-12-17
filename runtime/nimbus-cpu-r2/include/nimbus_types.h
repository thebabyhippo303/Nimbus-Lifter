// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* nimbus_types.h - fixed-width scalars and big-endian helpers for Nimbus CPU code.
 *
 * Shared by the CPU runtime, recompiled guest code and the Nimbus Host. The short scalar names (u8 .. f64) are the
 * spelling generated code uses; everything else here carries the nimbus_ prefix. Older helper spellings live in the
 * legacy header cpu/cpu.h and nowhere else.
 */
#ifndef NIMBUS_TYPES_H
#define NIMBUS_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* unsigned and signed integers by width, then the two IEEE formats */
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;
typedef float f32;
typedef double f64;

/* byte reversal */
static inline u16 nimbus_bswap16(u16 x) { return __builtin_bswap16(x); }
static inline u32 nimbus_bswap32(u32 x) { return __builtin_bswap32(x); }
static inline u64 nimbus_bswap64(u64 x) { return __builtin_bswap64(x); }

/* Interpret the low `width` bits (1..32) of a field as two's complement: flipping the field's top bit and then
   subtracting its weight maps 0..2^(w-1)-1 to itself and 2^(w-1)..2^w-1 to the negatives. Bits above the field pass
   through unchanged, so callers normally pass a clean field. */
static inline s32 nimbus_sign_extend(u32 field, int width) {
    const u32 top = 1u << (width - 1);
    return (s32)((field ^ top) - top);
}

/* Guest memory is big-endian. These read and write it through host pointers of any alignment. */
#define NIMBUS_BE_ACCESS(bits)                                                                                          \
    static inline u##bits nimbus_load_be##bits(const void* p) {                                                         \
        u##bits raw;                                                                                                    \
        __builtin_memcpy(&raw, p, sizeof raw);                                                                          \
        return nimbus_bswap##bits(raw);                                                                                 \
    }                                                                                                                   \
    static inline void nimbus_store_be##bits(void* p, u##bits value) {                                                 \
        const u##bits raw = nimbus_bswap##bits(value);                                                                  \
        __builtin_memcpy(p, &raw, sizeof raw);                                                                          \
    }
NIMBUS_BE_ACCESS(16)
NIMBUS_BE_ACCESS(32)
NIMBUS_BE_ACCESS(64)
#undef NIMBUS_BE_ACCESS

#endif /* NIMBUS_TYPES_H */
