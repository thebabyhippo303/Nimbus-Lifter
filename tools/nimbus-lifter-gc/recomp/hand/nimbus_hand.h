// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* Nimbus hand-layer contracts. Original project code; licence reserved to owner. */
#ifndef NIMBUS_HAND_H
#define NIMBUS_HAND_H
#include "nimbus_prelude.h"
#include "nimbus_fp_inline.h"
#include <fenv.h>

/* Test-only F1 knob. Unit predicates check it before any speculative reads. */
#ifndef NIMBUS_HAND_FORCE_FALLBACK
#define NIMBUS_HAND_FORCE_FALLBACK 0
#endif

#if defined(NIMBUS_NO_LEGACY_NAMES)
#include "nimbus_cpu.h"
#define NIMBUS_HAND_CPU NimbusCPU
#define NIMBUS_HAND_RAM_OFFSET nimbus_ppc_ram_offset
#define NIMBUS_HAND_READ32 nimbus_mem_read32
#define NIMBUS_HAND_WRITE32 nimbus_mem_write32
#else
/* Markerless historical trees get CPUState from their generated header. */
#define NIMBUS_HAND_CPU CPUState
#define NIMBUS_HAND_RAM_OFFSET ppc_ram_offset
#define NIMBUS_HAND_READ32 mem_read32
#define NIMBUS_HAND_WRITE32 mem_write32
#endif

static inline bool nimbus_hand_ram(NIMBUS_HAND_CPU *cpu, u32 address, u32 size, u32 alignment) {
    const u32 offset = NIMBUS_HAND_RAM_OFFSET(address);
    return alignment && !(alignment & (alignment - 1u)) && !(address & (alignment - 1u)) &&
           size <= cpu->ram_size && offset <= cpu->ram_size - size;
}
static inline bool nimbus_hand_fp(NIMBUS_HAND_CPU *cpu) { return (cpu->msr & NIMBUS_MSR_FP) != 0; }
/* Accessors retain the runtime's MMIO, reservation, journal and gather-pipe contract. */
static inline u32 nimbus_hand_load32(NIMBUS_HAND_CPU *cpu, u32 address) { return NIMBUS_HAND_READ32(cpu, address); }
static inline void nimbus_hand_store32(NIMBUS_HAND_CPU *cpu, u32 address, u32 value) { NIMBUS_HAND_WRITE32(cpu, address, value); }
#undef NIMBUS_HAND_CPU
#undef NIMBUS_HAND_RAM_OFFSET
#undef NIMBUS_HAND_READ32
#undef NIMBUS_HAND_WRITE32
#endif
