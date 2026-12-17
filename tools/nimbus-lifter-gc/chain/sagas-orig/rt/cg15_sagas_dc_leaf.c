/* core-opt dcx: in-place calls of leaf hybrid replacements (see sagas_dc.h). */
#include <stdlib.h>
#include <string.h>
#define SD_WORDS ((DOLRECOMP_LOOKUP_PAGES << DOLRECOMP_LOOKUP_PAGE_SHIFT) >> 2)
unsigned char sagas_dc_leaf[SD_WORDS];
extern const unsigned hy_repl_count;
extern const u32 hy_repl_addrs[];
extern const unsigned char sagas_hybrid_has_calls[];
/* the tree TUs only see generated.h's stub dolrecomp_dispatch_replacement() (returns 0); the
   dispatcher runs the real replacement switch first, which is all a leaf call needs */
int sagas_dispatch(CPUState* ctx, u32 address);
int sagas_hybrid_dc_call(CPUState* ctx, u32 pc);  /* core-opt bridge: direct table call */
__attribute__((constructor)) static void sagas_dc_leaf_init(void) {
    /* the hybrid bridge's yield points always go through the dispatcher */
    static const u32 yield[] = @NIMBUS_YIELDS@;
    if (getenv("SAGAS_DC_LEAF") && *getenv("SAGAS_DC_LEAF") == '0') return;
    for (unsigned i = 0; i < hy_repl_count; i++) {
        u32 a = hy_repl_addrs[i], w = (a - DOLRECOMP_LOOKUP_BASE) >> 2;
        if ((a & 3u) || w >= SD_WORDS) continue;  /* opt4b: replacements with guest calls too (bridge decides) */
        int y = 0; for (unsigned k = 0; k < sizeof yield / sizeof yield[0]; k++) y |= yield[k] == a;
        if (!y) sagas_dc_leaf[w] = 1;
    }
}
int sagas_cg_inline = 1;
__attribute__((constructor)) static void sagas_cg_inline_init(void) {
    const char* e = getenv("SAGAS_CG_INLINE");
    if (e && e[0] == '0') sagas_cg_inline = 0;
}
int sagas_dc_leaf_call(CPUState* ctx, u32 target, u32 ret) {
    if (sagas_dc_depth >= SAGAS_DC_MAX_DEPTH || ctx->downcount <= -(s64)SAGAS_DC_BUDGET) return 0;
    s64 before = ctx->downcount;
    ctx->downcount = 0;
    sagas_dc_depth++;
    int ran = sagas_hybrid_dc_call(ctx, target);
    sagas_dc_depth--;
    ctx->downcount += before;
    if (!ran) { ctx->pc = target; return 0; }
    return ctx->pc == ret && !ctx->exception && ctx->downcount > -(s64)SAGAS_DC_BUDGET;
}
/* core-opt cg13: direct matched-C calls (sagas_dc.h sagas_dc_try). The bridge fills the table once the
   replacements are enabled (sagas_dc_hy_fill): leaves always, replacements with guest calls only when
   it runs them in place (strands), never the yield points. */
unsigned short sagas_dc_hy[SD_WORDS];
extern unsigned char hy_enabled[];
extern int (*const hy_fn_table[])(CPUState*);
extern int hy_depth;
__attribute__((visibility("default"))) void sagas_dc_hy_fill(int with_calls) {
    static const u32 yield[] = @NIMBUS_YIELDS@;
    const char* e = getenv("SAGAS_DC_HY");
    memset(sagas_dc_hy, 0, sizeof sagas_dc_hy);
    if (e && *e == '0') return;
    for (unsigned i = 0; i < hy_repl_count && i < 0x7FFFu; i++) {
        u32 a = hy_repl_addrs[i], w = (a - DOLRECOMP_LOOKUP_BASE) >> 2;
        if ((a & 3u) || w >= SD_WORDS || !hy_enabled[i] || !sagas_dc_leaf[w]) continue;
        int y = 0; for (unsigned k = 0; k < sizeof yield / sizeof yield[0]; k++) y |= yield[k] == a;
        if (y) continue;
        if (sagas_hybrid_has_calls[i] && !with_calls) continue;
        sagas_dc_hy[w] = (unsigned short)((i + 1) | (sagas_hybrid_has_calls[i] ? 0x8000u : 0));
    }
}
/* same contract as sagas_dc_leaf_call -> sagas_hybrid_dc_call for an enabled replacement */
__attribute__((noinline)) int sagas_dc_hy_call(CPUState* ctx, u32 target, unsigned h, u32 ret) {
    if (sagas_dc_depth >= SAGAS_DC_MAX_DEPTH || ctx->downcount <= -(s64)SAGAS_DC_BUDGET) return 0;
    if ((h & 0x8000u) && hy_depth >= 8) return 0;
    s64 before = ctx->downcount;
    ctx->downcount = 0;
    sagas_dc_depth++;
    ctx->pc = target;
    int ran = hy_fn_table[(h & 0x7FFFu) - 1](ctx) || sagas_dispatch(ctx, target);
    sagas_dc_depth--;
    ctx->downcount += before;
    if (!ran) { ctx->pc = target; return 0; }
    return ctx->pc == ret && !ctx->exception && ctx->downcount > -(s64)SAGAS_DC_BUDGET;
}
/* core-opt cg13 (#4): the generated function the dispatcher would run for pc when nothing else claims it
   (sagas_dc_allow: generated, not replaced, not HLE'd); NULL otherwise. The bridge's call_hook calls it
   directly instead of going through sagas_dispatch for every guest callee of matched C. */
__attribute__((visibility("default"))) void (*sagas_dc_generated(u32 pc))(CPUState*) {
    static struct { u32 pc; void (*fn)(CPUState*); } cache[8192];
    const u32 w = (pc - DOLRECOMP_LOOKUP_BASE) >> 2;
    if ((pc & 3u) || w >= SD_WORDS || !sagas_dc_allow[w]) return 0;
    const unsigned k = w & 8191u;
    if (cache[k].pc != pc || !cache[k].fn) { cache[k].fn = dolrecomp_find_original(pc); cache[k].pc = pc; }
    return cache[k].fn;
}
/* inc-fp: inline FP fast paths on (host: FPSCR status off) */
int sagas_fp_fast;
/* opt4: the standalone host maps guest RAM at this address (cpu/cpu.h SAGAS_FIXED_RAM_BASE) */
const unsigned long long sagas_fixed_ram_base = SAGAS_FIXED_RAM_BASE;
/* opt5: shared GX gather-pipe buffer (cpu/cpu.h SAGAS_GP_TRY); the host flushes it */
unsigned char sagas_gp_buf[SAGAS_GP_CAP + 8];
unsigned sagas_gp_n;
int sagas_gp_direct;
unsigned char* sagas_vmem;
const unsigned sagas_gp_cap = SAGAS_GP_CAP;
/* inc-opt7 fastmem runtime symbols, appended to the tree's sagas_dc_leaf.c (tools/cg). The host
   maps guest memory at sagas_fastmem_base and redirects faults through the cg_extable entries. */
char sagas_fm_dep;
const unsigned long long sagas_fastmem_base = 0x7C0000000000ull;
extern const int __start_cg_extable[] __attribute__((weak, visibility("hidden")));
extern const int __stop_cg_extable[] __attribute__((weak, visibility("hidden")));
/* entries: pairs of self-relative int32 (faulting instruction, slow-path label) */
const int* sagas_fastmem_extable(const int** end) { *end = __stop_cg_extable; return __start_cg_extable; }

/* tools/cg/callproto.py runtime */
/* indirect-call inline cache miss: the generated function the dispatcher runs for target
   (sagas_dispatch: sd_fn[w], built from and checked against dolrecomp_find_original) */
void (*cp_icall_miss(u32 target, cp_ic_t* ic))(CPUState*) {
    DolRecompFunction fn = dolrecomp_find_original(target);
    ic->t = target; ic->f = fn;
    return fn;
}
int cp_icall_do(CPUState* ctx, u32 target, u32 ret, cp_ic_t* ic) { return cp_icall_body(ctx, target, ret, ic); }

#ifdef CG_ADAPTIVE_BUDGET
/* Nimbus adaptive budget: default = the constant 4096, so a host that never writes it behaves like C14SB */
__attribute__((visibility("default"))) int64_t sagas_cg_budget = 4096;
#endif
/* core-opt cg15: PPCSync (sc) HLE hook, set by the standalone host (func_80169970.c) */
__attribute__((visibility("default"))) int (*sagas_sc_hle)(CPUState* ctx, u32 cia);
