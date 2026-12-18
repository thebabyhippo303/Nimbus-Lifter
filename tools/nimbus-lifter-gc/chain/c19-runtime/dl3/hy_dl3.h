/* Copyright (c) 2026 The Nimbus Project. All rights reserved.
 * hy_dl3.h - Nimbus dl3 (2026-10-28): dl2 (dl2/hy_dl2.h) plus lean leaf calls and per-site memos of run_to_token's
 * first callee lookup. Included by the rewritten matched-C sources (c16-inline-overlay/dl3/src/, tools/dgx/mk_c18i.py)
 * after tw_prelude.h and by the bridge (dcsite/bridge_fcontext_dl3.c), which defines the functions out of line.
 * Every function makes exactly the guest-visible changes the dl2 path made:
 *   gen   as dl2; its slow path (the callee is refused in place, e.g. it can reach a yield point) is the bridge's
 *         exact hy_call_core + call_hook, with the site's memo of the first callee run_to_token looks up;
 *   leaf  a static generated callee that cannot observe the call bookkeeping (mk_c18i.py: no call, loop, downcount
 *         test, special register or non-stack memory): dl2's decisions, without hy_depth / sagas_dc_depth / the
 *         downcount slice around it; CHARGE > 0 = a lone blr, whose whole effect is that cycle charge;
 *   ind   a callee from a pointer: dl2's hy_call_core + call_hook, with the site's memo of the first lookup.
 */
#ifndef HY_DL3_H
#define HY_DL3_H
/* run_to_token's first callee for this site: sagas_dc_generated(t) as it was at table version ver (a pure function of
   pc and sagas_dc_ver, as sagas_dc_generated's own cache assumes) */
typedef struct { u32 t; u32 ver; void (*fn)(CPUState*); } hy_rt_site_t;
typedef struct { u32 ver; u32 ok; hy_rt_site_t slow; } hy_dl_site_t;
void hy_dl2_gen_v(CPUState* ctx, u32 target, void (*gen)(CPUState*), hy_dl_site_t* s, int nint, const u32* iargs, int nflt, const f64* fargs);
u32  hy_dl2_gen_i(CPUState* ctx, u32 target, void (*gen)(CPUState*), hy_dl_site_t* s, int nint, const u32* iargs, int nflt, const f64* fargs);
u64  hy_dl2_gen_l(CPUState* ctx, u32 target, void (*gen)(CPUState*), hy_dl_site_t* s, int nint, const u32* iargs, int nflt, const f64* fargs);
f64  hy_dl2_gen_f(CPUState* ctx, u32 target, void (*gen)(CPUState*), hy_dl_site_t* s, int nint, const u32* iargs, int nflt, const f64* fargs);
void hy_dl2_hy_v(CPUState* ctx, u32 target, int (*repl)(CPUState*), unsigned idx, int hc, int nint, const u32* iargs, int nflt, const f64* fargs);
u32  hy_dl2_hy_i(CPUState* ctx, u32 target, int (*repl)(CPUState*), unsigned idx, int hc, int nint, const u32* iargs, int nflt, const f64* fargs);
u64  hy_dl2_hy_l(CPUState* ctx, u32 target, int (*repl)(CPUState*), unsigned idx, int hc, int nint, const u32* iargs, int nflt, const f64* fargs);
f64  hy_dl2_hy_f(CPUState* ctx, u32 target, int (*repl)(CPUState*), unsigned idx, int hc, int nint, const u32* iargs, int nflt, const f64* fargs);
void hy_dl3_leaf_v(CPUState* ctx, u32 target, void (*gen)(CPUState*), int charge, hy_dl_site_t* s, int nint, const u32* iargs, int nflt, const f64* fargs);
u32  hy_dl3_leaf_i(CPUState* ctx, u32 target, void (*gen)(CPUState*), int charge, hy_dl_site_t* s, int nint, const u32* iargs, int nflt, const f64* fargs);
u64  hy_dl3_leaf_l(CPUState* ctx, u32 target, void (*gen)(CPUState*), int charge, hy_dl_site_t* s, int nint, const u32* iargs, int nflt, const f64* fargs);
f64  hy_dl3_leaf_f(CPUState* ctx, u32 target, void (*gen)(CPUState*), int charge, hy_dl_site_t* s, int nint, const u32* iargs, int nflt, const f64* fargs);
void hy_dl3_ind_v(CPUState* ctx, hy_rt_site_t* s, u32 target, int nint, const u32* iargs, int nflt, const f64* fargs);
u32  hy_dl3_ind_i(CPUState* ctx, hy_rt_site_t* s, u32 target, int nint, const u32* iargs, int nflt, const f64* fargs);
u64  hy_dl3_ind_l(CPUState* ctx, hy_rt_site_t* s, u32 target, int nint, const u32* iargs, int nflt, const f64* fargs);
f64  hy_dl3_ind_f(CPUState* ctx, hy_rt_site_t* s, u32 target, int nint, const u32* iargs, int nflt, const f64* fargs);
/* site forms written by mk_c18h.py / mk_c18i.py; the original argument list follows verbatim (a compound literal holds
   commas) */
#define HY_DL2_GEN_v(ctx, T, GEN, ...) ({ static hy_dl_site_t hy_dl_s__; hy_dl2_gen_v((ctx), (T), (GEN), &hy_dl_s__, __VA_ARGS__); })
#define HY_DL2_GEN_i(ctx, T, GEN, ...) ({ static hy_dl_site_t hy_dl_s__; hy_dl2_gen_i((ctx), (T), (GEN), &hy_dl_s__, __VA_ARGS__); })
#define HY_DL2_GEN_l(ctx, T, GEN, ...) ({ static hy_dl_site_t hy_dl_s__; hy_dl2_gen_l((ctx), (T), (GEN), &hy_dl_s__, __VA_ARGS__); })
#define HY_DL2_GEN_f(ctx, T, GEN, ...) ({ static hy_dl_site_t hy_dl_s__; hy_dl2_gen_f((ctx), (T), (GEN), &hy_dl_s__, __VA_ARGS__); })
#define HY_DL2_HY_v(ctx, T, HY, IDX, HC, ...) hy_dl2_hy_v((ctx), (T), (HY), (IDX), (HC), __VA_ARGS__)
#define HY_DL2_HY_i(ctx, T, HY, IDX, HC, ...) hy_dl2_hy_i((ctx), (T), (HY), (IDX), (HC), __VA_ARGS__)
#define HY_DL2_HY_l(ctx, T, HY, IDX, HC, ...) hy_dl2_hy_l((ctx), (T), (HY), (IDX), (HC), __VA_ARGS__)
#define HY_DL2_HY_f(ctx, T, HY, IDX, HC, ...) hy_dl2_hy_f((ctx), (T), (HY), (IDX), (HC), __VA_ARGS__)
#define HY_DL3_LEAF_v(ctx, T, GEN, CH, ...) ({ static hy_dl_site_t hy_dl_s__; hy_dl3_leaf_v((ctx), (T), (GEN), (CH), &hy_dl_s__, __VA_ARGS__); })
#define HY_DL3_LEAF_i(ctx, T, GEN, CH, ...) ({ static hy_dl_site_t hy_dl_s__; hy_dl3_leaf_i((ctx), (T), (GEN), (CH), &hy_dl_s__, __VA_ARGS__); })
#define HY_DL3_LEAF_l(ctx, T, GEN, CH, ...) ({ static hy_dl_site_t hy_dl_s__; hy_dl3_leaf_l((ctx), (T), (GEN), (CH), &hy_dl_s__, __VA_ARGS__); })
#define HY_DL3_LEAF_f(ctx, T, GEN, CH, ...) ({ static hy_dl_site_t hy_dl_s__; hy_dl3_leaf_f((ctx), (T), (GEN), (CH), &hy_dl_s__, __VA_ARGS__); })
#define HY_DL3_IND_v(ctx, ...) ({ static hy_rt_site_t hy_ind_s__; hy_dl3_ind_v((ctx), &hy_ind_s__, __VA_ARGS__); })
#define HY_DL3_IND_i(ctx, ...) ({ static hy_rt_site_t hy_ind_s__; hy_dl3_ind_i((ctx), &hy_ind_s__, __VA_ARGS__); })
#define HY_DL3_IND_l(ctx, ...) ({ static hy_rt_site_t hy_ind_s__; hy_dl3_ind_l((ctx), &hy_ind_s__, __VA_ARGS__); })
#define HY_DL3_IND_f(ctx, ...) ({ static hy_rt_site_t hy_ind_s__; hy_dl3_ind_f((ctx), &hy_ind_s__, __VA_ARGS__); })
#endif
