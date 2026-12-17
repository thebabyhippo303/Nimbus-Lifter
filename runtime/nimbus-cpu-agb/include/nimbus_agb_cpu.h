// Copyright (c) 2026 The Nimbus Project. All rights reserved.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { NIMBUS_AGB_CPU_ABI=1 };
/* Architectural state only: r15 is the address of the next instruction to run.
 * Generated code adds 8 (ARM) or 4 (Thumb) for architectural PC reads.
 * No emulator, decoder, ROM, or device object is part of this interface. */
enum { NIMBUS_AGB_USR=0x10, NIMBUS_AGB_FIQ=0x11, NIMBUS_AGB_IRQ=0x12,
 NIMBUS_AGB_SVC=0x13, NIMBUS_AGB_ABT=0x17, NIMBUS_AGB_UND=0x1b, NIMBUS_AGB_SYS=0x1f };
enum { NIMBUS_AGB_T=0x20, NIMBUS_AGB_F=0x40, NIMBUS_AGB_I=0x80 };
typedef struct NimbusAgbCpu {
 uint32_t r[16], cpsr;
 uint32_t usr[7], fiq[7]; /* banked r8-r14; usr r13/r14 also shared by SYS */
 uint32_t irq[2], svc[2], abt[2], und[2];
 uint32_t spsr_fiq, spsr_irq, spsr_svc, spsr_abt, spsr_und;
 uint64_t cycles;
 uint32_t pipeline[2], fetch_address;
 uint8_t pipeline_valid, halted, fetch_sequential;
} NimbusAgbCpu;
typedef enum NimbusAgbExit {
 NIMBUS_AGB_EXIT_DEADLINE, NIMBUS_AGB_EXIT_EVENT, NIMBUS_AGB_EXIT_HALT,
 NIMBUS_AGB_EXIT_MISSING_TRANSLATION, NIMBUS_AGB_EXIT_BUS_FAULT,
 NIMBUS_AGB_EXIT_CONTINUE /* callback only; dispatch must not return this */
} NimbusAgbExit;
enum { NIMBUS_AGB_ACCESS_FETCH=1, NIMBUS_AGB_ACCESS_SEQUENTIAL=2,
 NIMBUS_AGB_ACCESS_USER=4, NIMBUS_AGB_ACCESS_LOCKED=8,
 NIMBUS_AGB_ACCESS_REFILL=16 /* cold target stream; first beat is nonseq */ };
/* Host callbacks account bus/scheduler time and update cpu->cycles. Return 0 on
 * faults. A host may suspend at an instruction boundary only; a generated block
 * must finish each instruction's bus phases before returning to its dispatcher. */
typedef struct NimbusAgbCpuHost {
 void *user;
 int (*read)(void*, NimbusAgbCpu*, uint32_t, unsigned, unsigned, uint32_t*);
 int (*write)(void*, NimbusAgbCpu*, uint32_t, unsigned, unsigned, uint32_t);
 void (*idle)(void*, NimbusAgbCpu*, unsigned);
 NimbusAgbExit (*swi)(void*, NimbusAgbCpu*, unsigned);
 /* Called after a completed instruction, never between its transfer phases.
  * May shorten/extend the next deadline after timer/DMA/IRQ/IO changes.
  * CONTINUE resumes dispatch; every other value returns immediately to host.
  * May update CPU state for a scheduled exception before returning CONTINUE. */
 NimbusAgbExit (*boundary)(void*, NimbusAgbCpu*, uint64_t* deadline);
 /* Before refilling a branch target: intercept exact active host-reserved
  * native firmware tokens. Ordinary guest targets MUST return CONTINUE.
  * This is not an IRQ/DMA sampling boundary. EVENT suspends without fetching
  * any token bytes, allowing the host to schedule its native continuation. */
 NimbusAgbExit (*control_target)(void*, NimbusAgbCpu*);
} NimbusAgbCpuHost;
typedef NimbusAgbExit (*NimbusAgbDispatch)(NimbusAgbCpu*, const NimbusAgbCpuHost*, uint64_t deadline);
/* Development pipeline primitives. Read aligned code through timed host bus;
 * no instruction decoding. Host DMA steals set fetch_sequential=0. */
int nimbus_agb_cpu_pipeline_refill(NimbusAgbCpu*, const NimbusAgbCpuHost*);
int nimbus_agb_cpu_pipeline_fetch(NimbusAgbCpu*, const NimbusAgbCpuHost*, uint32_t* opcode);
/* Complete the code bus phase after data/internal phases. executing_address
 * and width describe the original instruction, even if it wrote PC/T state.
 * An invalidated pipeline discards this old-stream fetch before target refill. */
int nimbus_agb_cpu_pipeline_advance(NimbusAgbCpu*, const NimbusAgbCpuHost*, uint32_t executing_address, unsigned width);
uint32_t nimbus_agb_cpu_abi_version(void);
uint32_t nimbus_agb_cpu_state_size(void);
uint32_t nimbus_agb_cpu_host_size(void);
void nimbus_agb_cpu_reset(NimbusAgbCpu*);
/* Reject invalid ARMv4 modes without mutating state. */
int nimbus_agb_cpu_set_cpsr(NimbusAgbCpu*, uint32_t);
uint32_t* nimbus_agb_cpu_spsr(NimbusAgbCpu*);
/* Explicit return address avoids ambiguous IRQ vs synchronous PC conventions.
 * vector is 0,4,8,12,16,24,28; target_mode must be an exception mode. */
int nimbus_agb_cpu_exception(NimbusAgbCpu*, unsigned target_mode, uint32_t vector, uint32_t return_address);
int nimbus_agb_cpu_exception_return(NimbusAgbCpu*, uint32_t address);
typedef struct NimbusAgbAluResult { uint32_t value; uint8_t carry, overflow; } NimbusAgbAluResult;
/* ARMv4 barrel shifter; immediate=0 applies register low-byte semantics.
 * kind: 0 LSL, 1 LSR, 2 ASR, 3 ROR. Carry-in/out are bit values. */
NimbusAgbAluResult nimbus_agb_cpu_shift(uint32_t value, unsigned kind,
 unsigned amount, unsigned carry, int immediate);
NimbusAgbAluResult nimbus_agb_cpu_add(uint32_t left, uint32_t right, unsigned carry);
void nimbus_agb_cpu_flags(NimbusAgbCpu*, NimbusAgbAluResult, int arithmetic);
uint32_t nimbus_agb_cpu_user_read(const NimbusAgbCpu*, unsigned reg);
void nimbus_agb_cpu_user_write(NimbusAgbCpu*, unsigned reg, uint32_t value);
int nimbus_agb_cpu_condition(uint32_t cpsr, unsigned condition);
#ifdef __cplusplus
}
#endif
