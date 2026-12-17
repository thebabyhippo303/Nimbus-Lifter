// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// Nimbus 1.8 (ORCH "VU1 AOT"): contract between the PS2 host and the VU1 programs compiled ahead of time into the lifted core.
// tools/ps2recomp/vu1aot.py turns the VU1 micro programs the game uploads (NIMBUS_PS2_VU1_AOT_DUMP captures) into C against
// runtime/nimbus-ps2-hle/src/ps2_vu1_model.h: every pair is the host's own pre-decoded handler with its fields constant-folded, and
// every pair still compares its 64-bit word against micro memory (the fast path's hook-free tag check), so a program the game has
// overwritten hands control back to the host's fast path at that exact pair with the loop state (return 2 + bail). Bit-exact by
// construction (same bodies, same determinism flags): NIMBUS_PS2_VU1_VERIFY=1 shadows every run against the interpreter.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

enum { NIMBUS_PS2_VU1_AOT_ABI = 1 };

/* loop state handed back to the host's fast path: continue at pc with the pending branch / E bit of the interpreter loop */
typedef struct NimbusPs2Vu1AotBail { uint32_t pc, branch_tgt; uint8_t branch_pending, ebit_pending, pad[2]; } NimbusPs2Vu1AotBail;

/* run(m, v, pc, bail): m = the host's Ps2Machine, v = its Vu1 (the run bookkeeping - runs++, vf0 reset - is done by the caller).
 * returns 0 program finished (vu1_finish done), 1 returned early (a trap was raised, exactly as the fast path returns),
 *         2 continue in the host's fast path from *bail (nothing of that pair was executed), 3 no compiled program at pc. */
typedef int (*NimbusPs2Vu1AotRun)(void* m, void* v, uint32_t pc, NimbusPs2Vu1AotBail* bail);

typedef struct NimbusPs2Vu1AotTable {
  uint32_t abi, program_count, pair_count, reserved;
  const char* model_id;            /* NIMBUS_PS2_VU1_MODEL_ID the programs were compiled against (sha256-16 of ps2_vu1_model.h) */
  const char* generator;           /* "vu1aot.py <version> <input sha>" */
  NimbusPs2Vu1AotRun run;
  uint32_t (*selfcheck)(void);     /* re-decodes every compiled pair with the model's fdecode(); returns the mismatch count (0 = ok) */
} NimbusPs2Vu1AotTable;

#if defined(_WIN32) && defined(NIMBUS_PS2_GAME_MODULE)
#define NIMBUS_PS2_VU1_AOT_EXPORT __declspec(dllexport)
#elif defined(__GNUC__)
#define NIMBUS_PS2_VU1_AOT_EXPORT __attribute__((visibility("default")))
#else
#define NIMBUS_PS2_VU1_AOT_EXPORT
#endif
NIMBUS_PS2_VU1_AOT_EXPORT const NimbusPs2Vu1AotTable* nimbus_ps2_vu1_aot(void);

#ifdef __cplusplus
}
#endif
