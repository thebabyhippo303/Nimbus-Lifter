// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* cg_ps.h (kit/chain/cg/psfast.py): quantized loads and stores on values: nimbus_ppc_psq_load_inline and _store_inline with the guest
   registers in the caller's locals. Same checks, same accesses, same order. 0 = not the fast path, nothing done: the caller runs
   nimbus_ppc_psq_load or _store, which raises what must be raised. */
#ifndef CG_PS_H
#define CG_PS_H
/* the unit is on and GQR index i holds a float load / store type: what a region tests once. GQRs and HID2 only change through a barrier */
static inline __attribute__((always_inline)) int cgps_float_load(CPUState* cpu, u8 i, bool indexed) {
    return NIMBUS_PSQ_LOAD_TYPE(cpu->gqr[i & 7u]) == 0 && (cpu->hid2 & NIMBUS_PPC_HID2_PSE) && (indexed || (cpu->hid2 & NIMBUS_PPC_HID2_LSQE));
}
static inline __attribute__((always_inline)) int cgps_float_store(CPUState* cpu, u8 i, bool indexed) {
    return NIMBUS_PSQ_STORE_TYPE(cpu->gqr[i & 7u]) == 0 && (cpu->hid2 & NIMBUS_PPC_HID2_PSE) && (indexed || (cpu->hid2 & NIMBUS_PPC_HID2_LSQE));
}
/* the element paths of nimbus_psq_load_value and _store_value for type 0, for a word-aligned ea */
#define CGPS_LOADF(cpu, ea) nimbus_psq_f32(nimbus_mem_read32((cpu), (ea)))
#define CGPS_STOREF(cpu, ea, v) nimbus_mem_write32((cpu), (ea), nimbus_psq_store_f32(v))
static inline __attribute__((always_inline)) int cgps_load(CPUState* cpu, u32 ea, bool w, u8 gqr_index, bool indexed, f64* lane0, f64* lane1) {
    const u32 gqr = cpu->gqr[gqr_index & 7u], type = NIMBUS_PSQ_LOAD_TYPE(gqr);
    const u32 ea1 = ea + nimbus_psq_size(type);
    if (NIMBUS_UNLIKELY(!(nimbus_psq_element_fast(cpu, type, ea, indexed) && (w || nimbus_psq_element_fast(cpu, type, ea1, indexed))))) return 0;
    const s32 scale = NIMBUS_PSQ_LOAD_SCALE(gqr);
    *lane0 = nimbus_psq_load_value(cpu, ea, type, scale);
    *lane1 = w ? 1.0 : nimbus_psq_load_value(cpu, ea1, type, scale);
    return 1;
}
static inline __attribute__((always_inline)) int cgps_store(CPUState* cpu, u32 ea, bool w, u8 gqr_index, bool indexed, f64 lane0, f64 lane1) {
    const u32 gqr = cpu->gqr[gqr_index & 7u], type = NIMBUS_PSQ_STORE_TYPE(gqr);
    const u32 ea1 = ea + nimbus_psq_size(type);
    if (NIMBUS_UNLIKELY(!(nimbus_psq_element_fast(cpu, type, ea, indexed) && (w || nimbus_psq_element_fast(cpu, type, ea1, indexed))))) return 0;
    const s32 scale = NIMBUS_PSQ_STORE_SCALE(gqr);
    nimbus_psq_store_value(cpu, ea, type, scale, lane0);
    if (!w) nimbus_psq_store_value(cpu, ea1, type, scale, lane1);
    return 1;
}
#endif
