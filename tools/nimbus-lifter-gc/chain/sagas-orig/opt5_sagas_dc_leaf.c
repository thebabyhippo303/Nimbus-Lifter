/* core-opt dcx: in-place calls of leaf hybrid replacements (see sagas_dc.h). */
#include <stdlib.h>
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
/* inc-fp: inline FP fast paths on (host: FPSCR status off) */
int sagas_fp_fast;
/* opt4: the standalone host maps guest RAM at this address (cpu/cpu.h SAGAS_FIXED_RAM_BASE) */
const unsigned long long sagas_fixed_ram_base = SAGAS_FIXED_RAM_BASE;
/* opt5: shared GX gather-pipe buffer (cpu/cpu.h SAGAS_GP_TRY); the host flushes it */
unsigned char sagas_gp_buf[SAGAS_GP_CAP + 8];
unsigned sagas_gp_n;
int sagas_gp_direct;
const unsigned sagas_gp_cap = SAGAS_GP_CAP;
