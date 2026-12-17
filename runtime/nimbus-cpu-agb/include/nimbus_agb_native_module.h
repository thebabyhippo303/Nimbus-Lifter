// Copyright (c) 2026 The Nimbus Project. All rights reserved.
#pragma once
#include "nimbus_agb_program.h"
#ifdef __cplusplus
extern "C" {
#endif
/* The native GBA core module: a shared library exporting nimbus_agb_get_module (the symbol the launcher validates
 * on every GBA core) that describes the statically recompiled game program. ABI 0x100 and up is the native family;
 * the interpreter-era modules used 1 and 2 with a machine vtable, which this module does not provide. */
enum { NIMBUS_AGB_NATIVE_MODULE_ABI=0x100 };
typedef struct NimbusAgbNativeModule {
  uint32_t abi, struct_size;
  const char* game_id;        /* "AZJE70" */
  const char* core_version;   /* e.g. "agb-native-r1"; netplay peers must match */
  const char* compatibility_id;
  const NimbusAgbProgram* (*program)(void);
} NimbusAgbNativeModule;
NIMBUS_AGB_GAME_EXPORT const NimbusAgbNativeModule* nimbus_agb_get_module(void);
#ifdef __cplusplus
}
#endif
