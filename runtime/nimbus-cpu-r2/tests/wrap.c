// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* wrap: exports nimbus_cpu.h's inline helpers under fixed w_* names so the difference harness can call them. Built
 * into the library under test; the reference library is built with its own header's equivalent. */
#include "nimbus_cpu.h"

#define EXPORT __attribute__((visibility("default")))

EXPORT void w_fadds_fast(NimbusCPU* c, u8 d, u8 a, u8 b) { nimbus_ppc_fadds_fast_(c, d, a, b); }
EXPORT void w_fsubs_fast(NimbusCPU* c, u8 d, u8 a, u8 b) { nimbus_ppc_fsubs_fast_(c, d, a, b); }
EXPORT void w_fmuls_fast(NimbusCPU* c, u8 d, u8 a, u8 b) { nimbus_ppc_fmuls_fast_(c, d, a, b); }
EXPORT void w_fcmp_fast(NimbusCPU* c, u8 f, f64 a, f64 b, bool o) { nimbus_ppc_fcmp_fast_(c, f, a, b, o); }
EXPORT bool w_fma_fast(NimbusCPU* c, f64 a, f64 m, f64 b, bool s, bool sub, bool neg, f64* out) {
    return nimbus_ppc_fma_fast_(c, a, m, b, s, sub, neg, out);
}
EXPORT void w_fadds(NimbusCPU* c, u8 d, u8 a, u8 b) { nimbus_ppc_fadds(c, d, a, b); }
EXPORT void w_fsubs(NimbusCPU* c, u8 d, u8 a, u8 b) { nimbus_ppc_fsubs(c, d, a, b); }
EXPORT void w_fmuls(NimbusCPU* c, u8 d, u8 a, u8 b) { nimbus_ppc_fmuls(c, d, a, b); }
EXPORT void w_fcmp(NimbusCPU* c, u8 f, f64 a, f64 b, bool o) { nimbus_ppc_fcmp(c, f, a, b, o); }
EXPORT bool w_fma(NimbusCPU* c, f64 a, f64 m, f64 b, bool s, bool sub, bool neg, f64* out) {
    return nimbus_ppc_fma(c, a, m, b, s, sub, neg, out);
}
EXPORT void w_single_result(NimbusCPU* c, u8 d, f64 v) { nimbus_ppc_single_result_(c, d, v); }
EXPORT u32 w_classify_f32(f32 v) { return nimbus_ppc_classify_f32_(v); }
EXPORT u32 w_classify_f64(f64 v) { return nimbus_ppc_classify_f64_(v); }
EXPORT bool w_fp_available_inline(NimbusCPU* c, u32 cia) { return nimbus_ppc_fp_available_inline(c, cia); }
EXPORT bool w_psq_load_inline(NimbusCPU* c, u8 f, u32 ea, bool w, u8 g, bool x, u32 cia) {
    return nimbus_ppc_psq_load_inline(c, f, ea, w, g, x, cia);
}
EXPORT bool w_psq_store_inline(NimbusCPU* c, u8 f, u32 ea, bool w, u8 g, bool x, u32 cia) {
    return nimbus_ppc_psq_store_inline(c, f, ea, w, g, x, cia);
}
EXPORT u32 w_ram_offset(u32 a) { return nimbus_ppc_ram_offset(a); }

#define WRAP_ACCESS(n)                                                                                                  \
    EXPORT u##n w_mem_read##n(NimbusCPU* c, u32 a) { return nimbus_mem_read##n(c, a); }                              \
    EXPORT void w_mem_write##n(NimbusCPU* c, u32 a, u##n v) { nimbus_mem_write##n(c, a, v); }                         \
    EXPORT u##n w_mem_read##n##_io(NimbusCPU* c, u32 a) { return nimbus_mem_read##n##_io(c, a); }                     \
    EXPORT void w_mem_write##n##_io(NimbusCPU* c, u32 a, u##n v) { nimbus_mem_write##n##_io(c, a, v); }
WRAP_ACCESS(64)
WRAP_ACCESS(32)
WRAP_ACCESS(16)
WRAP_ACCESS(8)
EXPORT void w_mem_write32_nogp(NimbusCPU* c, u32 a, u32 v) { nimbus_mem_write32_nogp(c, a, v); }
