// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* cpu/cpu.h - the older names of the Nimbus CPU runtime interface.
 *
 * For trees generated before the Nimbus rename, and for the emitter until it spells the new names. It includes
 * nimbus_cpu.h and maps every older spelling onto it (the rule: CPUState -> NimbusCPU, ppc_* -> nimbus_ppc_*,
 * PPC_* -> NIMBUS_PPC_*, PPC<Type> -> NimbusPPC<Type>, cpu_* -> nimbus_cpu_*, mem_* -> nimbus_mem_*, GC_ and WII_
 * constants -> NIMBUS_GC_ / NIMBUS_WII_; map: ~/nimbus/notes/nimbus-cpu-rename-map.json). New code includes
 * nimbus_cpu.h, and this file goes away once nothing includes it.
 */
#ifndef NIMBUS_CPU_LEGACY_NAMES_H
#define NIMBUS_CPU_LEGACY_NAMES_H
/* keeps a stray copy of the pre-Nimbus CPU header out of the same translation unit */
#define DOLRECOMP_CPU_H 1

#include "../nimbus_cpu.h"
#include "nimbus_types.h"

/* ---- state and hook types ---- */
#define CPUState NimbusCPU
#define PPCExternalRead NimbusPPCExternalRead
#define PPCExternalWrite NimbusPPCExternalWrite
#define PPCExternalRead32 NimbusPPCExternalRead32
#define PPCExternalWrite32 NimbusPPCExternalWrite32
#define PPCExternalPointer NimbusPPCExternalPointer
#define PPCInstructionFallback NimbusPPCInstructionFallback
#define PPCHostCall NimbusPPCHostCall
#define PPCSPRRead NimbusPPCSPRRead
#define PPCSPRWrite NimbusPPCSPRWrite
#define PPCCacheControl NimbusPPCCacheControl
#define PPCMemWriteJournal NimbusPPCMemWriteJournal
#define g_mem_write_journal nimbus_ppc_mem_write_journal
#define g_mem_write_journal_user nimbus_ppc_mem_write_journal_user

/* ---- constants ---- */
#define GC_MAIN_RAM_SIZE NIMBUS_GC_MAIN_RAM_SIZE
#define GC_RAM_BASE NIMBUS_GC_RAM_BASE
#define GC_RAM_UNCACHED NIMBUS_GC_RAM_UNCACHED
#define WII_MEM2_SIZE NIMBUS_WII_MEM2_SIZE
#define WII_MEM2_BASE NIMBUS_WII_MEM2_BASE
#define WII_MEM2_UNCACHED NIMBUS_WII_MEM2_UNCACHED
#define PPC_EXC_PROGRAM NIMBUS_PPC_EXC_PROGRAM
#define PPC_EXC_DSI NIMBUS_PPC_EXC_DSI
#define PPC_EXC_ALIGNMENT NIMBUS_PPC_EXC_ALIGNMENT
#define PPC_EXC_SYSTEM_CALL NIMBUS_PPC_EXC_SYSTEM_CALL
#define PPC_EXC_MACHINE_CHECK NIMBUS_PPC_EXC_MACHINE_CHECK
#define PPC_EXC_FP_UNAVAILABLE NIMBUS_PPC_EXC_FP_UNAVAILABLE
#define PPC_PROGRAM_FP NIMBUS_PPC_PROGRAM_FP
#define PPC_PROGRAM_ILLEGAL NIMBUS_PPC_PROGRAM_ILLEGAL
#define PPC_PROGRAM_PRIV NIMBUS_PPC_PROGRAM_PRIV
#define PPC_PROGRAM_TRAP NIMBUS_PPC_PROGRAM_TRAP
#define PPC_DSI_EAR_DISABLED NIMBUS_PPC_DSI_EAR_DISABLED
#define PPC_VECTOR_MACHINE_CHECK NIMBUS_PPC_VECTOR_MACHINE_CHECK
#define PPC_VECTOR_DSI NIMBUS_PPC_VECTOR_DSI
#define PPC_VECTOR_ALIGNMENT NIMBUS_PPC_VECTOR_ALIGNMENT
#define PPC_VECTOR_PROGRAM NIMBUS_PPC_VECTOR_PROGRAM
#define PPC_VECTOR_FP_UNAVAILABLE NIMBUS_PPC_VECTOR_FP_UNAVAILABLE
#define PPC_VECTOR_SYSTEM_CALL NIMBUS_PPC_VECTOR_SYSTEM_CALL
#define PPC_HID2_LSQE NIMBUS_PPC_HID2_LSQE
#define PPC_HID2_PSE NIMBUS_PPC_HID2_PSE
#define PPC_HID2_LCE NIMBUS_PPC_HID2_LCE
#define PPC_HID2_DCHERR NIMBUS_PPC_HID2_DCHERR
#define PPC_HID2_DCHEE NIMBUS_PPC_HID2_DCHEE
#define PPC_GEKKO_PVR NIMBUS_PPC_GEKKO_PVR
#define PPC_HOST_CALL_NATIVE_REGION_QUERY NIMBUS_PPC_HOST_CALL_NATIVE_REGION_QUERY
#define PPC_NATIVE_REGION_QUERY_PENDING NIMBUS_PPC_NATIVE_REGION_QUERY_PENDING
#define PPC_NATIVE_REGION_QUERY_HANDLED NIMBUS_PPC_NATIVE_REGION_QUERY_HANDLED
#define PPC_CACHE_DCBST NIMBUS_PPC_CACHE_DCBST
#define PPC_CACHE_DCBF NIMBUS_PPC_CACHE_DCBF
#define PPC_CACHE_DCBI NIMBUS_PPC_CACHE_DCBI
#define PPC_CACHE_ICBI NIMBUS_PPC_CACHE_ICBI
#define PPC_HAVE_MEM_WRITE_COUNTER NIMBUS_PPC_HAVE_MEM_WRITE_COUNTER
#define PPC_F64_FINITE_ NIMBUS_PPC_F64_FINITE_
#define PPC_LIKELY NIMBUS_LIKELY
#define PPC_UNLIKELY NIMBUS_UNLIKELY
#define PPC_ALWAYS_INLINE NIMBUS_INLINE
#define PPC_BSWAP16(v) __builtin_bswap16(v)
#define PPC_BSWAP32(v) __builtin_bswap32(v)
#define PPC_BSWAP64(v) __builtin_bswap64(v)
#define PPC_BE16 NIMBUS_BE16
#define PPC_BE32 NIMBUS_BE32
#define PPC_BE64 NIMBUS_BE64

/* ---- lifetime and observers ---- */
#define cpu_init nimbus_cpu_init
#define cpu_alloc_mem2 nimbus_cpu_alloc_mem2
#define cpu_free nimbus_cpu_free
#define cpu_reset nimbus_cpu_reset
#define ppc_set_mem_write_journal nimbus_ppc_set_mem_write_journal
#define ppc_set_mem_write_counter nimbus_ppc_set_mem_write_counter

/* ---- guest memory ---- */
#define ppc_mem_read64_slow nimbus_ppc_mem_read64_slow
#define ppc_mem_read32_slow nimbus_ppc_mem_read32_slow
#define ppc_mem_read16_slow nimbus_ppc_mem_read16_slow
#define ppc_mem_read8_slow nimbus_ppc_mem_read8_slow
#define ppc_mem_write64_slow nimbus_ppc_mem_write64_slow
#define ppc_mem_write32_slow nimbus_ppc_mem_write32_slow
#define ppc_mem_write16_slow nimbus_ppc_mem_write16_slow
#define ppc_mem_write8_slow nimbus_ppc_mem_write8_slow
#define ppc_ram_offset nimbus_ppc_ram_offset
#define ppc_store_clears_reservation nimbus_ppc_store_clears_reservation
#define mem_read64 nimbus_mem_read64
#define mem_read32 nimbus_mem_read32
#define mem_read16 nimbus_mem_read16
#define mem_read8 nimbus_mem_read8
#define mem_write64 nimbus_mem_write64
#define mem_write32 nimbus_mem_write32
#define mem_write16 nimbus_mem_write16
#define mem_write8 nimbus_mem_write8
#define mem_write64_nogp nimbus_mem_write64_nogp
#define mem_write32_nogp nimbus_mem_write32_nogp
#define mem_write16_nogp nimbus_mem_write16_nogp
#define mem_write8_nogp nimbus_mem_write8_nogp
#define mem_read64_io nimbus_mem_read64_io
#define mem_read32_io nimbus_mem_read32_io
#define mem_read16_io nimbus_mem_read16_io
#define mem_read8_io nimbus_mem_read8_io
#define mem_write64_io nimbus_mem_write64_io
#define mem_write32_io nimbus_mem_write32_io
#define mem_write16_io nimbus_mem_write16_io
#define mem_write8_io nimbus_mem_write8_io

/* ---- floating point ---- */
#define ppc_approx_reciprocal nimbus_ppc_approx_reciprocal
#define ppc_approx_rsqrt nimbus_ppc_approx_rsqrt
#define ppc_fres nimbus_ppc_fres
#define ppc_frsqrte nimbus_ppc_frsqrte
#define ppc_ps_res nimbus_ppc_ps_res
#define ppc_ps_rsqrte nimbus_ppc_ps_rsqrte
#define ppc_fma_slow nimbus_ppc_fma_slow
#define ppc_fctiw nimbus_ppc_fctiw
#define ppc_fcmp_slow nimbus_ppc_fcmp_slow
#define ppc_fadds_slow nimbus_ppc_fadds_slow
#define ppc_fsubs_slow nimbus_ppc_fsubs_slow
#define ppc_fmuls_slow nimbus_ppc_fmuls_slow
#define ppc_fdivs nimbus_ppc_fdivs
#define ppc_fadd nimbus_ppc_fadd
#define ppc_fsub nimbus_ppc_fsub
#define ppc_fmul nimbus_ppc_fmul
#define ppc_fdiv nimbus_ppc_fdiv
#define ppc_frsp nimbus_ppc_frsp
#define ppc_ps_add_op nimbus_ppc_ps_add_op
#define ppc_ps_sub_op nimbus_ppc_ps_sub_op
#define ppc_ps_mul_op nimbus_ppc_ps_mul_op
#define ppc_ps_div_op nimbus_ppc_ps_div_op
#define ppc_ps_madd_op nimbus_ppc_ps_madd_op
#define ppc_ps_madds0 nimbus_ppc_ps_madds0
#define ppc_ps_madds1 nimbus_ppc_ps_madds1
#define ppc_ps_sum0 nimbus_ppc_ps_sum0
#define ppc_ps_sum1 nimbus_ppc_ps_sum1
#define ppc_ps_muls0 nimbus_ppc_ps_muls0
#define ppc_ps_muls1 nimbus_ppc_ps_muls1
#define ppc_ps_res_op nimbus_ppc_ps_res_op
#define ppc_ps_rsqrte_op nimbus_ppc_ps_rsqrte_op
#define ppc_fpscr_updated nimbus_ppc_fpscr_updated
#define ppc_fpscr_control_updated nimbus_ppc_fpscr_control_updated
#define ppc_mtfsb0_op nimbus_ppc_mtfsb0_op
#define ppc_mtfsb1_op nimbus_ppc_mtfsb1_op
#define ppc_set_fp_status_exact nimbus_ppc_set_fp_status_exact
#define ppc_f64_bits_ nimbus_ppc_f64_bits_
#define ppc_f64_value_ nimbus_ppc_f64_value_
#define ppc_classify_f32_ nimbus_ppc_classify_f32_
#define ppc_classify_f64_ nimbus_ppc_classify_f64_
#define ppc_single_result_ nimbus_ppc_single_result_
#define ppc_fadds_fast_ nimbus_ppc_fadds_fast_
#define ppc_fsubs_fast_ nimbus_ppc_fsubs_fast_
#define ppc_fmuls_fast_ nimbus_ppc_fmuls_fast_
#define ppc_fcmp_fast_ nimbus_ppc_fcmp_fast_
#define ppc_fma_fast_ nimbus_ppc_fma_fast_
#define ppc_fadds_ool nimbus_ppc_fadds_ool
#define ppc_fsubs_ool nimbus_ppc_fsubs_ool
#define ppc_fmuls_ool nimbus_ppc_fmuls_ool
#define ppc_fcmp_ool nimbus_ppc_fcmp_ool
#define ppc_fma_ool nimbus_ppc_fma_ool
#define ppc_fadds nimbus_ppc_fadds
#define ppc_fsubs nimbus_ppc_fsubs
#define ppc_fmuls nimbus_ppc_fmuls
#define ppc_fcmp nimbus_ppc_fcmp
#define ppc_fma nimbus_ppc_fma
#define ppc_fp_available_inline nimbus_ppc_fp_available_inline

/* ---- integer, system, storage ---- */
#define ppc_stwcx_op nimbus_ppc_stwcx_op
#define ppc_add_overflowed nimbus_ppc_add_overflowed
#define ppc_trap_condition nimbus_ppc_trap_condition
#define ppc_set_xer_ov nimbus_ppc_set_xer_ov
#define ppc_take_exception nimbus_ppc_take_exception
#define ppc_program_exception nimbus_ppc_program_exception
#define ppc_system_call_exception nimbus_ppc_system_call_exception
#define ppc_dsi_exception nimbus_ppc_dsi_exception
#define ppc_alignment_exception nimbus_ppc_alignment_exception
#define ppc_fp_available nimbus_ppc_fp_available
#define ppc_fallback_instruction nimbus_ppc_fallback_instruction
#define ppc_host_call nimbus_ppc_host_call
#define ppc_native_region_available nimbus_ppc_native_region_available
#define ppc_mftb nimbus_ppc_mftb
#define ppc_mfspr nimbus_ppc_mfspr
#define ppc_mtspr nimbus_ppc_mtspr
#define ppc_rfi nimbus_ppc_rfi
#define ppc_dcbz_l nimbus_ppc_dcbz_l
#define ppc_psq_load nimbus_ppc_psq_load
#define ppc_psq_store nimbus_ppc_psq_store
#define ppc_psq_load_inline nimbus_ppc_psq_load_inline
#define ppc_psq_store_inline nimbus_ppc_psq_store_inline
#define ppc_eciwx nimbus_ppc_eciwx
#define ppc_ecowx nimbus_ppc_ecowx
#define ppc_tlbie nimbus_ppc_tlbie
#define ppc_lswx nimbus_ppc_lswx
#define ppc_cache_control nimbus_ppc_cache_control
#define ppc_memory_fence nimbus_ppc_memory_fence

/* ---- SAGAS_* spellings from before the Nimbus names ---- */
#define SAGAS_FIXED_RAM_BASE NIMBUS_FIXED_RAM_BASE
#define SAGAS_FIXED_RAM_SIZE NIMBUS_FIXED_RAM_SIZE
#define SAGAS_FIXED_RAM NIMBUS_FIXED_RAM
#define SAGAS_GP_CAP NIMBUS_GP_CAP
#define SAGAS_GP_TRY NIMBUS_GP_TRY
#define SAGAS_VMEM_OFF NIMBUS_VMEM_OFF
#define SAGAS_IS_IO NIMBUS_IS_IO
#define SAGAS_BE8 NIMBUS_BE8
#ifdef NIMBUS_FM_BASE
#define SAGAS_FM_BASE NIMBUS_FM_BASE
#define SAGAS_FM NIMBUS_FM
#define SAGAS_FM_EXTABLE NIMBUS_FM_EXTABLE
#define SAGAS_FM_LOAD NIMBUS_FM_LOAD
#define SAGAS_FM_STORE NIMBUS_FM_STORE
#define SAGAS_MMIO_CONST NIMBUS_MMIO_CONST
#define SAGAS_GP_CONST NIMBUS_GP_CONST
#elif !defined(SAGAS_NO_FASTMEM)
#define SAGAS_NO_FASTMEM 1
#endif
#if !defined(NIMBUS_NO_PSQ_INLINE) && !defined(SAGAS_NO_PSQ_INLINE)
#define sagas_pow2 nimbus_pow2
#define sagas_gqr_scale nimbus_gqr_scale
#define sagas_psq_size nimbus_psq_size
#define sagas_psq_f32 nimbus_psq_f32
#define sagas_psq_load_value nimbus_psq_load_value
#define sagas_psq_quantize nimbus_psq_saturate
#define sagas_psq_store_value nimbus_psq_store_value
#define SAGAS_PSQ_OK NIMBUS_PSQ_OK
#endif

#endif /* NIMBUS_CPU_LEGACY_NAMES_H */
