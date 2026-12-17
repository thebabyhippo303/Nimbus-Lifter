// Copyright (c) 2026 The Nimbus Project. All rights reserved.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum NimbusAgbBiosResult {
  NIMBUS_AGB_BIOS_OK, NIMBUS_AGB_BIOS_UNIMPLEMENTED,
  NIMBUS_AGB_BIOS_MEMORY_FAULT, NIMBUS_AGB_BIOS_BAD_ARGUMENT,
  NIMBUS_AGB_BIOS_DIVIDE_BY_ZERO
} NimbusAgbBiosResult;
// Shared-host memory boundary. Width is 1, 2 or 4, values are little-endian.
// Callbacks return 1 on success. They own memory mapping and device side effects.
// The native BIOS service never executes guest instructions or accesses a ROM directly.
typedef struct NimbusAgbBiosBus {
  void* user;
  int (*read)(void*, uint32_t address, unsigned width, uint32_t* value);
  int (*write)(void*, uint32_t address, unsigned width, uint32_t value);
} NimbusAgbBiosBus;
typedef struct NimbusAgbBiosContract {
  uint32_t result_register_mask; /* documented outputs; compare these */
  uint32_t undefined_scratch_mask; /* r0/r1/r3 not documented as outputs */
  uint8_t memory_output, native_implemented;
  uint8_t timing_qualified, undocumented_clobbers_qualified;
} NimbusAgbBiosContract;
NimbusAgbBiosContract nimbus_agb_bios_contract(unsigned service);
// Implements documented result/data semantics. Guest timing and undocumented
// clobbers are not qualified yet: do not wire into a release SWI dispatcher until
// reference comparisons and shared-host scheduling are complete.
NimbusAgbBiosResult nimbus_agb_bios_call(unsigned service, uint32_t registers[16],
                                      const NimbusAgbBiosBus* bus);
#ifdef __cplusplus
}
#endif
