// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* cpu/nimbus_types.h - the older include path and spellings of the scalar helpers, for trees generated before the
 * Nimbus rename: includes nimbus_types.h and maps bswap16, bswap32, sign_extend, read_be16/32/64 and
 * write_be16/32/64 onto it. Also reachable as common/types.h. New code includes nimbus_types.h. */
#ifndef NIMBUS_LEGACY_TYPES_H
#define NIMBUS_LEGACY_TYPES_H

#include "../nimbus_types.h"

/* A tree that still carries the pre-Nimbus types header may have included it first; it defines these already, and
   marking it as included keeps a later copy out. */
#ifndef DOLRECOMP_TYPES_H
#define DOLRECOMP_TYPES_H 1
static inline u16 bswap16(u16 x) { return nimbus_bswap16(x); }
static inline u32 bswap32(u32 x) { return nimbus_bswap32(x); }
static inline s32 sign_extend(u32 value, int bits) { return nimbus_sign_extend(value, bits); }
static inline u16 read_be16(const void* p) { return nimbus_load_be16(p); }
static inline u32 read_be32(const void* p) { return nimbus_load_be32(p); }
static inline u64 read_be64(const void* p) { return nimbus_load_be64(p); }
static inline void write_be16(void* p, u16 x) { nimbus_store_be16(p, x); }
static inline void write_be32(void* p, u32 x) { nimbus_store_be32(p, x); }
static inline void write_be64(void* p, u64 x) { nimbus_store_be64(p, x); }
#endif

#endif /* NIMBUS_LEGACY_TYPES_H */
