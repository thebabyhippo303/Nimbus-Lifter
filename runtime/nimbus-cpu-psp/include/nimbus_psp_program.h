// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// ADR-1 v1 (supersedes DRAFT v0; every v0 field keeps its position, new fields are appended, so positional initialisers
// written for v0 stay valid). The recompiled PSP game core exports nimbus_psp_get_module(); the host supplies the machine.
// Mirrors NimbusAgbNativeModule / NimbusAgbProgram: qualification flags stay 0 until evidence exists and are never flipped
// to pass a gate. Overlays (one swappable code region, 11 images for ULUS10537) are described by NimbusPspLiftInfo in
// nimbus_psp_lift.h (lifter lane) and ADR-4.
#pragma once
#include "nimbus_psp_ctx.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { NIMBUS_PSP_NATIVE_MODULE_ABI = 0x101, NIMBUS_PSP_PROGRAM_ABI = 2 };
enum { NIMBUS_PSP_QUAL_ARCHITECTURE = 1, NIMBUS_PSP_QUAL_TIMING = 2, NIMBUS_PSP_QUAL_DISCOVERY = 4, NIMBUS_PSP_QUAL_HLE = 8,
       NIMBUS_PSP_QUAL_OVERLAYS = 16, NIMBUS_PSP_QUAL_RELEASE = 31 };
typedef struct NimbusPspCodeRange { uint32_t begin, length; } NimbusPspCodeRange;

/* Entry kinds (optional third field; 0 = unspecified, as emitted by v0 tables). */
enum {
  NIMBUS_PSP_ENTRY_FUNCTION = 1u,              /* function start (call/jalr target, export, thread entry) */
  NIMBUS_PSP_ENTRY_AFTER_CALL = 2u,            /* return target of jal/jalr/HLE */
  NIMBUS_PSP_ENTRY_BUDGET = 4u,                /* loop-header budget point (preemption point) */
  NIMBUS_PSP_ENTRY_JUMP_TABLE = 8u,            /* recovered jump-table case */
  NIMBUS_PSP_ENTRY_CALLBACK = 16u              /* registered as callback / thread / interrupt handler */
};
typedef struct NimbusPspEntry {                /* every address a thread can be (re)started at */
  uint32_t guest_addr;
  void (*fn)(NimbusPspCtx*);
  uint32_t kind;                               /* NIMBUS_PSP_ENTRY_* bit set (v1; 0 in v0 tables) */
} NimbusPspEntry;

/* Imports: one row per stub. Host binds by nid at load; a missing implementation refuses the core by module+name. */
typedef struct NimbusPspImport {
  uint32_t stub_addr, nid;
  const char* module;                          /* "ThreadManForUser" */
  const char* name;                            /* "sceKernelCreateThread", or "UNKNOWN" for unresolved NIDs */
  uint32_t call_sites;                         /* static count from discovery (diagnostics) */
} NimbusPspImport;
/* Exports of the executable (module_start, module_stop, module_info, ... and unnamed NIDs). */
typedef struct NimbusPspExport { uint32_t nid, guest_addr, is_function; const char* name; } NimbusPspExport;

typedef struct NimbusPspProgram {
  /* ---- v0 fields, unchanged order ---- */
  uint32_t abi_version, struct_size, qualification_flags;
  const char* game_id;                         /* "ULUS10537" */
  const char* image_sha256;                    /* sha256 (hex) of the decrypted executable the core was built from */
  const NimbusPspCodeRange* code_ranges; uint32_t code_range_count;
  const NimbusPspEntry* entries; uint32_t entry_count;        /* main executable; sorted: binary search = indirect dispatch */
  uint32_t instruction_count, trap_count;      /* explicit trap candidates (not proven unreachable) are counted, never hidden */
  uint32_t ctx_abi_version, ctx_size;          /* NIMBUS_PSP_CTX_ABI, sizeof(NimbusPspCtx) the core was compiled with */
  /* ---- v1 additions (zero when a v0-style initialiser stops early; the host then refuses QUAL_HLE) ---- */
  const NimbusPspImport* imports; uint32_t import_count;      /* sorted by stub_addr */
  const NimbusPspExport* exports; uint32_t export_count;
  const char* module_name;                     /* "DBTVS" */
  uint32_t entry_point, gp, module_info_addr;  /* 0x08804040, 0x08af7bf0, 0x08a66b70 */
  uint32_t hle_abi_version;                    /* NIMBUS_PSP_HLE_ABI the core was compiled against */
  uint32_t cost_model_version;                 /* virtual-time cost table the emitter used for budgets (ADR-4) */
} NimbusPspProgram;

typedef struct NimbusPspNativeModule {
  uint32_t abi, struct_size;
  const char* game_id;
  const char* core_version;                    /* e.g. "psp-native-r1"; netplay peers must match */
  const char* compatibility_id;                /* "ULUS10537-psp-native-r1" */
  const NimbusPspProgram* (*program)(void);
} NimbusPspNativeModule;
#if defined(_WIN32) && defined(NIMBUS_PSP_GAME_MODULE)
#define NIMBUS_PSP_GAME_EXPORT __declspec(dllexport)
#elif defined(__GNUC__)
#define NIMBUS_PSP_GAME_EXPORT __attribute__((visibility("default")))
#else
#define NIMBUS_PSP_GAME_EXPORT
#endif
NIMBUS_PSP_GAME_EXPORT const NimbusPspNativeModule* nimbus_psp_get_module(void);
#ifdef __cplusplus
}
#endif
