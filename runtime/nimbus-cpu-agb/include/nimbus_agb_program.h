// Copyright (c) 2026 The Nimbus Project. All rights reserved.
#pragma once
#include "nimbus_agb_cpu.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { NIMBUS_AGB_PROGRAM_ABI=1, NIMBUS_AGB_PHASE_MODEL_VERSION=2 };
enum { NIMBUS_AGB_QUAL_ARCHITECTURE=1, NIMBUS_AGB_QUAL_TIMING=2,
 NIMBUS_AGB_QUAL_DISCOVERY=4, NIMBUS_AGB_QUAL_FIRMWARE=8,
 NIMBUS_AGB_QUAL_RELEASE=15 };
typedef struct NimbusAgbCodeRange {
 uint32_t begin, length; /* exact byte span, no page rounding */
 uint8_t thumb; /* ISA; ranges in different ISAs may overlap */
} NimbusAgbCodeRange;
typedef struct NimbusAgbRamVariant {
 uint32_t address, opcode;
 uint8_t width, thumb; /* exact instruction length, 2/4 */
} NimbusAgbRamVariant;
/* Immutable game module exports. Never serialize these pointers in snapshots.
 * Production loaders must require QUAL_RELEASE; named development harnesses
 * may inspect/run unqualified modules with an explicit policy. ABI size permits
 * additive fields; host must validate abi_version and struct_size first. */
typedef struct NimbusAgbProgram {
 uint32_t abi_version, struct_size, qualification_flags, pipeline_development;
 const char* game_id;
 const char* rom_sha256; /* 64 lower-case hex chars, or empty if unspecified */
 NimbusAgbDispatch dispatch;
 const NimbusAgbCodeRange* code_ranges;
 uint32_t code_range_count;
 const NimbusAgbRamVariant* ram_variants;
 uint32_t ram_variant_count, instruction_variant_count;
 uint32_t phase_model_version; /* explicit development protocol, not qualification */
 uint32_t cpu_abi_version,cpu_state_size,cpu_host_size;
} NimbusAgbProgram;
/* A generated game core exports this symbol. Shared CPU runtime does not. */
#if defined(_WIN32)
#if defined(NIMBUS_AGB_GAME_MODULE)
#define NIMBUS_AGB_GAME_EXPORT __declspec(dllexport)
#else
#define NIMBUS_AGB_GAME_EXPORT
#endif
#elif defined(__GNUC__)
#define NIMBUS_AGB_GAME_EXPORT __attribute__((visibility("default")))
#else
#define NIMBUS_AGB_GAME_EXPORT
#endif
NIMBUS_AGB_GAME_EXPORT const NimbusAgbProgram* nimbus_agb_game_program(void);
#ifdef __cplusplus
}
#endif
