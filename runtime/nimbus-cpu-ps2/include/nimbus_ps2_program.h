// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// ADR-PS2-1 v1 (Draft v0 candidate). Program/Module ABI for statically recompiled PlayStation 2 cores.
#pragma once
#include "nimbus_ps2_ctx.h"
#ifdef __cplusplus
extern "C" {
#endif

enum { NIMBUS_PS2_NATIVE_MODULE_ABI = 0x201, NIMBUS_PS2_PROGRAM_ABI = 1 };
enum {
  NIMBUS_PS2_QUAL_ARCHITECTURE = 1,
  NIMBUS_PS2_QUAL_TIMING = 2,
  NIMBUS_PS2_QUAL_DISCOVERY = 4,
  NIMBUS_PS2_QUAL_HLE = 8,
  NIMBUS_PS2_QUAL_OVERLAYS = 16,
  NIMBUS_PS2_QUAL_VU1 = 32,
  NIMBUS_PS2_QUAL_RELEASE = 63
};

typedef struct NimbusPs2CodeRange { uint32_t begin, length; } NimbusPs2CodeRange;

enum {
  NIMBUS_PS2_ENTRY_FUNCTION = 1u,
  NIMBUS_PS2_ENTRY_AFTER_CALL = 2u,
  NIMBUS_PS2_ENTRY_BUDGET = 4u,
  NIMBUS_PS2_ENTRY_JUMP_TABLE = 8u,
  NIMBUS_PS2_ENTRY_CALLBACK = 16u
};

typedef struct NimbusPs2Entry {
  uint32_t guest_addr;
  void (*fn)(NimbusPs2Ctx*);
  uint32_t kind;
} NimbusPs2Entry;

/* Static VU1 Microprogram compiled AOT to C (e.g. BT3's 9 VU1 microprograms in .vutext). */
typedef struct NimbusPs2Vu1Program {
  uint32_t id;
  const char* name;                              /* "vu1_prog0" */
  uint32_t elf_addr;                             /* address in .vutext, e.g. 0x002BF6B0 */
  uint32_t vu_start_addr;                        /* MPG load address in VU1 micro mem */
  uint32_t insn_count;
  uint64_t fnv1a64;                              /* 64-bit hash over the MPG microcode bytes */
  void (*mscal)(struct NimbusPs2Machine*, uint32_t start_pc); /* MSCAL / MSCALF entry */
  void (*mscnt)(struct NimbusPs2Machine*);                    /* MSCNT continuation entry */
} NimbusPs2Vu1Program;

/* Code overlay (2.1, first user SLUS21678 BIN/DBZP.BIN; the PS2 form of the PSP port's NimbusPspOverlay, ADR-4 of ULUS10537): a raw
 * image the game itself loads at a fixed address. Lifted in the same run as the main program, with its own entry table. The
 * dispatcher uses this table only while the bytes of [code_begin, code_begin + code_length) in guest RAM hash to code_fnv1a64
 * (code only: an overlay keeps writable data inside its image). */
typedef struct NimbusPs2Overlay {
  const char* name;                              /* file name on the disc, "DBZP.BIN" */
  const char* image_sha256;                      /* sha256 (hex) of the whole file (provenance) */
  uint32_t base, file_size;                      /* load address and file bytes */
  uint32_t code_begin, code_length;              /* the guarded code range */
  uint64_t code_fnv1a64;                         /* byte-wise FNV-1a 64 over the code range */
  const NimbusPs2Entry* entries; uint32_t entry_count;   /* sorted by guest_addr */
} NimbusPs2Overlay;

typedef struct NimbusPs2Program {
  uint32_t abi_version, struct_size, qualification_flags;
  const char* game_id;                           /* "SLUS21678" */
  const char* image_sha256;                      /* sha256 (hex) of main ELF (SLUS_216.78) */
  const NimbusPs2CodeRange* code_ranges; uint32_t code_range_count;
  const NimbusPs2Entry* entries; uint32_t entry_count;
  const NimbusPs2Vu1Program* vu1_programs; uint32_t vu1_program_count;
  uint32_t instruction_count, trap_count;
  uint32_t ctx_abi_version, ctx_size;
  uint32_t entry_point, gp, heap_base;           /* BT3: entry 0x00100008, gp 0x00304270 (as captured in play, NATIVE 2026-11-12), heap 0x003BE71C */
  uint32_t hle_abi_version, cost_model_version;
  /* ---- appended in 2.1: present only when struct_size covers them (cores lifted before 2.1 end at cost_model_version) ---- */
  const NimbusPs2Overlay* overlays; uint32_t overlay_count;
} NimbusPs2Program;
#define NIMBUS_PS2_PROGRAM_HAS(p, field) ((p)->struct_size >= offsetof(NimbusPs2Program, field) + sizeof((p)->field))

typedef struct NimbusPs2NativeModule {
  uint32_t abi, struct_size;
  const char* game_id;
  const char* core_version;                      /* "ps2-native-r1" */
  const char* compatibility_id;                  /* "SLUS21678-ps2-native-r1" */
  const NimbusPs2Program* (*program)(void);
} NimbusPs2NativeModule;

#if defined(_WIN32) && defined(NIMBUS_PS2_GAME_MODULE)
#define NIMBUS_PS2_GAME_EXPORT __declspec(dllexport)
#elif defined(__GNUC__)
#define NIMBUS_PS2_GAME_EXPORT __attribute__((visibility("default")))
#else
#define NIMBUS_PS2_GAME_EXPORT
#endif

NIMBUS_PS2_GAME_EXPORT const NimbusPs2NativeModule* nimbus_ps2_get_module(void);

#ifdef __cplusplus
}
#endif
