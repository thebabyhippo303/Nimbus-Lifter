// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// Export of the native core module: linked together with the generated program objects into libnimbus-agb-core-<GAME>.so.
#define NIMBUS_AGB_GAME_MODULE 1
#include "nimbus_agb_native_module.h"
#ifndef NIMBUS_AGB_CORE_VERSION
#define NIMBUS_AGB_CORE_VERSION "agb-native-r1"
#endif
#ifndef NIMBUS_AGB_CORE_GAME
#define NIMBUS_AGB_CORE_GAME "AZJE70"
#endif
static const NimbusAgbNativeModule module = {NIMBUS_AGB_NATIVE_MODULE_ABI, sizeof(NimbusAgbNativeModule), NIMBUS_AGB_CORE_GAME, NIMBUS_AGB_CORE_VERSION, NIMBUS_AGB_CORE_GAME "-" NIMBUS_AGB_CORE_VERSION, nimbus_agb_game_program};
const NimbusAgbNativeModule* nimbus_agb_get_module(void) { return &module; }
