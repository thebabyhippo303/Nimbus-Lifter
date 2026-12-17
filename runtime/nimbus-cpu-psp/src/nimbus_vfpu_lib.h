// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// VFPU library (CPU-runtime lane, Nimbus 1.6): the implementation behind include/nimbus_vfpu.h plus the pieces tests,
// the reference interpreter and future inline fast paths need. Deterministic by construction: only IEEE-754 basic
// operations (+ - * / sqrt, conversions) in the host's default environment (round-to-nearest-even, no FTZ/DAZ), no
// libm, no FMA contraction (build with -ffp-contract=off -fno-fast-math -fexcess-precision=standard -fno-math-errno).
// See NOTES-RUNTIME.md for every semantic decision and every assumption that lacks a hardware oracle.
#pragma once
#include <stdint.h>
#include "nimbus_vfpu.h"
#include "nimbus_psp_rt_api.h"
#ifdef __cplusplus
extern "C" {
#endif

/* NaN produced by any VFPU arithmetic whose result is NaN (input payloads are not propagated). ASSUMPTION: no oracle
 * for the hardware's NaN bits; one constant keeps x86-64 (default NaN 0xFFC00000) and arm64 (0x7FC00000 / propagated
 * payloads) identical. Bit moves (vmov, vabs, vneg, prefixes, lv/sv, mfv/mtv) never touch NaN payloads. */
#define NIMBUS_VFPU_QNAN 0x7FC00000u
#define NIMBUS_VFPU_PFX_IDENTITY 0x000000E4u      /* swizzle x,y,z,w; no abs/const/neg (vpfxs/vpfxt reset value) */

/* Thread-start values for vfpu_ctrl (prefixes at identity, CC 0, RCX = the library's PRNG seed). Call when the HLE
 * creates a thread context: an all-zero ctrl block would make pfxs/pfxt "swizzle x,x,x,x" for the first op. */
NIMBUS_PSP_RT_API void nimbus_vfpu_ctrl_reset(NimbusPspCtx* c);

/* Interpreter entry: execute one VFPU-space instruction word (dynamic prefix form). Returns
 *   NIMBUS_VFPU_EXEC_OK, _BRANCH (bvf/bvt/bvfl/bvtl: nothing executed, use nimbus_vfpu_bcond), _UNKNOWN (no table entry),
 *   _UNSUPPORTED (vwbn), _ALIGN (lv/sv address misaligned: nothing done; lvl/lvr/svl/svr take any word address, 1.7). */
enum { NIMBUS_VFPU_EXEC_OK = 0, NIMBUS_VFPU_EXEC_BRANCH = 1, NIMBUS_VFPU_EXEC_UNKNOWN = 2, NIMBUS_VFPU_EXEC_UNSUPPORTED = 3,
       NIMBUS_VFPU_EXEC_ALIGN = 4 };
NIMBUS_PSP_RT_API int nimbus_vfpu_exec(NimbusPspCtx* c, uint32_t word);
NIMBUS_PSP_RT_API const char* nimbus_vfpu_mnemonic(uint32_t word);            /* "vdot.t", or NULL */
/* Last memory-form status of the plain helpers (they return void per the ABI): set to _ALIGN by a misaligned lv/sv,
 * which then does nothing; the lifter checks alignment itself and traps (NIMBUS_PSP_TRAP_ALIGN). */

/* Register-field decoding (generated from tools/psprecomp allegrex.vreg; see tools/gen_vfpu_tables.py). */
NIMBUS_PSP_RT_API const uint8_t* nimbus_vfpu_vec_regs(uint32_t field7, int size);   /* `size` element indices into c->v */
NIMBUS_PSP_RT_API const uint8_t* nimbus_vfpu_line_regs(uint32_t field7, int size);  /* 4 indices along the operand's line (swizzle) */
NIMBUS_PSP_RT_API const uint8_t* nimbus_vfpu_mtx_regs(uint32_t field7, int size);   /* size*size indices, vector-major (decoder order) */

/* Scalar kernels on binary32 bit patterns (inputs flushed, outputs flushed and NaN-canonicalised). Exposed for
 * tests, the reference interpreter and inline fast paths; every nimbus_vfpu_<op> uses exactly these. */
NIMBUS_PSP_RT_API uint32_t nimbus_vfpu_sin(uint32_t x);    /* sin(pi/2 x) */
NIMBUS_PSP_RT_API uint32_t nimbus_vfpu_cos(uint32_t x);    /* cos(pi/2 x) */
NIMBUS_PSP_RT_API uint32_t nimbus_vfpu_asin(uint32_t x);   /* asin(x) * 2/pi */
NIMBUS_PSP_RT_API uint32_t nimbus_vfpu_exp2(uint32_t x);
NIMBUS_PSP_RT_API uint32_t nimbus_vfpu_rexp2(uint32_t x);  /* 2^-x */
NIMBUS_PSP_RT_API uint32_t nimbus_vfpu_log2(uint32_t x);
NIMBUS_PSP_RT_API uint32_t nimbus_vfpu_rcp(uint32_t x);
NIMBUS_PSP_RT_API uint32_t nimbus_vfpu_rsq(uint32_t x);
NIMBUS_PSP_RT_API uint32_t nimbus_vfpu_sqrt(uint32_t x);
NIMBUS_PSP_RT_API uint32_t nimbus_vfpu_add(uint32_t a, uint32_t b);
NIMBUS_PSP_RT_API uint32_t nimbus_vfpu_mul(uint32_t a, uint32_t b);
NIMBUS_PSP_RT_API uint32_t nimbus_vfpu_div(uint32_t a, uint32_t b);
NIMBUS_PSP_RT_API uint32_t nimbus_vfpu_f2h(uint32_t x);    /* binary32 -> binary16 bits (RNE) */
NIMBUS_PSP_RT_API uint32_t nimbus_vfpu_h2f(uint32_t h);    /* binary16 -> binary32 bits (exact) */
NIMBUS_PSP_RT_API uint32_t nimbus_vfpu_cst(uint32_t index);/* vcst table */

/* Fast paths for prefix-free code (the lifter may call these when it has proven pfxs/pfxt/pfxd are identity, e.g.
 * nothing but VFPU data ops since the last consuming op). Bit-identical to the general helpers by construction
 * (shared kernels; tests/vfpu_vectors.c checks it). They do NOT reset prefix state. */
NIMBUS_PSP_RT_API void nimbus_vfpu_fast_vdot(uint32_t* v, int n, const uint8_t* rd, const uint8_t* rs, const uint8_t* rt);
NIMBUS_PSP_RT_API void nimbus_vfpu_fast_vtfm(uint32_t* v, int n, const uint8_t* rd, const uint8_t* rs, const uint8_t* rt);

/* Host-environment self check: 1 if the FPU is in the IEEE default state this library assumes (round to nearest, no
 * flush-to-zero, no denormals-are-zero). The host calls it at start and refuses to run a console otherwise. */
NIMBUS_PSP_RT_API int nimbus_vfpu_host_env_ok(void);

#ifdef __cplusplus
}
#endif
