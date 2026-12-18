#!/usr/bin/env python3
"""nrmmtx_native.py TREE: native fast path for 802E5D38 GXLoadNrmMtxImm (named by Dolphin's signature DB; ~0.9% of
the CPU thread in Arrival), in the style of nim_fast_802E5CE8 (GXLoadPosMtxImm). Guest code:
  r5 = r4*3 + 1024; stb 16 -> WGPIPE; stwu (r5 | 0x00080000) -> WGPIPE (r4 = 0xCC008000)
  psq_l f5,0(r3) / lfs f4,8 / psq_l f3,16 / lfs f2,24 / psq_l f1,32 / lfs f0,40 ; the same 9 words -> WGPIPE
Exact under the same guards as the Pos path (FP available, PSE+LSQE, GQR0 float, 4-aligned RAM source, every word
zero or normal so psq_l/lfs -> psq_st/stfs is the identity on the bits; gather-pipe buffer direct with room);
anything else runs the generated code. lfs fills ps0 and ps1 (paired-single mode)."""
import re, sys
tree = sys.argv[1]; p = f'{tree}/funcs/func_802E5D38.c'; s = open(p).read()
if 'nim_fast_802E5D38' in s: print('already patched'); sys.exit(0)
assert s.count('void func_802E5D38(CPUState* ctx) {') == 1
s = s.replace('void func_802E5D38(CPUState* ctx) {', 'static inline __attribute__((always_inline)) void func_802E5D38_cg(CPUState* ctx) {', 1)
s += r'''
/* nrmmtx_native.py: 802E5D38 GXLoadNrmMtxImm fast path (see the tool's docstring) */
#ifndef SAGAS_FM_BASE
#define N5D38P(a) (SAGAS_FIXED_RAM + ppc_ram_offset(a))
#else
#define N5D38P(a) ((u8*)(uintptr_t)(SAGAS_FM_BASE + (u64)(a)))
#endif
static inline __attribute__((always_inline)) u32 n5d38_ld32(u32 a) { u32 v; memcpy(&v, N5D38P(a), 4); return __builtin_bswap32(v); }
static inline __attribute__((always_inline)) int n5d38_ram(u32 a, u32 n) { const u32 off = (a & 0xBFFFFFFFu) - 0x80000000u; return a >= 0x80000000u && off <= 0x01800000u - n; }
static inline __attribute__((always_inline)) int n5d38_okbits(u32 b) { const u32 e = b & 0x7F800000u; return e != 0x7F800000u && (e != 0 || (b & 0x7FFFFFFFu) == 0); }
static inline __attribute__((always_inline)) f64 n5d38_f(u32 b) { f32 f; memcpy(&f, &b, 4); return (f64)f; }
static __attribute__((noinline)) int nim_fast_802E5D38(CPUState* ctx) {
    if (ctx->pc != 0x802E5D38u) return 0;
    if (ctx->exception || !(ctx->msr & 0x00002000u)) return 0;
    if ((ctx->hid2 & (PPC_HID2_PSE | PPC_HID2_LSQE)) != (PPC_HID2_PSE | PPC_HID2_LSQE)) return 0;
    if (((ctx->gqr[0] >> 16) & 7u) != 0 || (ctx->gqr[0] & 7u) != 0) return 0;
    const u32 src = ctx->gpr[3];
    if ((src & 3u) || !n5d38_ram(src, 44u)) return 0;
    if (!sagas_gp_direct || sagas_gp_n > SAGAS_GP_CAP - 41u) return 0;
    static const unsigned char idx[9] = {0, 1, 2, 4, 5, 6, 8, 9, 10};
    u32 w[11];
    for (int k = 0; k < 11; k++) { if (k == 3 || k == 7) continue; w[k] = n5d38_ld32(src + 4u * k); if (!n5d38_okbits(w[k])) return 0; }
    unsigned char* d = sagas_gp_buf + sagas_gp_n;
    const u32 r5 = ctx->gpr[4] * 3u + 1024u, g0 = r5 | 0x00080000u;
    d[0] = 16; { const u32 be = __builtin_bswap32(g0); memcpy(d + 1, &be, 4); }
    for (int k = 0; k < 9; k++) { const u32 be = __builtin_bswap32(w[idx[k]]); memcpy(d + 5 + 4 * k, &be, 4); }
    sagas_gp_n += 41u;
    ctx->fpr[5] = n5d38_f(w[0]); ctx->ps1[5] = n5d38_f(w[1]);
    ctx->fpr[4] = ctx->ps1[4] = n5d38_f(w[2]);
    ctx->fpr[3] = n5d38_f(w[4]); ctx->ps1[3] = n5d38_f(w[5]);
    ctx->fpr[2] = ctx->ps1[2] = n5d38_f(w[6]);
    ctx->fpr[1] = n5d38_f(w[8]); ctx->ps1[1] = n5d38_f(w[9]);
    ctx->fpr[0] = ctx->ps1[0] = n5d38_f(w[10]);
    ctx->gpr[0] = g0; ctx->gpr[4] = 0xCC008000u; ctx->gpr[5] = r5;
    ctx->downcount -= 22; ctx->pc = ctx->lr & ~3u;
    return 1;
}
void func_802E5D38(CPUState* ctx) {
    if (__builtin_expect(nim_fast_802E5D38(ctx), 1)) return;
    func_802E5D38_cg(ctx);
}
'''
open(p, 'w').write(s); print('patched', p)
