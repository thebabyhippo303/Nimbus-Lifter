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
/* a float pair at a word-aligned ea. When both words lie in main RAM and the pair forms are on, it is one 64-bit access; a word that
   is a single denormal or a NaN, or an address anywhere else (gather pipe, MMIO, VMEM), takes the two element accesses, in order. */
static inline __attribute__((always_inline)) void cgps_loadf2(CPUState* cpu, u32 ea, f64* lane0, f64* lane1) {
#if defined(NIMBUS_FP_PAIRS) && defined(NIMBUS_NO_FASTMEM)
    const u32 off = nimbus_ppc_ram_offset(ea);
    if (NIMBUS_LIKELY(off <= NIMBUS_FIXED_RAM_SIZE - 8u)) {
        const __m128i swap = _mm_set_epi8(-1, -1, -1, -1, -1, -1, -1, -1, 4, 5, 6, 7, 0, 1, 2, 3);
        const __m128i bits = _mm_shuffle_epi8(_mm_loadl_epi64((const __m128i*)(NIMBUS_FIXED_RAM + off)), swap);
        const __m128i mag = _mm_and_si128(bits, _mm_set1_epi32(0x7FFFFFFF));
        const __m128i den = _mm_and_si128(_mm_cmpgt_epi32(_mm_set1_epi32(0x00800000), mag), _mm_cmpgt_epi32(mag, _mm_setzero_si128()));
        const __m128i odd = _mm_or_si128(den, _mm_cmpgt_epi32(mag, _mm_set1_epi32(0x7F800000)));
        if (NIMBUS_LIKELY(_mm_testz_si128(odd, odd))) {
            const __m128d v = _mm_cvtps_pd(_mm_castsi128_ps(bits));
            *lane0 = _mm_cvtsd_f64(v); *lane1 = _mm_cvtsd_f64(_mm_unpackhi_pd(v, v));
            return;
        }
    }
#endif
    *lane0 = CGPS_LOADF(cpu, ea); *lane1 = CGPS_LOADF(cpu, ea + 4u);
}
static inline __attribute__((always_inline)) void cgps_storef2(CPUState* cpu, u32 ea, f64 lane0, f64 lane1) {
#if defined(NIMBUS_FP_PAIRS) && defined(NIMBUS_NO_FASTMEM)
    const u32 off = nimbus_ppc_ram_offset(ea);
    if (NIMBUS_LIKELY(off <= NIMBUS_FIXED_RAM_SIZE - 8u)) {
        const __m128i swap = _mm_set_epi8(-1, -1, -1, -1, -1, -1, -1, -1, 4, 5, 6, 7, 0, 1, 2, 3);
        const __m128i bits = _mm_castps_si128(_mm_cvtpd_ps(_mm_set_pd(lane1, lane0)));
        const __m128i mag = _mm_and_si128(bits, _mm_set1_epi32(0x7FFFFFFF));
        const __m128i den = _mm_and_si128(_mm_cmpgt_epi32(_mm_set1_epi32(0x00800000), mag), _mm_cmpgt_epi32(mag, _mm_setzero_si128()));
        _mm_storel_epi64((__m128i*)(NIMBUS_FIXED_RAM + off), _mm_shuffle_epi8(_mm_andnot_si128(den, bits), swap));
        return;
    }
#endif
    CGPS_STOREF(cpu, ea, lane0); CGPS_STOREF(cpu, ea + 4u, lane1);
}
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
