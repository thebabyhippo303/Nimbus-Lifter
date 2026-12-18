// Nimbus: recompiled guest function
#include "/workspace/dbzsagas/experiments/dolrecomp_hybrid_20261019/store/dolrecomp_static/pf-20261019T0702-492c899d/generated/generated.h"
#include "sagas_dc.h"
#include <stdint.h>
#include <immintrin.h>
#include <math.h>
#include <stdbool.h>
/* ---- paired-single ops on CPUState registers (this file's slow paths), from nimbus-cpu's value helpers ----
   Each reads all its operands, computes both lanes, then writes ps0/ps1 and FPRF (from lane 0). */
#include "/home/charles-ruble/nimbus/runtime/nimbus-cpu/include/nimbus_fp_inline.h"
static inline void nps_put(CPUState* cpu, u8 d, f64 v0, f64 v1, u32 cls) {
    cpu->fpr[d] = v0; cpu->ps1[d] = v1; cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, cls);
}
static inline void nps_add(CPUState* cpu, u8 d, u8 a, u8 b) {
    f64 v0, v1; u32 cls;
    nimbus_fp_ps_add(cpu->fpr[a], cpu->ps1[a], cpu->fpr[b], cpu->ps1[b], &v0, &v1, &cls);
    nps_put(cpu, d, v0, v1, cls);
}
static inline void nps_sub(CPUState* cpu, u8 d, u8 a, u8 b) {
    f64 v0, v1; u32 cls;
    nimbus_fp_ps_sub(cpu->fpr[a], cpu->ps1[a], cpu->fpr[b], cpu->ps1[b], &v0, &v1, &cls);
    nps_put(cpu, d, v0, v1, cls);
}
static inline void nps_mul(CPUState* cpu, u8 d, u8 a, u8 c) {
    f64 v0, v1; u32 cls;
    nimbus_fp_ps_mul(cpu->fpr[a], cpu->ps1[a], cpu->fpr[c], cpu->ps1[c], &v0, &v1, &cls);
    nps_put(cpu, d, v0, v1, cls);
}
static inline void nps_muls0(CPUState* cpu, u8 d, u8 a, u8 c) {
    f64 v0, v1; u32 cls;
    nimbus_fp_ps_muls0(cpu->fpr[a], cpu->ps1[a], cpu->fpr[c], &v0, &v1, &cls);
    nps_put(cpu, d, v0, v1, cls);
}
static inline void nps_madd(CPUState* cpu, u8 d, u8 a, u8 c, u8 b, bool subtract, bool negative) {
    f64 v0, v1; u32 cls;
    nimbus_fp_ps_madd(cpu->fpscr, cpu->fpr[a], cpu->ps1[a], cpu->fpr[c], cpu->ps1[c], cpu->fpr[b], cpu->ps1[b],
                      subtract, negative, &v0, &v1, &cls);
    nps_put(cpu, d, v0, v1, cls);
}

static __attribute__((noinline, cold)) void func_802D0320_orig(CPUState* ctx) {
    switch (ctx->pc) {
    case 0x802D0320u: goto label_802D0320;
    case 0x802D0324u: goto label_802D0324;
    case 0x802D0328u: goto label_802D0328;
    case 0x802D032Cu: goto label_802D032C;
    case 0x802D0330u: goto label_802D0330;
    case 0x802D0334u: goto label_802D0334;
    case 0x802D0338u: goto label_802D0338;
    case 0x802D033Cu: goto label_802D033C;
    case 0x802D0340u: goto label_802D0340;
    case 0x802D0344u: goto label_802D0344;
    case 0x802D0348u: goto label_802D0348;
    case 0x802D034Cu: goto label_802D034C;
    case 0x802D0350u: goto label_802D0350;
    case 0x802D0354u: goto label_802D0354;
    case 0x802D0358u: goto label_802D0358;
    case 0x802D035Cu: goto label_802D035C;
    case 0x802D0360u: goto label_802D0360;
    case 0x802D0364u: goto label_802D0364;
    case 0x802D0368u: goto label_802D0368;
    case 0x802D036Cu: goto label_802D036C;
    case 0x802D0370u: goto label_802D0370;
    case 0x802D0374u: goto label_802D0374;
    case 0x802D0378u: goto label_802D0378;
    case 0x802D037Cu: goto label_802D037C;
    case 0x802D0380u: goto label_802D0380;
    case 0x802D0384u: goto label_802D0384;
    case 0x802D0388u: goto label_802D0388;
    case 0x802D038Cu: goto label_802D038C;
    case 0x802D0390u: goto label_802D0390;
    case 0x802D0394u: goto label_802D0394;
    case 0x802D0398u: goto label_802D0398;
    case 0x802D039Cu: goto label_802D039C;
    case 0x802D03A0u: goto label_802D03A0;
    case 0x802D03A4u: goto label_802D03A4;
    case 0x802D03A8u: goto label_802D03A8;
    case 0x802D03ACu: goto label_802D03AC;
    case 0x802D03B0u: goto label_802D03B0;
    case 0x802D03B4u: goto label_802D03B4;
    case 0x802D03B8u: goto label_802D03B8;
    case 0x802D03BCu: goto label_802D03BC;
    case 0x802D03C0u: goto label_802D03C0;
    case 0x802D03C4u: goto label_802D03C4;
    case 0x802D03C8u: goto label_802D03C8;
    case 0x802D03CCu: goto label_802D03CC;
    case 0x802D03D0u: goto label_802D03D0;
    case 0x802D03D4u: goto label_802D03D4;
    case 0x802D03D8u: goto label_802D03D8;
    case 0x802D03DCu: goto label_802D03DC;
    case 0x802D03E0u: goto label_802D03E0;
    case 0x802D03E4u: goto label_802D03E4;
    default: return;
    }
label_802D0320:
    ctx->pc = 0x802D0320u;
    ctx->downcount -= 27;
    // 802D0320: psq_l   f0, 0(r3), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D0320u)) return;
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(0);
        ppc_psq_load_inline(ctx, 0u, ea, true, 0u, false, 0x802D0320u);
        if (ctx->exception) return;
    }

label_802D0324:
    ctx->pc = 0x802D0324u;
    // 802D0324: psq_l   f1, 4(r3), 0, 0
    if (!ppc_fp_available_inline(ctx, 0x802D0324u)) return;
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(4);
        ppc_psq_load_inline(ctx, 1u, ea, false, 0u, false, 0x802D0324u);
        if (ctx->exception) return;
    }

label_802D0328:
    ctx->pc = 0x802D0328u;
    // 802D0328: psq_l   f2, 16(r3), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D0328u)) return;
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(16);
        ppc_psq_load_inline(ctx, 2u, ea, true, 0u, false, 0x802D0328u);
        if (ctx->exception) return;
    }

label_802D032C:
    ctx->pc = 0x802D032Cu;
    // 802D032C: ps_merge10  f6, f1, f0
    if (!ppc_fp_available_inline(ctx, 0x802D032Cu)) return;
    {
        f64 ps0 = ctx->ps1[1];
        f64 ps1 = ctx->fpr[0];
        ctx->fpr[6] = ps0;
        ctx->ps1[6] = ps1;
    }

label_802D0330:
    ctx->pc = 0x802D0330u;
    // 802D0330: psq_l   f3, 20(r3), 0, 0
    if (!ppc_fp_available_inline(ctx, 0x802D0330u)) return;
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(20);
        ppc_psq_load_inline(ctx, 3u, ea, false, 0u, false, 0x802D0330u);
        if (ctx->exception) return;
    }

label_802D0334:
    ctx->pc = 0x802D0334u;
    // 802D0334: psq_l   f4, 32(r3), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D0334u)) return;
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(32);
        ppc_psq_load_inline(ctx, 4u, ea, true, 0u, false, 0x802D0334u);
        if (ctx->exception) return;
    }

label_802D0338:
    ctx->pc = 0x802D0338u;
    // 802D0338: ps_merge10  f7, f3, f2
    if (!ppc_fp_available_inline(ctx, 0x802D0338u)) return;
    {
        f64 ps0 = ctx->ps1[3];
        f64 ps1 = ctx->fpr[2];
        ctx->fpr[7] = ps0;
        ctx->ps1[7] = ps1;
    }

label_802D033C:
    ctx->pc = 0x802D033Cu;
    // 802D033C: psq_l   f5, 36(r3), 0, 0
    if (!ppc_fp_available_inline(ctx, 0x802D033Cu)) return;
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(36);
        ppc_psq_load_inline(ctx, 5u, ea, false, 0u, false, 0x802D033Cu);
        if (ctx->exception) return;
    }

label_802D0340:
    ctx->pc = 0x802D0340u;
    // 802D0340: ps_mul  f11, f3, f6
    if (!ppc_fp_available_inline(ctx, 0x802D0340u)) return;
    nps_mul(ctx, 11, 3, 6);

label_802D0344:
    ctx->pc = 0x802D0344u;
    // 802D0344: ps_merge10  f8, f5, f4
    if (!ppc_fp_available_inline(ctx, 0x802D0344u)) return;
    {
        f64 ps0 = ctx->ps1[5];
        f64 ps1 = ctx->fpr[4];
        ctx->fpr[8] = ps0;
        ctx->ps1[8] = ps1;
    }

label_802D0348:
    ctx->pc = 0x802D0348u;
    // 802D0348: ps_mul  f13, f5, f7
    if (!ppc_fp_available_inline(ctx, 0x802D0348u)) return;
    nps_mul(ctx, 13, 5, 7);

label_802D034C:
    ctx->pc = 0x802D034Cu;
    // 802D034C: ps_msub  f11, f1, f7, f11
    if (!ppc_fp_available_inline(ctx, 0x802D034Cu)) return;
    nps_madd(ctx, 11, 1, 7, 11, true, false);

label_802D0350:
    ctx->pc = 0x802D0350u;
    // 802D0350: ps_mul  f12, f1, f8
    if (!ppc_fp_available_inline(ctx, 0x802D0350u)) return;
    nps_mul(ctx, 12, 1, 8);

label_802D0354:
    ctx->pc = 0x802D0354u;
    // 802D0354: ps_msub  f13, f3, f8, f13
    if (!ppc_fp_available_inline(ctx, 0x802D0354u)) return;
    nps_madd(ctx, 13, 3, 8, 13, true, false);

label_802D0358:
    ctx->pc = 0x802D0358u;
    // 802D0358: ps_msub  f12, f5, f6, f12
    if (!ppc_fp_available_inline(ctx, 0x802D0358u)) return;
    nps_madd(ctx, 12, 5, 6, 12, true, false);

label_802D035C:
    ctx->pc = 0x802D035Cu;
    // 802D035C: ps_mul  f10, f3, f4
    if (!ppc_fp_available_inline(ctx, 0x802D035Cu)) return;
    nps_mul(ctx, 10, 3, 4);

label_802D0360:
    ctx->pc = 0x802D0360u;
    // 802D0360: ps_mul  f9, f0, f5
    if (!ppc_fp_available_inline(ctx, 0x802D0360u)) return;
    nps_mul(ctx, 9, 0, 5);

label_802D0364:
    ctx->pc = 0x802D0364u;
    // 802D0364: ps_mul  f8, f1, f2
    if (!ppc_fp_available_inline(ctx, 0x802D0364u)) return;
    nps_mul(ctx, 8, 1, 2);

label_802D0368:
    ctx->pc = 0x802D0368u;
    // 802D0368: ps_msub  f10, f2, f5, f10
    if (!ppc_fp_available_inline(ctx, 0x802D0368u)) return;
    nps_madd(ctx, 10, 2, 5, 10, true, false);

label_802D036C:
    ctx->pc = 0x802D036Cu;
    // 802D036C: ps_msub  f9, f1, f4, f9
    if (!ppc_fp_available_inline(ctx, 0x802D036Cu)) return;
    nps_madd(ctx, 9, 1, 4, 9, true, false);

label_802D0370:
    ctx->pc = 0x802D0370u;
    // 802D0370: ps_msub  f8, f0, f3, f8
    if (!ppc_fp_available_inline(ctx, 0x802D0370u)) return;
    nps_madd(ctx, 8, 0, 3, 8, true, false);

label_802D0374:
    ctx->pc = 0x802D0374u;
    // 802D0374: ps_mul  f7, f0, f13
    if (!ppc_fp_available_inline(ctx, 0x802D0374u)) return;
    nps_mul(ctx, 7, 0, 13);

label_802D0378:
    ctx->pc = 0x802D0378u;
    // 802D0378: ps_sub  f1, f1, f1
    if (!ppc_fp_available_inline(ctx, 0x802D0378u)) return;
    nps_sub(ctx, 1, 1, 1);

label_802D037C:
    ctx->pc = 0x802D037Cu;
    // 802D037C: ps_madd  f7, f2, f12, f7
    if (!ppc_fp_available_inline(ctx, 0x802D037Cu)) return;
    nps_madd(ctx, 7, 2, 12, 7, false, false);

label_802D0380:
    ctx->pc = 0x802D0380u;
    // 802D0380: ps_madd  f7, f4, f11, f7
    if (!ppc_fp_available_inline(ctx, 0x802D0380u)) return;
    nps_madd(ctx, 7, 4, 11, 7, false, false);

label_802D0384:
    ctx->pc = 0x802D0384u;
    // 802D0384: ps_cmpo0 cr0, f7, f1
    if (!ppc_fp_available_inline(ctx, 0x802D0384u)) return;
    ppc_fcmp_fast_(ctx, 0, ctx->fpr[7], ctx->fpr[1], true);

label_802D0388:
    ctx->pc = 0x802D0388u;
    // 802D0388: bc    4, 2, 0x802D0394
    {
        bool ctr_ok = true;
        bool cr_ok = (((ctx->cr & 0x20000000u) != 0) == false);
        if (ctr_ok && cr_ok) {
            goto label_802D0394;
        }
    }

label_802D038C:
    ctx->pc = 0x802D038Cu;
    ctx->downcount -= 2;
    // 802D038C: li      r3, 0
    ctx->gpr[3] = (u32)(s32)(0);

label_802D0390:
    ctx->pc = 0x802D0390u;
    // 802D0390: blr
    {
        u32 target = ctx->lr & ~3u;
        bool ctr_ok = true;
        bool cr_ok = true;
        if (ctr_ok && cr_ok) {
            ctx->pc = target;
            return;
        }
    }

label_802D0394:
    ctx->pc = 0x802D0394u;
    ctx->downcount -= 21;
    // 802D0394: fres    f0, f7
    if (!ppc_fp_available_inline(ctx, 0x802D0394u)) return;
    { f64 result; if (ppc_fres(ctx, ctx->fpr[7], &result)) ctx->fpr[0] = ctx->ps1[0] = result; }

label_802D0398:
    ctx->pc = 0x802D0398u;
    // 802D0398: psq_st   f1, 12(r4), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D0398u)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(12);
        ppc_psq_store_inline(ctx, 1u, ea, true, 0u, false, 0x802D0398u);
        if (ctx->exception) return;
    }

label_802D039C:
    ctx->pc = 0x802D039Cu;
    // 802D039C: ps_add  f6, f0, f0
    if (!ppc_fp_available_inline(ctx, 0x802D039Cu)) return;
    nps_add(ctx, 6, 0, 0);

label_802D03A0:
    ctx->pc = 0x802D03A0u;
    // 802D03A0: ps_mul  f5, f0, f0
    if (!ppc_fp_available_inline(ctx, 0x802D03A0u)) return;
    nps_mul(ctx, 5, 0, 0);

label_802D03A4:
    ctx->pc = 0x802D03A4u;
    // 802D03A4: psq_st   f1, 28(r4), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D03A4u)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(28);
        ppc_psq_store_inline(ctx, 1u, ea, true, 0u, false, 0x802D03A4u);
        if (ctx->exception) return;
    }

label_802D03A8:
    ctx->pc = 0x802D03A8u;
    // 802D03A8: ps_nmsub  f0, f7, f5, f6
    if (!ppc_fp_available_inline(ctx, 0x802D03A8u)) return;
    nps_madd(ctx, 0, 7, 5, 6, true, true);

label_802D03AC:
    ctx->pc = 0x802D03ACu;
    // 802D03AC: psq_st   f1, 44(r4), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D03ACu)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(44);
        ppc_psq_store_inline(ctx, 1u, ea, true, 0u, false, 0x802D03ACu);
        if (ctx->exception) return;
    }

label_802D03B0:
    ctx->pc = 0x802D03B0u;
    // 802D03B0: ps_muls0  f13, f13, f0
    if (!ppc_fp_available_inline(ctx, 0x802D03B0u)) return;
    nps_muls0(ctx, 13, 13, 0);

label_802D03B4:
    ctx->pc = 0x802D03B4u;
    // 802D03B4: ps_muls0  f12, f12, f0
    if (!ppc_fp_available_inline(ctx, 0x802D03B4u)) return;
    nps_muls0(ctx, 12, 12, 0);

label_802D03B8:
    ctx->pc = 0x802D03B8u;
    // 802D03B8: ps_muls0  f11, f11, f0
    if (!ppc_fp_available_inline(ctx, 0x802D03B8u)) return;
    nps_muls0(ctx, 11, 11, 0);

label_802D03BC:
    ctx->pc = 0x802D03BCu;
    // 802D03BC: psq_st   f13, 0(r4), 0, 0
    if (!ppc_fp_available_inline(ctx, 0x802D03BCu)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(0);
        ppc_psq_store_inline(ctx, 13u, ea, false, 0u, false, 0x802D03BCu);
        if (ctx->exception) return;
    }

label_802D03C0:
    ctx->pc = 0x802D03C0u;
    // 802D03C0: psq_st   f12, 16(r4), 0, 0
    if (!ppc_fp_available_inline(ctx, 0x802D03C0u)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(16);
        ppc_psq_store_inline(ctx, 12u, ea, false, 0u, false, 0x802D03C0u);
        if (ctx->exception) return;
    }

label_802D03C4:
    ctx->pc = 0x802D03C4u;
    // 802D03C4: ps_muls0  f10, f10, f0
    if (!ppc_fp_available_inline(ctx, 0x802D03C4u)) return;
    nps_muls0(ctx, 10, 10, 0);

label_802D03C8:
    ctx->pc = 0x802D03C8u;
    // 802D03C8: ps_muls0  f9, f9, f0
    if (!ppc_fp_available_inline(ctx, 0x802D03C8u)) return;
    nps_muls0(ctx, 9, 9, 0);

label_802D03CC:
    ctx->pc = 0x802D03CCu;
    // 802D03CC: psq_st   f11, 32(r4), 0, 0
    if (!ppc_fp_available_inline(ctx, 0x802D03CCu)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(32);
        ppc_psq_store_inline(ctx, 11u, ea, false, 0u, false, 0x802D03CCu);
        if (ctx->exception) return;
    }

label_802D03D0:
    ctx->pc = 0x802D03D0u;
    // 802D03D0: psq_st   f10, 8(r4), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D03D0u)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(8);
        ppc_psq_store_inline(ctx, 10u, ea, true, 0u, false, 0x802D03D0u);
        if (ctx->exception) return;
    }

label_802D03D4:
    ctx->pc = 0x802D03D4u;
    // 802D03D4: ps_muls0  f8, f8, f0
    if (!ppc_fp_available_inline(ctx, 0x802D03D4u)) return;
    nps_muls0(ctx, 8, 8, 0);

label_802D03D8:
    ctx->pc = 0x802D03D8u;
    // 802D03D8: li      r3, 1
    ctx->gpr[3] = (u32)(s32)(1);

label_802D03DC:
    ctx->pc = 0x802D03DCu;
    // 802D03DC: psq_st   f9, 24(r4), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D03DCu)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(24);
        ppc_psq_store_inline(ctx, 9u, ea, true, 0u, false, 0x802D03DCu);
        if (ctx->exception) return;
    }

label_802D03E0:
    ctx->pc = 0x802D03E0u;
    // 802D03E0: psq_st   f8, 40(r4), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D03E0u)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(40);
        ppc_psq_store_inline(ctx, 8u, ea, true, 0u, false, 0x802D03E0u);
        if (ctx->exception) return;
    }

label_802D03E4:
    ctx->pc = 0x802D03E4u;
    // 802D03E4: blr
    {
        u32 target = ctx->lr & ~3u;
        bool ctr_ok = true;
        bool cr_ok = true;
        if (ctr_ok && cr_ok) {
            ctx->pc = target;
            return;
        }
    }

    ctx->pc = 0x802D03E8u;
}
/* ---- nimbus5 HOTFN helpers: exact per-lane emulation of the cg_* single-precision fast paths ---- */
#ifndef NIM5_VEC_H
#define NIM5_VEC_H
#include <stdint.h>
#include <immintrin.h>
#ifndef SAGAS_NO_FASTMEM
#define N5P(a) ((u8*)(uintptr_t)(SAGAS_FM_BASE + (u64)(a)))
#else
#define N5P(a) (SAGAS_FIXED_RAM + ppc_ram_offset(a))
#endif
static inline __attribute__((always_inline)) u32 n5_ld32(u32 a) { u32 v; memcpy(&v, N5P(a), 4); return __builtin_bswap32(v); }
static inline __attribute__((always_inline)) void n5_st32(u32 a, u32 v) { v = __builtin_bswap32(v); memcpy(N5P(a), &v, 4); }
static inline __attribute__((always_inline)) void n5_st8(u32 a, u8 v) { *N5P(a) = v; }
/* RAM range check (one mirror): a..a+n-1 inside main RAM */
static inline __attribute__((always_inline)) int n5_ram(u32 a, u32 n) { const u32 off = (a & 0xBFFFFFFFu) - 0x80000000u; return a >= 0x80000000u && off <= 0x01800000u - n; }
static inline __attribute__((always_inline)) u32 n5_f32bits(f64 v) { f32 f = (f32)v; u32 b; memcpy(&b, &f, 4); return b; }
/* a loaded single that widens exactly by a plain cast whatever MXCSR DAZ is: zero or normal finite */
static inline __attribute__((always_inline)) int n5_okbits(u32 b) { const u32 e = b & 0x7F800000u; return e != 0x7F800000u && (e != 0 || (b & 0x7FFFFFFFu) == 0); }
static inline __attribute__((always_inline)) f64 n5_f(u32 b) { f32 f; memcpy(&f, &b, 4); return (f64)f; }
#ifdef NIM_STATS
#define N5_BAIL do { extern long nim_bail; nim_bail++; return 0; } while (0)
#else
#define N5_BAIL return 0
#endif
/* bit masks */
#define N5_ABS(x) _mm256_and_pd((x), _mm256_castsi256_pd(_mm256_set1_epi64x(0x7FFFFFFFFFFFFFFFll)))
#define N5_SGN(x) _mm256_and_pd((x), _mm256_castsi256_pd(_mm256_set1_epi64x((long long)0x8000000000000000ull)))
/* lanes whose double is finite (exponent != 0x7FF): all ones */
static inline __attribute__((always_inline)) __m256i n5_fin(__m256d v) {
    const __m256i e = _mm256_and_si256(_mm256_castpd_si256(v), _mm256_set1_epi64x(0x7FF0000000000000ll));
    return _mm256_xor_si256(_mm256_cmpeq_epi64(e, _mm256_set1_epi64x(0x7FF0000000000000ll)), _mm256_set1_epi64x(-1));
}
/* cg_single with FPSCR[NI]: |v| < 2^-126 -> signed zero, else (f64)(f32)v */
static inline __attribute__((always_inline)) __m256d n5_single(__m256d v) {
    const __m256d r = _mm256_cvtps_pd(_mm256_cvtpd_ps(v));
    const __m256d tiny = _mm256_castsi256_pd(_mm256_cmpgt_epi64(_mm256_set1_epi64x(0x3810000000000000ll), _mm256_castpd_si256(N5_ABS(v))));
    return _mm256_blendv_pd(r, N5_SGN(v), tiny);
}
/* cg_fmuls(a, c) for c already a single (rounding of c is the identity, c is no f64 denormal): ok &= finite(v) */
#define N5_MULS(d, a, c, ok) do { const __m256d v_ = _mm256_mul_pd((a), (c)); ok = _mm256_and_si256(ok, n5_fin(v_)); d = n5_single(v_); } while (0)
#define N5_SUBS(d, a, b, ok) do { const __m256d v_ = _mm256_sub_pd((a), (b)); ok = _mm256_and_si256(ok, n5_fin(v_)); d = n5_single(v_); } while (0)
/* cg_fma single, not negated/subtracted: inputs must be finite (ok), result double must not be a single tie (tie |= ...) */
#define N5_FMAS(d, a, c, b, ok, tie) do { const __m256d a_ = (a), c_ = (c), b_ = (b); \
    ok = _mm256_and_si256(ok, _mm256_and_si256(n5_fin(a_), _mm256_and_si256(n5_fin(b_), n5_fin(c_)))); \
    const __m256d r_ = _mm256_fmadd_pd(a_, c_, b_); \
    tie = _mm256_or_si256(tie, _mm256_cmpeq_epi64(_mm256_and_si256(_mm256_castpd_si256(r_), _mm256_set1_epi64x(0x1FFFFFFFll)), _mm256_set1_epi64x(0x10000000ll))); \
    d = _mm256_cvtps_pd(_mm256_cvtpd_ps(r_)); } while (0)
static inline __attribute__((always_inline)) f64 n5_lane(__m256d v, int i) { double t[4]; _mm256_storeu_pd(t, v); return t[i]; }
/* scalar exact copies (mode checked once at entry: sagas_fp_fast, FPSCR NI set, RN nearest) */
static inline __attribute__((always_inline)) f64 n5s_single(f64 v) { if ((cg_bits(v) & 0x7FFFFFFFFFFFFFFFull) < 0x3810000000000000ull) return cg_val(cg_bits(v) & 0x8000000000000000ull); return (f64)(f32)v; }
static inline __attribute__((always_inline)) int n5s_fmuls(f64 a, f64 c, f64* out) {
    const u64 cb = cg_bits(c);
    if ((cb & 0x7FF0000000000000ull) != 0 || (cb & 0x000FFFFFFFFFFFFFull) == 0) {
        const f64 v = a * cg_val((cb & 0xFFFFFFFFF8000000ull) + (cb & 0x0000000008000000ull));
        if (__builtin_expect(CG_FINITE(v), 1)) { *out = n5s_single(v); return 1; }
    }
    return 0;
}
/* cg_fma single (no sub/neg) whose tie case is refused (0) instead of calling ppc_fma_ool */
static inline __attribute__((always_inline)) int n5s_fmas(f64 a, f64 c, f64 b, f64* out) {
    const u64 ab = cg_bits(a), bb = cg_bits(b), cb = cg_bits(c), E = 0x7FF0000000000000ull;
    if ((ab & E) != E && (bb & E) != E && (cb & E) != E && ((cb & E) != 0 || (cb & 0x000FFFFFFFFFFFFFull) == 0)) {
        const f64 r = __builtin_fma(a, cg_val((cb & 0xFFFFFFFFF8000000ull) + (cb & 0x0000000008000000ull)), b);
        if (__builtin_expect((cg_bits(r) & 0x000000001FFFFFFFull) == 0x0000000010000000ull, 0)) return 0;
        *out = (f64)(f32)r; return 1;
    }
    return 0;
}
/* fcmpu without NaN operands (checked): cr field value */
static inline __attribute__((always_inline)) u32 n5_cmp(f64 x, f64 y) { return x < y ? 8u : x > y ? 4u : 2u; }
#endif

/* nimbus5: same body with the per-instruction ctx->pc stores and MSR[FP] checks removed. Taken only when no
   instruction of this function can raise or read pc: entry pc, no pending exception, MSR[FP] set, and FPSCR enables clear (fres cannot trap), both psq
   ranges valid for GQR0 (HID2 PSE+LSQE, legal types, 4-aligned for float, RAM). The final pc is the blr target. */
static inline __attribute__((always_inline)) int nim_psq_ok(const CPUState* ctx, u32 ea, u32 type) {
    if (type >= 1u && type <= 3u) return 0;
    if (type == 0u && (ea & 3u)) return 0;
    return n5_ram(ea, 48);
}

static __attribute__((noinline)) void func_802D0320_nopc(CPUState* ctx) {
    s64 r_DC = ctx->downcount;   /* dcreg */
    u32 r_CR; u32 r_CR0; f64 r_F0; f64 r_F1; f64 r_F2; f64 r_F4; f64 r_F6; f64 r_F7; f64 r_F8; u32 r_G3; u32 r_LR; f64 r_P1; f64 r_P3; f64 r_P5; f64 r_P6; f64 r_P7; f64 r_P8;
    switch (ctx->pc) {
    case 0x802D0320u: goto label_802D0320;
    default: CG_DCV(func_802D0320_orig(ctx)); { ctx->downcount = r_DC; return; }
    }
label_802D0320:
    r_DC -= 27;
    // 802D0320: psq_l   f0, 0(r3), 1, 0
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(0);
        ppc_psq_load_inline(ctx, 0u, ea, true, 0u, false, 0x802D0320u);
        if (ctx->exception) { ctx->downcount = r_DC; return; }
    }

label_802D0324:
    // 802D0324: psq_l   f1, 4(r3), 0, 0
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(4);
        ppc_psq_load_inline(ctx, 1u, ea, false, 0u, false, 0x802D0324u);
        if (ctx->exception) { ctx->downcount = r_DC; return; }
    }

label_802D0328:
    // 802D0328: psq_l   f2, 16(r3), 1, 0
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(16);
        ppc_psq_load_inline(ctx, 2u, ea, true, 0u, false, 0x802D0328u);
        if (ctx->exception) { ctx->downcount = r_DC; return; }
    }

label_802D032C:
    r_F0 = ctx->fpr[0]; r_P1 = ctx->ps1[1];
    // 802D032C: ps_merge10  f6, f1, f0
    {
        f64 ps0 = r_P1;
        f64 ps1 = r_F0;
        r_F6 = ps0;
        r_P6 = ps1;
    }

label_802D0330:
    ctx->fpr[6] = r_F6; ctx->ps1[6] = r_P6;
    // 802D0330: psq_l   f3, 20(r3), 0, 0
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(20);
        ppc_psq_load_inline(ctx, 3u, ea, false, 0u, false, 0x802D0330u);
        if (ctx->exception) { ctx->downcount = r_DC; return; }
    }

label_802D0334:
    // 802D0334: psq_l   f4, 32(r3), 1, 0
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(32);
        ppc_psq_load_inline(ctx, 4u, ea, true, 0u, false, 0x802D0334u);
        if (ctx->exception) { ctx->downcount = r_DC; return; }
    }

label_802D0338:
    r_F2 = ctx->fpr[2]; r_P3 = ctx->ps1[3];
    // 802D0338: ps_merge10  f7, f3, f2
    {
        f64 ps0 = r_P3;
        f64 ps1 = r_F2;
        r_F7 = ps0;
        r_P7 = ps1;
    }

label_802D033C:
    ctx->fpr[7] = r_F7; ctx->ps1[7] = r_P7;
    // 802D033C: psq_l   f5, 36(r3), 0, 0
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(36);
        ppc_psq_load_inline(ctx, 5u, ea, false, 0u, false, 0x802D033Cu);
        if (ctx->exception) { ctx->downcount = r_DC; return; }
    }

label_802D0340:
    // 802D0340: ps_mul  f11, f3, f6
    nps_mul(ctx, 11, 3, 6);

label_802D0344:
    r_F4 = ctx->fpr[4]; r_P5 = ctx->ps1[5];
    // 802D0344: ps_merge10  f8, f5, f4
    {
        f64 ps0 = r_P5;
        f64 ps1 = r_F4;
        r_F8 = ps0;
        r_P8 = ps1;
    }

label_802D0348:
    ctx->fpr[8] = r_F8; ctx->ps1[8] = r_P8;
    // 802D0348: ps_mul  f13, f5, f7
    nps_mul(ctx, 13, 5, 7);

label_802D034C:
    // 802D034C: ps_msub  f11, f1, f7, f11
    nps_madd(ctx, 11, 1, 7, 11, true, false);

label_802D0350:
    // 802D0350: ps_mul  f12, f1, f8
    nps_mul(ctx, 12, 1, 8);

label_802D0354:
    // 802D0354: ps_msub  f13, f3, f8, f13
    nps_madd(ctx, 13, 3, 8, 13, true, false);

label_802D0358:
    // 802D0358: ps_msub  f12, f5, f6, f12
    nps_madd(ctx, 12, 5, 6, 12, true, false);

label_802D035C:
    // 802D035C: ps_mul  f10, f3, f4
    nps_mul(ctx, 10, 3, 4);

label_802D0360:
    // 802D0360: ps_mul  f9, f0, f5
    nps_mul(ctx, 9, 0, 5);

label_802D0364:
    // 802D0364: ps_mul  f8, f1, f2
    nps_mul(ctx, 8, 1, 2);

label_802D0368:
    // 802D0368: ps_msub  f10, f2, f5, f10
    nps_madd(ctx, 10, 2, 5, 10, true, false);

label_802D036C:
    // 802D036C: ps_msub  f9, f1, f4, f9
    nps_madd(ctx, 9, 1, 4, 9, true, false);

label_802D0370:
    // 802D0370: ps_msub  f8, f0, f3, f8
    nps_madd(ctx, 8, 0, 3, 8, true, false);

label_802D0374:
    // 802D0374: ps_mul  f7, f0, f13
    nps_mul(ctx, 7, 0, 13);

label_802D0378:
    // 802D0378: ps_sub  f1, f1, f1
    nps_sub(ctx, 1, 1, 1);

label_802D037C:
    // 802D037C: ps_madd  f7, f2, f12, f7
    nps_madd(ctx, 7, 2, 12, 7, false, false);

label_802D0380:
    // 802D0380: ps_madd  f7, f4, f11, f7
    nps_madd(ctx, 7, 4, 11, 7, false, false);

label_802D0384:
    r_CR = ctx->cr; r_CR0 = r_CR >> 28; r_F1 = ctx->fpr[1]; r_F7 = ctx->fpr[7];
    // 802D0384: ps_cmpo0 cr0, f7, f1
    { ctx->cr = ((r_CR & 0x0FFFFFFFu) | (r_CR0 << 28)); ppc_fcmp_fast_(ctx, 0, r_F7, r_F1, true); r_CR = ctx->cr; r_CR0 = r_CR >> 28; }

label_802D0388:
    // 802D0388: bc    4, 2, 0x802D0394
    {
        bool ctr_ok = true;
        bool cr_ok = (((r_CR0 & 0x2u) != 0) == false);
        if (ctr_ok && cr_ok) {
            { ctx->cr = ((r_CR & 0x0FFFFFFFu) | (r_CR0 << 28)); goto label_802D0394; }
        }
    }

label_802D038C:
    r_DC -= 2;
    // 802D038C: li      r3, 0
    r_G3 = (u32)(s32)(0);

label_802D0390:
    r_LR = ctx->lr;
    // 802D0390: blr
    {
        u32 target = r_LR & ~3u;
        bool ctr_ok = true;
        bool cr_ok = true;
        if (ctr_ok && cr_ok) {
            ctx->pc = target;
            { ctx->cr = ((r_CR & 0x0FFFFFFFu) | (r_CR0 << 28)); ctx->gpr[3] = r_G3; { ctx->downcount = r_DC; return; } }
        }
    }

    ctx->cr = ((r_CR & 0x0FFFFFFFu) | (r_CR0 << 28)); ctx->gpr[3] = r_G3;
label_802D0394:
    r_DC -= 21;
    // 802D0394: fres    f0, f7
    ctx->pc = 0x802D0394u;
    { f64 result; if (ppc_fres(ctx, ctx->fpr[7], &result)) ctx->fpr[0] = ctx->ps1[0] = result; }

label_802D0398:
    // 802D0398: psq_st   f1, 12(r4), 1, 0
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(12);
        ppc_psq_store_inline(ctx, 1u, ea, true, 0u, false, 0x802D0398u);
        if (ctx->exception) { ctx->downcount = r_DC; return; }
    }

label_802D039C:
    // 802D039C: ps_add  f6, f0, f0
    nps_add(ctx, 6, 0, 0);

label_802D03A0:
    // 802D03A0: ps_mul  f5, f0, f0
    nps_mul(ctx, 5, 0, 0);

label_802D03A4:
    // 802D03A4: psq_st   f1, 28(r4), 1, 0
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(28);
        ppc_psq_store_inline(ctx, 1u, ea, true, 0u, false, 0x802D03A4u);
        if (ctx->exception) { ctx->downcount = r_DC; return; }
    }

label_802D03A8:
    // 802D03A8: ps_nmsub  f0, f7, f5, f6
    nps_madd(ctx, 0, 7, 5, 6, true, true);

label_802D03AC:
    // 802D03AC: psq_st   f1, 44(r4), 1, 0
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(44);
        ppc_psq_store_inline(ctx, 1u, ea, true, 0u, false, 0x802D03ACu);
        if (ctx->exception) { ctx->downcount = r_DC; return; }
    }

label_802D03B0:
    // 802D03B0: ps_muls0  f13, f13, f0
    nps_muls0(ctx, 13, 13, 0);

label_802D03B4:
    // 802D03B4: ps_muls0  f12, f12, f0
    nps_muls0(ctx, 12, 12, 0);

label_802D03B8:
    // 802D03B8: ps_muls0  f11, f11, f0
    nps_muls0(ctx, 11, 11, 0);

label_802D03BC:
    // 802D03BC: psq_st   f13, 0(r4), 0, 0
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(0);
        ppc_psq_store_inline(ctx, 13u, ea, false, 0u, false, 0x802D03BCu);
        if (ctx->exception) { ctx->downcount = r_DC; return; }
    }

label_802D03C0:
    // 802D03C0: psq_st   f12, 16(r4), 0, 0
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(16);
        ppc_psq_store_inline(ctx, 12u, ea, false, 0u, false, 0x802D03C0u);
        if (ctx->exception) { ctx->downcount = r_DC; return; }
    }

label_802D03C4:
    // 802D03C4: ps_muls0  f10, f10, f0
    nps_muls0(ctx, 10, 10, 0);

label_802D03C8:
    // 802D03C8: ps_muls0  f9, f9, f0
    nps_muls0(ctx, 9, 9, 0);

label_802D03CC:
    // 802D03CC: psq_st   f11, 32(r4), 0, 0
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(32);
        ppc_psq_store_inline(ctx, 11u, ea, false, 0u, false, 0x802D03CCu);
        if (ctx->exception) { ctx->downcount = r_DC; return; }
    }

label_802D03D0:
    // 802D03D0: psq_st   f10, 8(r4), 1, 0
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(8);
        ppc_psq_store_inline(ctx, 10u, ea, true, 0u, false, 0x802D03D0u);
        if (ctx->exception) { ctx->downcount = r_DC; return; }
    }

label_802D03D4:
    // 802D03D4: ps_muls0  f8, f8, f0
    nps_muls0(ctx, 8, 8, 0);

label_802D03D8:
    // 802D03D8: li      r3, 1
    r_G3 = (u32)(s32)(1);

label_802D03DC:
    ctx->gpr[3] = r_G3;
    // 802D03DC: psq_st   f9, 24(r4), 1, 0
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(24);
        ppc_psq_store_inline(ctx, 9u, ea, true, 0u, false, 0x802D03DCu);
        if (ctx->exception) { ctx->downcount = r_DC; return; }
    }

label_802D03E0:
    // 802D03E0: psq_st   f8, 40(r4), 1, 0
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(40);
        ppc_psq_store_inline(ctx, 8u, ea, true, 0u, false, 0x802D03E0u);
        if (ctx->exception) { ctx->downcount = r_DC; return; }
    }

label_802D03E4:
    r_LR = ctx->lr;
    // 802D03E4: blr
    {
        u32 target = r_LR & ~3u;
        bool ctr_ok = true;
        bool cr_ok = true;
        if (ctr_ok && cr_ok) {
            ctx->pc = target;
            { ctx->downcount = r_DC; return; }
        }
    }
    ctx->downcount = r_DC;   /* dcreg: end of body */
}


static inline __attribute__((always_inline)) void func_802D0320_cg(CPUState* ctx) {
    u32 r_CR; u32 r_CR0; f64 r_F0; f64 r_F1; f64 r_F2; f64 r_F4; f64 r_F6; f64 r_F7; f64 r_F8; u32 r_G3; u32 r_LR; f64 r_P1; f64 r_P3; f64 r_P5; f64 r_P6; f64 r_P7; f64 r_P8;
    switch (ctx->pc) {
    case 0x802D0320u: goto label_802D0320;
    default: func_802D0320_orig(ctx); return;
    }
label_802D0320:
    ctx->pc = 0x802D0320u;
    ctx->downcount -= 27;
    // 802D0320: psq_l   f0, 0(r3), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D0320u)) return;
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(0);
        ppc_psq_load_inline(ctx, 0u, ea, true, 0u, false, 0x802D0320u);
        if (ctx->exception) return;
    }

label_802D0324:
    ctx->pc = 0x802D0324u;
    // 802D0324: psq_l   f1, 4(r3), 0, 0
    if (!ppc_fp_available_inline(ctx, 0x802D0324u)) return;
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(4);
        ppc_psq_load_inline(ctx, 1u, ea, false, 0u, false, 0x802D0324u);
        if (ctx->exception) return;
    }

label_802D0328:
    ctx->pc = 0x802D0328u;
    // 802D0328: psq_l   f2, 16(r3), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D0328u)) return;
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(16);
        ppc_psq_load_inline(ctx, 2u, ea, true, 0u, false, 0x802D0328u);
        if (ctx->exception) return;
    }

label_802D032C:
    r_F0 = ctx->fpr[0]; r_P1 = ctx->ps1[1];
    // 802D032C: ps_merge10  f6, f1, f0
    if (!ppc_fp_available_inline(ctx, 0x802D032Cu)) return;
    {
        f64 ps0 = r_P1;
        f64 ps1 = r_F0;
        r_F6 = ps0;
        r_P6 = ps1;
    }

label_802D0330:
    ctx->pc = 0x802D0330u;
    ctx->fpr[6] = r_F6; ctx->ps1[6] = r_P6;
    // 802D0330: psq_l   f3, 20(r3), 0, 0
    if (!ppc_fp_available_inline(ctx, 0x802D0330u)) return;
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(20);
        ppc_psq_load_inline(ctx, 3u, ea, false, 0u, false, 0x802D0330u);
        if (ctx->exception) return;
    }

label_802D0334:
    ctx->pc = 0x802D0334u;
    // 802D0334: psq_l   f4, 32(r3), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D0334u)) return;
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(32);
        ppc_psq_load_inline(ctx, 4u, ea, true, 0u, false, 0x802D0334u);
        if (ctx->exception) return;
    }

label_802D0338:
    r_F2 = ctx->fpr[2]; r_P3 = ctx->ps1[3];
    // 802D0338: ps_merge10  f7, f3, f2
    if (!ppc_fp_available_inline(ctx, 0x802D0338u)) return;
    {
        f64 ps0 = r_P3;
        f64 ps1 = r_F2;
        r_F7 = ps0;
        r_P7 = ps1;
    }

label_802D033C:
    ctx->pc = 0x802D033Cu;
    ctx->fpr[7] = r_F7; ctx->ps1[7] = r_P7;
    // 802D033C: psq_l   f5, 36(r3), 0, 0
    if (!ppc_fp_available_inline(ctx, 0x802D033Cu)) return;
    {
        u32 ea = ctx->gpr[3] + (u32)(s32)(36);
        ppc_psq_load_inline(ctx, 5u, ea, false, 0u, false, 0x802D033Cu);
        if (ctx->exception) return;
    }

label_802D0340:
    ctx->pc = 0x802D0340u;
    // 802D0340: ps_mul  f11, f3, f6
    if (!ppc_fp_available_inline(ctx, 0x802D0340u)) return;
    nps_mul(ctx, 11, 3, 6);

label_802D0344:
    r_F4 = ctx->fpr[4]; r_P5 = ctx->ps1[5];
    // 802D0344: ps_merge10  f8, f5, f4
    if (!ppc_fp_available_inline(ctx, 0x802D0344u)) return;
    {
        f64 ps0 = r_P5;
        f64 ps1 = r_F4;
        r_F8 = ps0;
        r_P8 = ps1;
    }

label_802D0348:
    ctx->pc = 0x802D0348u;
    ctx->fpr[8] = r_F8; ctx->ps1[8] = r_P8;
    // 802D0348: ps_mul  f13, f5, f7
    if (!ppc_fp_available_inline(ctx, 0x802D0348u)) return;
    nps_mul(ctx, 13, 5, 7);

label_802D034C:
    ctx->pc = 0x802D034Cu;
    // 802D034C: ps_msub  f11, f1, f7, f11
    if (!ppc_fp_available_inline(ctx, 0x802D034Cu)) return;
    nps_madd(ctx, 11, 1, 7, 11, true, false);

label_802D0350:
    ctx->pc = 0x802D0350u;
    // 802D0350: ps_mul  f12, f1, f8
    if (!ppc_fp_available_inline(ctx, 0x802D0350u)) return;
    nps_mul(ctx, 12, 1, 8);

label_802D0354:
    ctx->pc = 0x802D0354u;
    // 802D0354: ps_msub  f13, f3, f8, f13
    if (!ppc_fp_available_inline(ctx, 0x802D0354u)) return;
    nps_madd(ctx, 13, 3, 8, 13, true, false);

label_802D0358:
    ctx->pc = 0x802D0358u;
    // 802D0358: ps_msub  f12, f5, f6, f12
    if (!ppc_fp_available_inline(ctx, 0x802D0358u)) return;
    nps_madd(ctx, 12, 5, 6, 12, true, false);

label_802D035C:
    ctx->pc = 0x802D035Cu;
    // 802D035C: ps_mul  f10, f3, f4
    if (!ppc_fp_available_inline(ctx, 0x802D035Cu)) return;
    nps_mul(ctx, 10, 3, 4);

label_802D0360:
    ctx->pc = 0x802D0360u;
    // 802D0360: ps_mul  f9, f0, f5
    if (!ppc_fp_available_inline(ctx, 0x802D0360u)) return;
    nps_mul(ctx, 9, 0, 5);

label_802D0364:
    ctx->pc = 0x802D0364u;
    // 802D0364: ps_mul  f8, f1, f2
    if (!ppc_fp_available_inline(ctx, 0x802D0364u)) return;
    nps_mul(ctx, 8, 1, 2);

label_802D0368:
    ctx->pc = 0x802D0368u;
    // 802D0368: ps_msub  f10, f2, f5, f10
    if (!ppc_fp_available_inline(ctx, 0x802D0368u)) return;
    nps_madd(ctx, 10, 2, 5, 10, true, false);

label_802D036C:
    ctx->pc = 0x802D036Cu;
    // 802D036C: ps_msub  f9, f1, f4, f9
    if (!ppc_fp_available_inline(ctx, 0x802D036Cu)) return;
    nps_madd(ctx, 9, 1, 4, 9, true, false);

label_802D0370:
    ctx->pc = 0x802D0370u;
    // 802D0370: ps_msub  f8, f0, f3, f8
    if (!ppc_fp_available_inline(ctx, 0x802D0370u)) return;
    nps_madd(ctx, 8, 0, 3, 8, true, false);

label_802D0374:
    ctx->pc = 0x802D0374u;
    // 802D0374: ps_mul  f7, f0, f13
    if (!ppc_fp_available_inline(ctx, 0x802D0374u)) return;
    nps_mul(ctx, 7, 0, 13);

label_802D0378:
    ctx->pc = 0x802D0378u;
    // 802D0378: ps_sub  f1, f1, f1
    if (!ppc_fp_available_inline(ctx, 0x802D0378u)) return;
    nps_sub(ctx, 1, 1, 1);

label_802D037C:
    ctx->pc = 0x802D037Cu;
    // 802D037C: ps_madd  f7, f2, f12, f7
    if (!ppc_fp_available_inline(ctx, 0x802D037Cu)) return;
    nps_madd(ctx, 7, 2, 12, 7, false, false);

label_802D0380:
    ctx->pc = 0x802D0380u;
    // 802D0380: ps_madd  f7, f4, f11, f7
    if (!ppc_fp_available_inline(ctx, 0x802D0380u)) return;
    nps_madd(ctx, 7, 4, 11, 7, false, false);

label_802D0384:
    r_CR = ctx->cr; r_CR0 = r_CR >> 28; r_F1 = ctx->fpr[1]; r_F7 = ctx->fpr[7];
    // 802D0384: ps_cmpo0 cr0, f7, f1
    if (!ppc_fp_available_inline(ctx, 0x802D0384u)) return;
    { ctx->cr = ((r_CR & 0x0FFFFFFFu) | (r_CR0 << 28)); ppc_fcmp_fast_(ctx, 0, r_F7, r_F1, true); r_CR = ctx->cr; r_CR0 = r_CR >> 28; }

label_802D0388:
    // 802D0388: bc    4, 2, 0x802D0394
    {
        bool ctr_ok = true;
        bool cr_ok = (((r_CR0 & 0x2u) != 0) == false);
        if (ctr_ok && cr_ok) {
            { ctx->cr = ((r_CR & 0x0FFFFFFFu) | (r_CR0 << 28)); goto label_802D0394; }
        }
    }

label_802D038C:
    ctx->downcount -= 2;
    // 802D038C: li      r3, 0
    r_G3 = (u32)(s32)(0);

label_802D0390:
    r_LR = ctx->lr;
    // 802D0390: blr
    {
        u32 target = r_LR & ~3u;
        bool ctr_ok = true;
        bool cr_ok = true;
        if (ctr_ok && cr_ok) {
            ctx->pc = target;
            { ctx->cr = ((r_CR & 0x0FFFFFFFu) | (r_CR0 << 28)); ctx->gpr[3] = r_G3; return; }
        }
    }

    ctx->cr = ((r_CR & 0x0FFFFFFFu) | (r_CR0 << 28)); ctx->gpr[3] = r_G3;
label_802D0394:
    ctx->pc = 0x802D0394u;
    ctx->downcount -= 21;
    // 802D0394: fres    f0, f7
    if (!ppc_fp_available_inline(ctx, 0x802D0394u)) return;
    { f64 result; if (ppc_fres(ctx, ctx->fpr[7], &result)) ctx->fpr[0] = ctx->ps1[0] = result; }

label_802D0398:
    ctx->pc = 0x802D0398u;
    // 802D0398: psq_st   f1, 12(r4), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D0398u)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(12);
        ppc_psq_store_inline(ctx, 1u, ea, true, 0u, false, 0x802D0398u);
        if (ctx->exception) return;
    }

label_802D039C:
    ctx->pc = 0x802D039Cu;
    // 802D039C: ps_add  f6, f0, f0
    if (!ppc_fp_available_inline(ctx, 0x802D039Cu)) return;
    nps_add(ctx, 6, 0, 0);

label_802D03A0:
    ctx->pc = 0x802D03A0u;
    // 802D03A0: ps_mul  f5, f0, f0
    if (!ppc_fp_available_inline(ctx, 0x802D03A0u)) return;
    nps_mul(ctx, 5, 0, 0);

label_802D03A4:
    ctx->pc = 0x802D03A4u;
    // 802D03A4: psq_st   f1, 28(r4), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D03A4u)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(28);
        ppc_psq_store_inline(ctx, 1u, ea, true, 0u, false, 0x802D03A4u);
        if (ctx->exception) return;
    }

label_802D03A8:
    ctx->pc = 0x802D03A8u;
    // 802D03A8: ps_nmsub  f0, f7, f5, f6
    if (!ppc_fp_available_inline(ctx, 0x802D03A8u)) return;
    nps_madd(ctx, 0, 7, 5, 6, true, true);

label_802D03AC:
    ctx->pc = 0x802D03ACu;
    // 802D03AC: psq_st   f1, 44(r4), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D03ACu)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(44);
        ppc_psq_store_inline(ctx, 1u, ea, true, 0u, false, 0x802D03ACu);
        if (ctx->exception) return;
    }

label_802D03B0:
    ctx->pc = 0x802D03B0u;
    // 802D03B0: ps_muls0  f13, f13, f0
    if (!ppc_fp_available_inline(ctx, 0x802D03B0u)) return;
    nps_muls0(ctx, 13, 13, 0);

label_802D03B4:
    ctx->pc = 0x802D03B4u;
    // 802D03B4: ps_muls0  f12, f12, f0
    if (!ppc_fp_available_inline(ctx, 0x802D03B4u)) return;
    nps_muls0(ctx, 12, 12, 0);

label_802D03B8:
    ctx->pc = 0x802D03B8u;
    // 802D03B8: ps_muls0  f11, f11, f0
    if (!ppc_fp_available_inline(ctx, 0x802D03B8u)) return;
    nps_muls0(ctx, 11, 11, 0);

label_802D03BC:
    ctx->pc = 0x802D03BCu;
    // 802D03BC: psq_st   f13, 0(r4), 0, 0
    if (!ppc_fp_available_inline(ctx, 0x802D03BCu)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(0);
        ppc_psq_store_inline(ctx, 13u, ea, false, 0u, false, 0x802D03BCu);
        if (ctx->exception) return;
    }

label_802D03C0:
    ctx->pc = 0x802D03C0u;
    // 802D03C0: psq_st   f12, 16(r4), 0, 0
    if (!ppc_fp_available_inline(ctx, 0x802D03C0u)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(16);
        ppc_psq_store_inline(ctx, 12u, ea, false, 0u, false, 0x802D03C0u);
        if (ctx->exception) return;
    }

label_802D03C4:
    ctx->pc = 0x802D03C4u;
    // 802D03C4: ps_muls0  f10, f10, f0
    if (!ppc_fp_available_inline(ctx, 0x802D03C4u)) return;
    nps_muls0(ctx, 10, 10, 0);

label_802D03C8:
    ctx->pc = 0x802D03C8u;
    // 802D03C8: ps_muls0  f9, f9, f0
    if (!ppc_fp_available_inline(ctx, 0x802D03C8u)) return;
    nps_muls0(ctx, 9, 9, 0);

label_802D03CC:
    ctx->pc = 0x802D03CCu;
    // 802D03CC: psq_st   f11, 32(r4), 0, 0
    if (!ppc_fp_available_inline(ctx, 0x802D03CCu)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(32);
        ppc_psq_store_inline(ctx, 11u, ea, false, 0u, false, 0x802D03CCu);
        if (ctx->exception) return;
    }

label_802D03D0:
    ctx->pc = 0x802D03D0u;
    // 802D03D0: psq_st   f10, 8(r4), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D03D0u)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(8);
        ppc_psq_store_inline(ctx, 10u, ea, true, 0u, false, 0x802D03D0u);
        if (ctx->exception) return;
    }

label_802D03D4:
    ctx->pc = 0x802D03D4u;
    // 802D03D4: ps_muls0  f8, f8, f0
    if (!ppc_fp_available_inline(ctx, 0x802D03D4u)) return;
    nps_muls0(ctx, 8, 8, 0);

label_802D03D8:
    // 802D03D8: li      r3, 1
    r_G3 = (u32)(s32)(1);

label_802D03DC:
    ctx->pc = 0x802D03DCu;
    ctx->gpr[3] = r_G3;
    // 802D03DC: psq_st   f9, 24(r4), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D03DCu)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(24);
        ppc_psq_store_inline(ctx, 9u, ea, true, 0u, false, 0x802D03DCu);
        if (ctx->exception) return;
    }

label_802D03E0:
    ctx->pc = 0x802D03E0u;
    // 802D03E0: psq_st   f8, 40(r4), 1, 0
    if (!ppc_fp_available_inline(ctx, 0x802D03E0u)) return;
    {
        u32 ea = ctx->gpr[4] + (u32)(s32)(40);
        ppc_psq_store_inline(ctx, 8u, ea, true, 0u, false, 0x802D03E0u);
        if (ctx->exception) return;
    }

label_802D03E4:
    r_LR = ctx->lr;
    // 802D03E4: blr
    {
        u32 target = r_LR & ~3u;
        bool ctr_ok = true;
        bool cr_ok = true;
        if (ctr_ok && cr_ok) {
            ctx->pc = target;
            return;
        }
    }

    ctx->pc = 0x802D03E8u;
}


/* ---- c16n (Opus): PSMTXInvXpose in host locals ------------------------------------------------------------
   func_802D0320_nopc above runs the paired-single ops (nps_*, nimbus_fp_inline.h) through CPUState: every op loads
   its operands from ctx->fpr/ps1 and stores the result, FPRF and the psq accesses re-check GQR/HID2 each time.
   This is the same statement sequence on locals: same operations in the same order on the same types (so the same
   results under the host's MXCSR, which follows FPSCR RN/NI), the same FPRF/FPCC updates, the same ppc_fres call
   (FPSCR synced around it), the same psq conversions (sagas_psq_f32 / sagas_psq_store_value, GQR0 type 0 only).
   It writes nothing until the compare is known not to involve a NaN (ppc_fcmp_slow would then run): a NaN there
   returns 0 and nopc runs from the start. Preconditions as nopc's (checked by the caller) plus GQR0 load and
   store type 0 (float). */
static inline __attribute__((always_inline)) void nix_wp(f64 a0, f64 a1, f64* d0, f64* d1, u32* fprf) {
    nimbus_fp_store_pair_values(a0, a1, d0, d1, fprf);
}
#define NIX_MUL(D, A, C) do { const f64 c0_ = nimbus_fp_round_multiplier(C##0), c1_ = nimbus_fp_round_multiplier(C##1); \
    nix_wp(nimbus_fp_lane2(A##0, C##0, A##0 * c0_), nimbus_fp_lane2(A##1, C##1, A##1 * c1_), &D##0, &D##1, &fprf); } while (0)
#define NIX_MULS0(D, A, C) do { const f64 s_ = nimbus_fp_round_multiplier(C##0); \
    nix_wp(nimbus_fp_lane2(A##0, C##0, A##0 * s_), nimbus_fp_lane2(A##1, C##0, A##1 * s_), &D##0, &D##1, &fprf); } while (0)
#define NIX_SUB(D, A, B) nix_wp(nimbus_fp_lane2(A##0, B##0, A##0 - B##0), nimbus_fp_lane2(A##1, B##1, A##1 - B##1), &D##0, &D##1, &fprf)
#define NIX_ADD(D, A, B) nix_wp(nimbus_fp_lane2(A##0, B##0, A##0 + B##0), nimbus_fp_lane2(A##1, B##1, A##1 + B##1), &D##0, &D##1, &fprf)
static inline __attribute__((always_inline)) f64 nix_fmav(u32 fpscr, f64 a, f64 c, f64 addend) {
    return nimbus_fp_fma_single_value(fpscr, a, c, addend);
}
#define NIX_MADD(D, A, C, B, SUB, NEG) do {                                                                    \
    f64 p0_ = nix_fmav(fpscr, A##0, C##0, (SUB) ? -B##0 : B##0), p1_ = nix_fmav(fpscr, A##1, C##1, (SUB) ? -B##1 : B##1); \
    p0_ = nimbus_fp_lane3(A##0, B##0, C##0, p0_); p1_ = nimbus_fp_lane3(A##1, B##1, C##1, p1_);       \
    if (NEG) { p0_ = (f64)(f32)p0_; p1_ = (f64)(f32)p1_; if (!isnan(p0_)) p0_ = -p0_; if (!isnan(p1_)) p1_ = -p1_; } \
    nix_wp(p0_, p1_, &D##0, &D##1, &fprf); } while (0)
static __attribute__((noinline)) int nix_802D0320(CPUState* ctx) {
    const u32 r3 = ctx->gpr[3], r4 = ctx->gpr[4];
    u32 fpscr = ctx->fpscr, fprf;
    f64 f00, f01, f10, f11, f20, f21, f30, f31, f40, f41, f50, f51, f60, f61, f70, f71, f80, f81;
    f64 f90, f91, fa0, fa1, fb0, fb1, fc0, fc1, fd0, fd1;
    f00 = sagas_psq_load_value(ctx, r3 + 0, 0, 0);  f01 = 1.0;
    f10 = sagas_psq_load_value(ctx, r3 + 4, 0, 0);  f11 = sagas_psq_load_value(ctx, r3 + 8, 0, 0);
    f20 = sagas_psq_load_value(ctx, r3 + 16, 0, 0); f21 = 1.0;
    f60 = f11; f61 = f00;                                                    /* ps_merge10 f6, f1, f0 */
    f30 = sagas_psq_load_value(ctx, r3 + 20, 0, 0); f31 = sagas_psq_load_value(ctx, r3 + 24, 0, 0);
    f40 = sagas_psq_load_value(ctx, r3 + 32, 0, 0); f41 = 1.0;
    f70 = f31; f71 = f20;                                                    /* ps_merge10 f7, f3, f2 */
    f50 = sagas_psq_load_value(ctx, r3 + 36, 0, 0); f51 = sagas_psq_load_value(ctx, r3 + 40, 0, 0);
    NIX_MUL(fb, f3, f6);
    f80 = f51; f81 = f40;                                                    /* ps_merge10 f8, f5, f4 */
    NIX_MUL(fd, f5, f7);
    NIX_MADD(fb, f1, f7, fb, 1, 0);
    NIX_MUL(fc, f1, f8);
    NIX_MADD(fd, f3, f8, fd, 1, 0);
    NIX_MADD(fc, f5, f6, fc, 1, 0);
    NIX_MUL(fa, f3, f4);
    NIX_MUL(f9, f0, f5);
    NIX_MUL(f8, f1, f2);
    NIX_MADD(fa, f2, f5, fa, 1, 0);
    NIX_MADD(f9, f1, f4, f9, 1, 0);
    NIX_MADD(f8, f0, f3, f8, 1, 0);
    NIX_MUL(f7, f0, fd);
    NIX_SUB(f1, f1, f1);
    NIX_MADD(f7, f2, fc, f7, 0, 0);
    NIX_MADD(f7, f4, fb, f7, 0, 0);
    fpscr = (fpscr & ~(0x1Fu << 12)) | (fprf << 12);
    /* ps_cmpo0 cr0, f7, f1 (ppc_fcmp_fast_; a NaN operand would take ppc_fcmp_slow: let nopc do it all) */
    if (f70 != f70 || f10 != f10) return 0;
    const u32 cmp = f70 < f10 ? 8u : f70 > f10 ? 4u : 2u;
    fpscr = (fpscr & ~(0xFu << 12)) | (cmp << 12);
    ctx->cr = (ctx->cr & 0x0FFFFFFFu) | (cmp << 28);
    s64 dc = ctx->downcount - 27;
    u32 rv;
    if (cmp == 2u) { dc -= 2; rv = 0; ctx->fpscr = fpscr; }
    else {
        dc -= 21;
        { f64 res; ctx->fpscr = fpscr; if (ppc_fres(ctx, f70, &res)) f00 = f01 = res; fpscr = ctx->fpscr; }
        sagas_psq_store_value(ctx, r4 + 12, 0, 0, f10);
        NIX_ADD(f6, f0, f0);
        NIX_MUL(f5, f0, f0);
        sagas_psq_store_value(ctx, r4 + 28, 0, 0, f10);
        NIX_MADD(f0, f7, f5, f6, 1, 1);
        sagas_psq_store_value(ctx, r4 + 44, 0, 0, f10);
        NIX_MULS0(fd, fd, f0);
        NIX_MULS0(fc, fc, f0);
        NIX_MULS0(fb, fb, f0);
        sagas_psq_store_value(ctx, r4 + 0, 0, 0, fd0);  sagas_psq_store_value(ctx, r4 + 4, 0, 0, fd1);
        sagas_psq_store_value(ctx, r4 + 16, 0, 0, fc0); sagas_psq_store_value(ctx, r4 + 20, 0, 0, fc1);
        NIX_MULS0(fa, fa, f0);
        NIX_MULS0(f9, f9, f0);
        sagas_psq_store_value(ctx, r4 + 32, 0, 0, fb0); sagas_psq_store_value(ctx, r4 + 36, 0, 0, fb1);
        sagas_psq_store_value(ctx, r4 + 8, 0, 0, fa0);
        NIX_MULS0(f8, f8, f0);
        rv = 1;
        sagas_psq_store_value(ctx, r4 + 24, 0, 0, f90);
        sagas_psq_store_value(ctx, r4 + 40, 0, 0, f80);
        ctx->fpscr = (fpscr & ~(0x1Fu << 12)) | (fprf << 12);
    }
    ctx->fpr[0] = f00; ctx->ps1[0] = f01; ctx->fpr[1] = f10; ctx->ps1[1] = f11; ctx->fpr[2] = f20; ctx->ps1[2] = f21;
    ctx->fpr[3] = f30; ctx->ps1[3] = f31; ctx->fpr[4] = f40; ctx->ps1[4] = f41; ctx->fpr[5] = f50; ctx->ps1[5] = f51;
    ctx->fpr[6] = f60; ctx->ps1[6] = f61; ctx->fpr[7] = f70; ctx->ps1[7] = f71; ctx->fpr[8] = f80; ctx->ps1[8] = f81;
    ctx->fpr[9] = f90; ctx->ps1[9] = f91; ctx->fpr[10] = fa0; ctx->ps1[10] = fa1; ctx->fpr[11] = fb0; ctx->ps1[11] = fb1;
    ctx->fpr[12] = fc0; ctx->ps1[12] = fc1; ctx->fpr[13] = fd0; ctx->ps1[13] = fd1;
    ctx->gpr[3] = rv; ctx->pc = ctx->lr & ~3u; ctx->downcount = dc;
    return 1;
}
#undef NIX_MUL
#undef NIX_MULS0
#undef NIX_SUB
#undef NIX_ADD
#undef NIX_MADD

void func_802D0320(CPUState* ctx) {
    if (__builtin_expect(!sagas_fp_fast, 0)) { func_802D0320_orig(ctx); return; }   /* fpfast: ver */
    if (ctx->pc == 0x802D0320u && !ctx->exception && (ctx->fpscr & 0xF8u) == 0u && (ctx->msr & 0x00002000u) &&
        (ctx->hid2 & (PPC_HID2_PSE | PPC_HID2_LSQE)) == (PPC_HID2_PSE | PPC_HID2_LSQE) &&
        nim_psq_ok(ctx, ctx->gpr[3], (ctx->gqr[0] >> 16) & 7u) && nim_psq_ok(ctx, ctx->gpr[4], ctx->gqr[0] & 7u)) {
        if ((ctx->gqr[0] & 0x00070007u) == 0 && __builtin_expect(nix_802D0320(ctx), 1)) return;   /* c16n */
        func_802D0320_nopc(ctx); return;
    }
    func_802D0320_cg(ctx);
}
