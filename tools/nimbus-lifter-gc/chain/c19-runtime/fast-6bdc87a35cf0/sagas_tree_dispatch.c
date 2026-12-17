#pragma GCC visibility push(default)
/* sagas_tree_dispatch.c - the only translation unit outside the function batches that sees
 * the tree's generated.h. It turns DolRecomp's static-inline dolrecomp_call() into the
 * sagas_dispatch() symbol the runtime core links against (core/include/sagas/dispatch.h).
 * SAGAS_TREE_ID / SAGAS_TREE_FUNCTIONS are set by CMake (cmake/SagasTree.cmake).
 * In a hybrid build (cmake/SagasHybrid.cmake) this file is compiled with
 * DOLRECOMP_ENABLE_REPLACEMENTS, so dolrecomp_call() consults the build's replacements.c switch
 * (store-D matched C) before the generated function table, and SAGAS_HYBRID_ID names the build.
 *
 * sagas_port (cpu_perf): sagas_dispatch() is dolrecomp_call() with two lookups made O(1):
 *  - the generated function: dolrecomp_find_original() walks the page's run list; here a table
 *    built once from the same run tables maps every word address of the lookup range to its
 *    function (u16 index into dolrecomp_run_chunks, 1.5 MB);
 *  - hybrid builds: the replacement switch (a ~4,800-case binary search) is only entered for
 *    addresses in hy_repl_addrs[] (a bitmap), since it returns 0 for every other address.
 * The order of the checks (replacement, host call, generated function, then the physical-address
 * alias) and every side effect are those of dolrecomp_call(); SAGAS_DISPATCH_ORIGINAL=1 in the
 * environment switches back to dolrecomp_call() itself (A/B checks).
 */
#include "lookup.h"
#include <stdlib.h>

#ifndef SAGAS_TREE_ID
#define SAGAS_TREE_ID "unknown"
#endif
#ifndef SAGAS_TREE_FUNCTIONS
#define SAGAS_TREE_FUNCTIONS 0
#endif

#define SD_WORDS ((DOLRECOMP_LOOKUP_PAGES << DOLRECOMP_LOOKUP_PAGE_SHIFT) >> 2)
static unsigned short sd_fn[SD_WORDS];      /* run_chunks index + 1, 0 = no function */
static int sd_state;                        /* 0 not built, 1 table, 2 original dolrecomp_call */
#if defined(DOLRECOMP_ENABLE_REPLACEMENTS)
extern const unsigned hy_repl_count;
extern const u32 hy_repl_addrs[];
static unsigned char sd_repl[(SD_WORDS + 7) / 8];   /* hy_repl_addrs[] inside the table range */
#endif

/* the run tables index dolrecomp_run_chunks with u16 here */
static inline int sd_chunks_fit_u16(void) {
    return sizeof dolrecomp_run_chunks / sizeof dolrecomp_run_chunks[0] < 0xFFFFu;
}

/* cpu_perf: direct calls between generated functions (core/tree/sagas_dc.h). The byte for a word is
   1 when a transformed `bl` to that address may call the generated function in place: direct calls on,
   a generated function starts there, and it is neither HLE'd nor replaced by store-D matched C. */
unsigned char sagas_dc_allow[SD_WORDS];
unsigned char sagas_llvm_native_allow[SD_WORDS];
unsigned sagas_dc_depth;
void (*sagas_dc_hook)(CPUState* ctx, u32 target);
static int sd_dc_on = -1;                   /* -1: env SAGAS_DIRECT_CALLS decides (default off) */
static u32 sd_dc_excl[512];
static unsigned sd_dc_nexcl;
static void sd_dc_fill(void);
void sagas_dispatch_direct_calls(int on);
void sagas_dispatch_direct_calls(int on) { sd_dc_on = on ? 1 : 0; if (sd_state == 1) sd_dc_fill(); }
void sagas_dispatch_no_direct(u32 address);
void sagas_dispatch_no_direct(u32 address) {   /* HLE entry points (the chassis registers them) */
    if (sd_dc_nexcl < sizeof sd_dc_excl / sizeof sd_dc_excl[0]) sd_dc_excl[sd_dc_nexcl++] = address;
    if (sd_state == 1) sd_dc_fill();
}
int sagas_dispatch_direct_calls_on(void);
int sagas_dispatch_direct_calls_on(void) { return sd_dc_on == 1; }

static void sd_build(void) {
    const char* e = getenv("SAGAS_DISPATCH_ORIGINAL");
    if ((e && *e && *e != '0') || !sd_chunks_fit_u16()) { sd_state = 2; return; }
    for (u32 w = 0; w < SD_WORDS; ++w) {
        u32 address = DOLRECOMP_LOOKUP_BASE + (w << 2);
        u32 page = (address - DOLRECOMP_LOOKUP_BASE) >> DOLRECOMP_LOOKUP_PAGE_SHIFT;
        u32 run = dolrecomp_page_first[page];
        while (run < DOLRECOMP_LOOKUP_RUNS && dolrecomp_run_end[run] <= address) run++;
        if (run >= DOLRECOMP_LOOKUP_RUNS || address < dolrecomp_run_start[run]) continue;
        u32 offset = address - dolrecomp_run_start[run];
        if ((offset & 3u) != 0u) continue;
        u32 idx = dolrecomp_run_base[run] + offset / dolrecomp_run_stride[run];
        if (idx >= 0xFFFFu || dolrecomp_run_chunks[idx] != dolrecomp_find_original(address)) { sd_state = 2; return; }
        sd_fn[w] = (unsigned short)(idx + 1);
    }
#if defined(DOLRECOMP_ENABLE_REPLACEMENTS)
    for (unsigned i = 0; i < hy_repl_count; ++i) {
        u32 w = (hy_repl_addrs[i] - DOLRECOMP_LOOKUP_BASE) >> 2;
        if (!(hy_repl_addrs[i] & 3u) && w < SD_WORDS) sd_repl[w >> 3] |= (unsigned char)(1u << (w & 7u));
    }
#endif
    sd_state = 1;
    sd_dc_fill();
}

static void sd_dc_fill(void) {
    if (sd_dc_on < 0) { const char* e = getenv("SAGAS_DIRECT_CALLS"); sd_dc_on = e && *e && *e != '0'; }
    for (u32 w = 0; w < SD_WORDS; ++w) {
        int ok = sd_dc_on == 1 && sd_fn[w] != 0;
#if defined(DOLRECOMP_ENABLE_REPLACEMENTS)
        if ((sd_repl[w >> 3] >> (w & 7u)) & 1u) ok = 0;
#endif
        sagas_dc_allow[w] = (unsigned char)ok;
        sagas_llvm_native_allow[w]=(sd_dc_on==1 && ((sd_repl[w>>3]>>(w&7u))&1u));
    }
    for (unsigned i = 0; i < sd_dc_nexcl; ++i) {
        u32 w = (sd_dc_excl[i] - DOLRECOMP_LOOKUP_BASE) >> 2;
        if (w < SD_WORDS) sagas_dc_allow[w] = sagas_llvm_native_allow[w] = 0;
    }
    {   /* dc-site (sagas_dc.h): the allow table changed; every site re-reads its verdict */
        extern u32 sagas_dc_ver __attribute__((weak));
        if (&sagas_dc_ver) sagas_dc_ver++;
    }
}

/* Nimbus dl2: the generated function at address in O(1) - what dolrecomp_find_original returns there (sd_build checks
   that for every word of the table); 0 where the table has nothing (the caller then asks dolrecomp_find_original) */
void (*sagas_dispatch_lookup(u32 address))(CPUState*);
void (*sagas_dispatch_lookup(u32 address))(CPUState*) {
    if (__builtin_expect(sd_state != 1, 0)) { if (sd_state == 0) sd_build(); if (sd_state != 1) return 0; }
    const u32 w = (address - DOLRECOMP_LOOKUP_BASE) >> 2;
    if ((address & 3u) != 0u || w >= SD_WORDS) return 0;
    const unsigned i = sd_fn[w];
    return i ? (void (*)(CPUState*))dolrecomp_run_chunks[i - 1] : 0;
}

int sagas_dispatch(CPUState* ctx, u32 address);
int sagas_dispatch(CPUState* ctx, u32 address) {
    if (__builtin_expect(sd_state != 1, 0)) {
        if (sd_state == 0) sd_build();
        if (sd_state == 2) return dolrecomp_call(ctx, address);
    }
    u32 w = (address - DOLRECOMP_LOOKUP_BASE) >> 2;
    int in_table = (address & 3u) == 0u && w < SD_WORDS;
    ctx->pc = address;
#if defined(DOLRECOMP_ENABLE_REPLACEMENTS)
    /* an in-range address without a bit is not a case of the switch, which then returns 0 */
    if (!in_table || ((sd_repl[w >> 3] >> (w & 7u)) & 1u))
        if (dolrecomp_dispatch_replacement(ctx, address)) return 1;
#endif
    if (ctx->host_call && ppc_host_call(ctx, address)) return 1;
    if (in_table) {
        unsigned i = sd_fn[w];
        if (__builtin_expect(i != 0, 1)) {
            ctx->pc = address;              /* dolrecomp_call_original() */
            dolrecomp_run_chunks[i - 1](ctx);
            return 1;
        }
    } else if (dolrecomp_call_original(ctx, address)) {
        return 1;
    }
    {   /* not a generated function: dolrecomp_call()'s physical-address alias, unchanged */
        u32 alias;
        if (dolrecomp_physical_pc_alias(ctx, address, &alias)) {
            ctx->pc = alias;
            if (dolrecomp_dispatch_replacement(ctx, alias)) return 1;
            if (ctx->host_call && ppc_host_call(ctx, alias)) return 1;
            if (dolrecomp_call_original(ctx, alias)) return 1;
        }
    }
    return 0;
}

const char sagas_tree_id[] = SAGAS_TREE_ID;
const unsigned sagas_tree_functions = SAGAS_TREE_FUNCTIONS;
#ifdef SAGAS_HYBRID_ID
const char sagas_hybrid_id[] = SAGAS_HYBRID_ID;
#else
const char sagas_hybrid_id[] = "";
#endif
/* cmake SAGAS_HYBRID_DISABLE: store-D functions the front ends switch off (HY_DISABLE) unless the
   environment already sets HY_DISABLE */
#ifdef SAGAS_HYBRID_DEFAULT_DISABLE
const char sagas_hybrid_default_disable[] = SAGAS_HYBRID_DEFAULT_DISABLE;
#else
const char sagas_hybrid_default_disable[] = "";
#endif

#pragma GCC visibility pop
