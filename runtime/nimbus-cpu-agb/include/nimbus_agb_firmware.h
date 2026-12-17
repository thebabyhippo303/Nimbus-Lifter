// Copyright (c) 2026 The Nimbus Project. All rights reserved.
#pragma once
#include "nimbus_agb_cpu.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Pointer-free continuation bookkeeping. Serialize explicitly in snapshots.
 * Tokens are host-reserved aligned addresses excluded from game dispatch ranges.
 * Nested guest IRQ handlers must preserve SPSR_irq themselves, as on hardware. */
enum { NIMBUS_AGB_IRQ_NESTING_LIMIT=16 };
typedef struct NimbusAgbIrqContinuation { uint32_t token, frame; } NimbusAgbIrqContinuation;
typedef struct NimbusAgbSwiContinuation { uint32_t token, svc_frame, user_frame; } NimbusAgbSwiContinuation;
typedef struct NimbusAgbFirmware {
 NimbusAgbIrqContinuation irq[NIMBUS_AGB_IRQ_NESTING_LIMIT];
 unsigned irq_depth;
 NimbusAgbSwiContinuation swi[NIMBUS_AGB_IRQ_NESTING_LIMIT];
 unsigned swi_depth;
} NimbusAgbFirmware;
/* Explicit post-firmware register setup. Device reset and RAM initialization are
 * host responsibilities; this helper consumes no fabricated cycle counts. */
void nimbus_agb_firmware_boot(NimbusAgbFirmware*, NimbusAgbCpu*, uint32_t entry);
/* Hardware exception entry is separate: host must first call
 * cpu_exception(IRQ,0x18,architectural_next_pc+4). These C services reproduce
 * the guest stack/call convention without fetching or interpreting BIOS code.
 * Bus effects are timed by host. Internal firmware timing remains unqualified. */
NimbusAgbExit nimbus_agb_firmware_irq_begin(NimbusAgbFirmware*, NimbusAgbCpu*,
 const NimbusAgbCpuHost*, uint32_t host_reserved_return_token);
int nimbus_agb_firmware_is_irq_return(const NimbusAgbFirmware*, const NimbusAgbCpu*);
NimbusAgbExit nimbus_agb_firmware_irq_return(NimbusAgbFirmware*, NimbusAgbCpu*,
 const NimbusAgbCpuHost*);
/* Called by the host SWI callback after generated dispatch advanced r15 to
 * the return PC. begin performs hardware SVC entry, SVC/SYS stack protocol,
 * and enters SYS mode at the host token for native service execution. return restores caller
 * CPSR, r2/r11/r12, user LR and stack pointers, leaving service results intact.
 * The host token represents the native service continuation, not guest BIOS.
 * Timing, service scratch clobbers and IRQ-during-service remain gated. */
NimbusAgbExit nimbus_agb_firmware_swi_begin(NimbusAgbFirmware*, NimbusAgbCpu*,
 const NimbusAgbCpuHost*, uint32_t host_reserved_service_token);
NimbusAgbExit nimbus_agb_firmware_swi_return(NimbusAgbFirmware*, NimbusAgbCpu*,
 const NimbusAgbCpuHost*);
#ifdef __cplusplus
}
#endif
