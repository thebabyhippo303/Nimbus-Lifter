/* Nimbus dl3 (2026-10-28): bridge_fcontext_dl2.c + lean leaf calls and per-site memos of run_to_token's first callee
   lookup for the rewritten matched C (dl3/hy_dl3.h, tools/dgx/mk_c18i.py).
   Nimbus dl2 (2026-10-28): bridge_fcontext_dcsite.c + the out-of-line lean guest calls of the rewritten matched C
   (dl2/hy_dl2.h), sagas_hybrid_dc_call_r for the tree's thunks, a dispatcher-entry cache, refusal counters. */
#pragma GCC visibility push(default)
#define _XOPEN_SOURCE 700
#include "/home/charles-ruble/agentlab/luna-01-disk/workspace/dbzsagas/experiments/core-opt-20261021/inc-opt9/cpu/cpu.h"
#include "/home/charles-ruble/sagas-gpu-test/llvm-core-20261022/c16-inline-overlay/hy_rt_fast.h"
#include "/home/charles-ruble/sagas-gpu-test/llvm-core-20261022/c16-inline-overlay/dl3/hy_dl3.h"
#include <stddef.h>
typedef struct { void* context; void* data; } SagasTransfer;
extern void* sagas_make_context(void*,size_t);
extern SagasTransfer sagas_jump_context(void*);
void sagas_context_entry(SagasTransfer);
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
enum { MAX_FIBERS=2048, STACK_BYTES=8*1024*1024 };  /* strands: host loop + generated nesting share a fiber */
#define TOKEN_BASE 0xF1000000u
typedef struct { void* uc; void* stack; int state, depth; u32 parked_fpscr; unsigned dcdepth; } Fiber;  /* dcdepth: per-context sagas_dc_depth (verifier L4) */
static Fiber fibers[MAX_FIBERS];
static void* caller;
static CPUState* guest;
static int active=-1, count;
static unsigned long swaps, entries, callouts, inline_leaf;
/* C16: the statistics counters (printed at exit) cost cache traffic on every call; -DSAGAS_BRIDGE_STATS keeps them */
#ifdef SAGAS_BRIDGE_STATS
#define BSTAT(x) (x)
#else
#define BSTAT(x) ((void)0)
#endif
/* core-opt strands (notes/FIBER_DESIGN.md): the host loop runs on fibers, so replacements with guest
   calls run in place; a fiber only swaps when it parks (another strand continues the host loop) or
   when the guest returns to a parked fiber's token (the current strand idles, the parked one resumes).
   Fiber states: 0 free, 1 running, 2 parked (continuation token live), 3 idle strand. */
static int strand_mode, g_from=-1;
static void* main_ctx;
static void (*strand_loop)(void);
/* cg13: host event service for budget expiry inside call_hook (1 = keep running in place) */
static int (*bridge_service)(CPUState*);
static unsigned long serviced;
extern void sagas_dc_hy_fill(int) __attribute__((weak));
extern void (*sagas_dc_generated(u32))(CPUState*) __attribute__((weak));
static unsigned long parks, resumes, strands_made;
extern const unsigned char sagas_hybrid_has_calls[];
extern int sagas_dispatch(CPUState*,u32);
extern void sagas_dispatch_direct_calls(int);
extern void sagas_dispatch_no_direct(u32);
extern unsigned hy_repl_count;
extern const u32 hy_repl_addrs[];
extern unsigned char hy_enabled[];
extern unsigned long hy_repl_hits[];
extern void hy_replacements_init(void);
#define LOOKUP_BASE 0x80000000u
#define LOOKUP_WORDS (0x00400000u/4u)
static unsigned short replacement_index[LOOKUP_WORDS];
static int replacement(u32 pc) {
 u32 off=pc-LOOKUP_BASE;
 if((off&3u)||off>=LOOKUP_WORDS*4u)return -1;
 unsigned i=replacement_index[off/4u];
 return i && hy_enabled[i-1] ? (int)(i-1) : -1;
}
static const u32 yield_points[]={
 0x8016B6F8u,0x8016B778u,0x8016D1C0u,0x8016F248u,
 0x8016F470u,0x8016F4A0u,0x8016FAA4u,0x8016FD2Cu,
 0x8016FE9Cu,0x8016FF88u,0x8017E988u,0x80185E44u
};
static int yield_point(u32 pc) {
 switch(pc){
 case 0x8016B6F8u:case 0x8016B778u:case 0x8016D1C0u:case 0x8016F248u:
 case 0x8016F470u:case 0x8016F4A0u:case 0x8016FAA4u:case 0x8016FD2Cu:
 case 0x8016FE9Cu:case 0x8016FF88u:case 0x8017E988u:case 0x80185E44u:return 1;
 default:return 0;
 }
}
__attribute__((visibility("default"))) u32 staticrecomp_is_continuation(u32 pc) {
 if(pc<TOKEN_BASE || pc>=TOKEN_BASE+4u*(u32)count || (pc&3u)) return 0;
 return fibers[(pc-TOKEN_BASE)/4u].state==2;
}
extern unsigned sagas_dc_depth;
extern unsigned long hy_fp_claims;
static void strand_fix(SagasTransfer t) { if(g_from<0)main_ctx=t.context; else fibers[g_from].uc=t.context; }
/* strands: suspend the running fiber (its state already set by the caller) and run fiber k */
static void switch_to(int k) {
 const int me=active; Fiber* f=&fibers[me];
 f->depth=hy_depth; f->dcdepth=sagas_dc_depth; f->parked_fpscr=guest?guest->fpscr:0; BSTAT(++swaps);
 g_from=me; active=k;
 strand_fix(sagas_jump_context(fibers[k].uc));
 active=me; hy_depth=f->depth; sagas_dc_depth=f->dcdepth;
 if(guest && ((guest->fpscr^f->parked_fpscr)&7u))ppc_fpscr_control_updated(guest);
}
static int available(void);
static int take_strand(void) {
 for(int k=0;k<count;k++)if(fibers[k].state==3)return k;
 ++strands_made; return available();
}
static void leave(void) {
 Fiber* f=&fibers[active];
 f->depth=hy_depth; f->dcdepth=sagas_dc_depth; f->parked_fpscr=guest->fpscr; hy_depth=0; BSTAT(++swaps);
 SagasTransfer t=sagas_jump_context(caller); caller=t.context;
 hy_depth=f->depth; sagas_dc_depth=f->dcdepth;
 if((guest->fpscr^f->parked_fpscr)&7u)ppc_fpscr_control_updated(guest);
}
/* core-opt: while set (the standalone host sets it when a save state is pending),
   callouts run to completion instead of parking their fiber when the cycle
   budget runs out, so the fibers drain and the machine state can be saved. Yield
   points and exceptions still park. */
__attribute__((visibility("default"))) volatile int sagas_bridge_no_park;
extern int (*const hy_fn_table[])(CPUState*);
/* Muse direct-linked matched C: run_to_token is call_hook's loop factored out (lr already
   holds token, pc is the next guest address); sagas_hy_direct_run tries one in-place callee
   first and finishes here whenever it does not return straight to the token. */
extern unsigned sagas_dc_depth;
extern unsigned char sagas_dc_allow[];
/* C16 dcfix: sagas_dc_allow is the dispatcher's table (sagas_tree_dispatch.c), indexed from DOLRECOMP_LOOKUP_BASE
   (0x80003000) over DOLRECOMP_LOOKUP_PAGES 4 KiB pages - not from this file's LOOKUP_BASE. Indexing it from 0x80000000
   read the entry of target+0x3000 (and past the table's end for targets >= 0x80304000): most direct-run fallbacks. */
#ifndef SAGAS_DC_BASE
#define SAGAS_DC_BASE 0x80003000u
#define SAGAS_DC_WORDS ((772u << 12) >> 2)
#endif
#include "/home/charles-ruble/sagas-gpu-test/llvm-core-20261022/c16-inline-overlay/dc_yield_reach.h"
/* The old lookup (base 0x80000000, also past the table's end) allowed an effectively arbitrary set; the gate recording
   was made with it. A target the corrected lookup newly allows runs in place only if it cannot reach a yield point
   (80189F58, a thread-switching OS path, changed the replay when run in place; indirect calls count as possible yields); everything the old lookup allowed
   stays allowed. Checked on the cache-miss path only: the cache then holds the decision. */
static int dc_reaches_yield(u32 t){int lo=0,hi=(int)(sizeof dc_yield_reach/sizeof dc_yield_reach[0])-1;
 while(lo<=hi){int m=(lo+hi)>>1;u32 v=dc_yield_reach[m];if(v==t)return 1;if(v<t)lo=m+1;else hi=m-1;}return 0;}
static inline int dc_allowed_now(u32 t){return (t-SAGAS_DC_BASE)<SAGAS_DC_WORDS*4u && sagas_dc_allow[(t-SAGAS_DC_BASE)>>2];}
static inline int dc_allowed_old(u32 t){u32 w=(t-0x80000000u)>>2; return t>=0x80000000u && w<0x00100000u && sagas_dc_allow[w];}
static int dc_allowed_miss(u32 t){
 if(dc_allowed_old(t)) return 1;
 return dc_allowed_now(t) && !dc_reaches_yield(t);
}
/* run_to_token's tail: back at the token, or park this fiber (strands: run another; else leave to the dispatcher) */
static void token_tail(CPUState* ctx,u32 token) {
 if(ctx->pc==token && !ctx->exception)return;
 fibers[active].state=2;
 if(strand_mode){ ++parks; int k=take_strand(); fibers[k].state=1; switch_to(k); return; }  /* resumed at our token */
 leave();
}
static void run_to_token(CPUState* ctx,u32 token) {
 while(ctx->pc!=token && !ctx->exception) {
  if(!sagas_bridge_no_park && ctx->downcount <= -1024){
   if(!(strand_mode && bridge_service && bridge_service(ctx)))break;
   ++serviced;
  }
  /* cg15: a plain generated callee (direct-call allowed: never a yield point, continuation token or replacement)
     is the common case; call it before the slower checks below */
  if(sagas_dc_generated){ void (*g0)(CPUState*)=sagas_dc_generated(ctx->pc); if(g0){ BSTAT(++inline_leaf); g0(ctx); continue; } }
  if(yield_point(ctx->pc) || staticrecomp_is_continuation(ctx->pc))break;
  int r=replacement(ctx->pc);
  if(r>=0 && sagas_hybrid_has_calls[r] && hy_depth>=8)break;
  BSTAT(++inline_leaf);
  if(r>=0){  /* core-opt: replacement callee - direct table call instead of the dispatcher's switch */
   const u32 at=ctx->pc;BSTAT(hy_repl_hits[r]++);
   if(!hy_fn_table[r](ctx)&&!sagas_dispatch(ctx,at))break;
   continue;
  }
  if(sagas_dc_generated){ void (*g)(CPUState*)=sagas_dc_generated(ctx->pc); if(g){ g(ctx); continue; } }
  if(!sagas_dispatch(ctx,ctx->pc))break;
 }
 token_tail(ctx,token);
}
static void call_hook(CPUState* ctx,u32 target) {
 (void)target;
 if(active<0)abort();
 BSTAT(++callouts);
 ctx->lr=TOKEN_BASE+4u*(u32)active;
 run_to_token(ctx,ctx->lr);
}
/* SAGAS_DC_TRY protocol for a statically-known hy_call target (see hy_rt.h). All return-0
   checks run before any guest-visible state changes, so the caller can fall back to
   hy_call_core. On entry the argument registers are already marshalled and hy_depth bumped. */
static int hy_direct_off;  /* SAGAS_DIRECTLINK=0: A/B kill switch, set in sagas_hybrid_init */
/* Nimbus dl2: why sagas_hy_direct_run (now only reached by the sites the rewrite left alone) refused a call */
static unsigned long dl_why[12];
static const char* const dl_why_name[12]={"off/nofiber/nofn/exc","hook","depth48/budget","overdue","repl-disabled","repl-depth8","gen-has-repl","not-allowed","yield/cont","repl-mismatch","verifier","-"};
/* C16 lean bridge: the checks of sagas_hy_direct_run that depend only on the callee and tables fixed at init - its
   replacement slot (raw), yield point / continuation, and that `fn` is what the dispatcher would run - are cached
   per target once they pass (direct-mapped, 4096). On a hit only the runtime state is read: hy_enabled (save
   states toggle it), has_calls/hy_depth and sagas_dc_allow; a miss or a failed check takes the full path. */
/* dc-site (2026-10-27): 16-byte entries on 64-byte lines (the 24-byte ones straddled lines), and the direct-call allow
   verdict kept with the tables' version (sagas_dc_ver, bumped by every table fill: sagas_dc_leaf.c,
   sagas_tree_dispatch.c): a hit reads no 790 KB table, only hy_enabled[] / sagas_hybrid_has_calls[]. Same decisions as
   before: the allow verdict is re-read whenever the version moved. */
extern u32 sagas_dc_ver __attribute__((weak));
typedef struct { u32 key; u32 meta; void* fn; } HyDlEntry;  /* key: target | is_repl; meta: r+1 (bits 0-15) | allow (bit 16) | ver (bits 17-31) */
static HyDlEntry hy_dl_cache[4096] __attribute__((aligned(64)));
/* Nimbus dl2: dispatcher-entry cache (sagas_hybrid_dispatch, strand path): 4096 x 16 B = 64 KB in front of
   replacement_index (2 MB) and the dispatcher's sd_repl / sd_fn (1.5 MB). meta: ver (bits 16-31) | kind (14-15) | r */
enum { DK_NONE=0u, DK_REPL=1u, DK_GEN=2u, DISP_N=4096u };
typedef struct { u32 pc; u32 meta; void (*fn)(CPUState*); } DispEntry;
static DispEntry disp_cache[DISP_N] __attribute__((aligned(64)));
static int replacement_raw(u32 pc) {
 u32 off=pc-LOOKUP_BASE;
 if((off&3u)||off>=LOOKUP_WORDS*4u)return -1;
 unsigned i=replacement_index[off/4u];
 return i?(int)(i-1):-1;
}
__attribute__((visibility("default"))) int sagas_hy_direct_run(CPUState* ctx,u32 target,void* fn,int is_repl) {
 if(hy_direct_off || active<0 || !fn || ctx->exception){ dl_why[0]++; return 0; }
 if(hy_call_hook!=call_hook){ dl_why[1]++; return 0; }  /* verifier L3: a recorder/other hook must see the call */
 if(sagas_dc_depth>=48u || ctx->downcount<=-(s64)4096){ dl_why[2]++; return 0; }  /* SAGAS_DC_MAX_DEPTH / SAGAS_DC_BUDGET */
 /* Opus review: call_hook services events (strands) or parks at downcount <= -1024 BEFORE the first callee runs;
    defer to it there instead of running the callee with events overdue */
 if(!sagas_bridge_no_park && ctx->downcount <= -1024){ dl_why[3]++; return 0; }
 int r=-1;
 const u32 key=target|(u32)(is_repl&1);
 const u32 ver=(&sagas_dc_ver?sagas_dc_ver:1u)&0x7FFFu;
 HyDlEntry* ce=&hy_dl_cache[(target>>2)&4095u];
 if(ce->key==key && ce->fn==fn){
  const u32 meta=ce->meta; r=(int)(meta&0xFFFFu)-1;
  if(is_repl){ if(!hy_enabled[r]){ dl_why[4]++; return 0; } if(sagas_hybrid_has_calls[r] && hy_depth>=8){ dl_why[5]++; return 0; } }
  else { if(r>=0 && hy_enabled[r]){ dl_why[6]++; return 0; }
   if((meta>>17)!=ver){ const u32 ok=(dc_allowed_old(target)||dc_allowed_now(target))?1u:0u; ce->meta=(meta&0xFFFFu)|(ok<<16)|(ver<<17); if(!ok){ dl_why[7]++; return 0; } }
   else if(!((meta>>16)&1u)){ dl_why[7]++; return 0; } }
 } else {
  if(yield_point(target) || staticrecomp_is_continuation(target)){ dl_why[8]++; return 0; }
  if(is_repl){
   r=replacement(target);
   if(r<0 || hy_fn_table[r]!=(int (*)(CPUState*))fn){ dl_why[9]++; return 0; }  /* disabled or mismatched: dispatcher decides */
   if(sagas_hybrid_has_calls[r] && hy_depth>=8){ dl_why[5]++; return 0; }      /* Opus review: call_hook parks here (depth limit) */
  } else {
   if(replacement(target)>=0){ dl_why[6]++; return 0; }  /* dispatcher would run the replacement, not func_* */
   if(!dc_allowed_miss(target)){ dl_why[7]++; return 0; }
   if(!sagas_dc_generated || sagas_dc_generated(target)!=(void (*)(CPUState*))fn){ dl_why[10]++; return 0; }  /* verifier L2 */
   r=replacement_raw(target);  /* a disabled replacement: on a cache hit, re-enabling it must stop the direct call */
  }
  ce->key=key; ce->fn=fn; ce->meta=(u32)(r+1)|(1u<<16)|(ver<<17);  /* generated: allowed now (dc_allowed_miss passed); the bit is unused for a replacement */
 }
 BSTAT(++callouts);
 u32 token=TOKEN_BASE+4u*(u32)active;
 ctx->lr=token;
 ctx->pc=target;
 s64 before=ctx->downcount;
 ctx->downcount=0;                /* the callee's loops get their own slice, as from the dispatcher */
 sagas_dc_depth++;
 int failed=0;  /* verifier L1: as call_hook's loop: a replacement returning 0 -> sagas_dispatch; if that fails too, park */
 if(is_repl){ BSTAT(hy_repl_hits[r]++); int rr=((int (*)(CPUState*))fn)(ctx); if(!rr && !sagas_dispatch(ctx,target)) failed=1; }
 else ((void (*)(CPUState*))fn)(ctx);
 sagas_dc_depth--;
 ctx->downcount+=before;
 if(ctx->pc==token && !ctx->exception) return 1;
 /* Opus review: an exception (or any exit short of the token) must go through run_to_token, as from call_hook:
    its loop stops at once on an exception and parks the fiber, so the dispatcher delivers it and the call resumes
    at the token. Returning 1 here directly would let the matched-C caller run on with the exception pending. */
 hy_dl_finished++;
 if(failed) token_tail(ctx,token); else run_to_token(ctx,token);
 return 1;
}
/* ---- Nimbus dl2 (2026-10-28): the out-of-line guest calls of the rewritten matched C (dl2/hy_dl2.h) ----
   Each is the old path's exact sequence of guest-visible effects: hy_rt.c's hy_dl_try (checks, marshal, hy_depth,
   counters) around sagas_hy_direct_run's checks and run, or hy_call_core around call_hook. What is gone is the work
   that depends only on the call site: the 64 KB direct-link cache probe, the callee's table lookups and, for callees
   the bridge always refuses, the refusal's recomputation on every call. */
static inline void dl2_marshal(CPUState* ctx,int nint,const u32* iargs,int nflt,const f64* fargs) {   /* hy_rt.c hy_marshal_args */
 if(nflt>0)hy_fp_claim(ctx);  /* before the integer arguments: the claim borrows r3 */
 for(int i=0;i<nint && i<8;i++)ctx->gpr[3+i]=iargs[i];
 for(int i=0;i<nflt && i<8;i++){ ctx->fpr[1+i]=fargs[i]; ctx->ps1[1+i]=fargs[i]; }
}
static inline int dl2_may_run(CPUState* ctx) {   /* sagas_hy_direct_run's checks that do not depend on the callee */
 if(hy_direct_off || active<0 || ctx->exception) return 0;
 if(hy_call_hook!=call_hook) return 0;
 if(sagas_dc_depth>=48u || ctx->downcount<=-(s64)4096) return 0;
 if(!sagas_bridge_no_park && ctx->downcount <= -1024) return 0;
 return 1;
}
static int dl2_gen_verdict(u32 target,void (*fn)(CPUState*)) {   /* sagas_hy_direct_run's callee checks, !is_repl */
 if(yield_point(target) || staticrecomp_is_continuation(target)) return 0;
 if(replacement(target)>=0) return 0;       /* the dispatcher would run the replacement, not func_* */
 if(!dc_allowed_miss(target)) return 0;     /* allow table, yield reach */
 if(!sagas_dc_generated || sagas_dc_generated(target)!=fn) return 0;  /* verifier L2 */
 return 1;
}
static inline int dl2_run(CPUState* ctx,u32 target,int (*repl)(CPUState*),void (*gen)(CPUState*)) {   /* sagas_hy_direct_run from the token on */
 const u32 token=TOKEN_BASE+4u*(u32)active;
 ctx->lr=token;
 ctx->pc=target;
 const s64 before=ctx->downcount;
 ctx->downcount=0;
 sagas_dc_depth++;
 int failed=0;
 if(repl){ if(!repl(ctx) && !sagas_dispatch(ctx,target)) failed=1; }
 else gen(ctx);
 sagas_dc_depth--;
 ctx->downcount+=before;
 if(ctx->pc==token && !ctx->exception) return 1;
 hy_dl_finished++;
 if(failed) token_tail(ctx,token); else run_to_token(ctx,token);
 return 1;
}
static int dl2_gen_try(CPUState* ctx,u32 target,void (*gen)(CPUState*),hy_dl_site_t* s,int nint,const u32* iargs,int nflt,const f64* fargs) {
 if(!gen) return 0;
 if(hy_depth>=HY_MAX_CALL_DEPTH || ctx->exception) return 0;   /* hy_call_core raises the exact depth error */
 const u32 save_lr=ctx->lr;
 dl2_marshal(ctx,nint,iargs,nflt,fargs);
 hy_depth++; hy_call_nint=nint; hy_call_nflt=nflt; hy_dl_attempts++;
 int done=0;
 if(dl2_may_run(ctx)){
  const u32 ver=(&sagas_dc_ver?sagas_dc_ver:1u);
  if(__builtin_expect(s->ver!=ver,0)){ s->ok=(u32)dl2_gen_verdict(target,gen); s->ver=ver; }
  if(s->ok) done=dl2_run(ctx,target,0,gen);
 }
 hy_depth--; ctx->lr=save_lr;
 if(done) hy_dl_completed++; else hy_dl_fallbacks++;
 return done;
}
static int dl2_hy_try(CPUState* ctx,u32 target,int (*repl)(CPUState*),unsigned idx,int hc,int nint,const u32* iargs,int nflt,const f64* fargs) {
 if(!repl) return 0;
 if(hy_depth>=HY_MAX_CALL_DEPTH || ctx->exception) return 0;
 const u32 save_lr=ctx->lr;
 dl2_marshal(ctx,nint,iargs,nflt,fargs);
 hy_depth++; hy_call_nint=nint; hy_call_nflt=nflt; hy_dl_attempts++;
 int done=0;
 if(dl2_may_run(ctx) && hy_enabled[idx] && !(hc && hy_depth>=8)) { BSTAT(hy_repl_hits[idx]++); done=dl2_run(ctx,target,repl,0); }
 hy_depth--; ctx->lr=save_lr;
 if(done) hy_dl_completed++; else hy_dl_fallbacks++;
 return done;
}
/* hy_call_core + call_hook, the bridge's hook called directly; anything else (a recorder hook, the depth error) is
   hy_call_core itself */
static inline int dl2_ind(CPUState* ctx,u32 target,int nint,const u32* iargs,int nflt,const f64* fargs) {
 if(hy_call_hook!=call_hook || hy_depth>=HY_MAX_CALL_DEPTH) return 0;
 target&=~3u;
 const u32 save_lr=ctx->lr;
 dl2_marshal(ctx,nint,iargs,nflt,fargs);
 ctx->pc=target;
 hy_depth++; hy_call_nint=nint; hy_call_nflt=nflt;
 if(active<0)abort();
 BSTAT(++callouts);
 ctx->lr=TOKEN_BASE+4u*(u32)active;
 run_to_token(ctx,ctx->lr);
 hy_depth--; ctx->lr=save_lr;
 return 1;
}
/* ---- Nimbus dl3 (2026-10-28): leaf calls and per-site memos (dl3/hy_dl3.h, tools/dgx/mk_c18i.py) ----
   run_to_token_s is run_to_token with the first callee lookup memoised per call site: on the first iteration (pc is the
   call's target, after the same budget / service step) the generated callee is the site's memo when it was taken for
   this pc at the current table version - the value sagas_dc_generated(pc) returns then (a pure function of pc and
   sagas_dc_ver; its own 8,192-entry cache is keyed the same way) - else the lookup is made and remembered. Every later
   iteration and every other check is run_to_token's, in the same order. */
static unsigned long dl3_memo_hits, dl3_memo_fills, hy_dl_leaf, hy_dl_leaf_nop, hy_dl_leaf_tail;
static void run_to_token_s(CPUState* ctx,u32 token,hy_rt_site_t* rs) {
 int first=1;
 while(ctx->pc!=token && !ctx->exception) {
  if(!sagas_bridge_no_park && ctx->downcount <= -1024){
   if(!(strand_mode && bridge_service && bridge_service(ctx)))break;
   ++serviced;
  }
  if(sagas_dc_generated){
   void (*g0)(CPUState*);
   if(first){
    first=0;
    const u32 v=&sagas_dc_ver?sagas_dc_ver:1u;
    if(rs->t==ctx->pc && rs->ver==v){ g0=rs->fn; BSTAT(++dl3_memo_hits); }
    else { g0=sagas_dc_generated(ctx->pc); rs->t=ctx->pc; rs->ver=v; rs->fn=g0; ++dl3_memo_fills; }
   } else g0=sagas_dc_generated(ctx->pc);
   if(g0){ BSTAT(++inline_leaf); g0(ctx); continue; }
  }
  if(yield_point(ctx->pc) || staticrecomp_is_continuation(ctx->pc))break;
  int r=replacement(ctx->pc);
  if(r>=0 && sagas_hybrid_has_calls[r] && hy_depth>=8)break;
  BSTAT(++inline_leaf);
  if(r>=0){
   const u32 at=ctx->pc;BSTAT(hy_repl_hits[r]++);
   if(!hy_fn_table[r](ctx)&&!sagas_dispatch(ctx,at))break;
   continue;
  }
  if(sagas_dc_generated){ void (*g)(CPUState*)=sagas_dc_generated(ctx->pc); if(g){ g(ctx); continue; } }
  if(!sagas_dispatch(ctx,ctx->pc))break;
 }
 token_tail(ctx,token);
}
/* hy_call_core + call_hook (as dl2_ind), the first callee from the site's memo; 0 = not taken (another hook, the depth
   error): hy_call_K then does it */
static inline int dl3_call(CPUState* ctx,u32 target,hy_rt_site_t* rs,int nint,const u32* iargs,int nflt,const f64* fargs) {
 if(hy_call_hook!=call_hook || hy_depth>=HY_MAX_CALL_DEPTH) return 0;
 target&=~3u;
 const u32 save_lr=ctx->lr;
 dl2_marshal(ctx,nint,iargs,nflt,fargs);
 ctx->pc=target;
 hy_depth++; hy_call_nint=nint; hy_call_nflt=nflt;
 if(active<0)abort();
 BSTAT(++callouts);
 ctx->lr=TOKEN_BASE+4u*(u32)active;
 run_to_token_s(ctx,ctx->lr,rs);
 hy_depth--; ctx->lr=save_lr;
 return 1;
}
/* A leaf callee (mk_c18i.py): dl2_gen_try's decisions in its order and its guest-visible effects - argument registers,
   lr / pc around the call, the cycle charge, the return or exception - without the bookkeeping a leaf cannot observe:
   hy_depth and sagas_dc_depth (read only by call protocols, and a leaf makes no call) and the downcount slice (a leaf
   only subtracts from the downcount, so starting at 0 and adding the caller's back gives the same value). charge > 0:
   a lone blr, whose whole effect is that charge and pc = lr & ~3 (the token, which is aligned). If the leaf does not
   come back to the token (an exception: FP unavailable, a fault), the rest is dl2_run's tail with dl2's state: hy_depth
   one deeper while run_to_token parks the fiber. */
static int dl3_leaf_try(CPUState* ctx,u32 target,void (*gen)(CPUState*),int charge,hy_dl_site_t* s,int nint,const u32* iargs,int nflt,const f64* fargs) {
 if(!gen) return 0;
 if(hy_depth>=HY_MAX_CALL_DEPTH || ctx->exception) return 0;
 const u32 save_lr=ctx->lr;
 dl2_marshal(ctx,nint,iargs,nflt,fargs);
 hy_call_nint=nint; hy_call_nflt=nflt; hy_dl_attempts++;
 if(!dl2_may_run(ctx)){ ctx->lr=save_lr; hy_dl_fallbacks++; return 0; }
 const u32 ver=(&sagas_dc_ver?sagas_dc_ver:1u);
 if(__builtin_expect(s->ver!=ver,0)){ s->ok=(u32)dl2_gen_verdict(target,gen); s->ver=ver; }
 if(!s->ok){ ctx->lr=save_lr; hy_dl_fallbacks++; return 0; }
 const u32 token=TOKEN_BASE+4u*(u32)active;
 ctx->lr=token;
 if(charge>0){ ctx->downcount-=charge; ctx->pc=token; BSTAT(++hy_dl_leaf_nop); }
 else { ctx->pc=target; gen(ctx); }
 if(__builtin_expect(ctx->pc==token && !ctx->exception,1)){ ctx->lr=save_lr; hy_dl_completed++; BSTAT(++hy_dl_leaf); return 1; }
 hy_depth++; hy_dl_finished++; ++hy_dl_leaf_tail;
 run_to_token(ctx,token);
 hy_depth--; ctx->lr=save_lr; hy_dl_completed++;
 return 1;
}
/* dl3: a refused call (the callee can reach a yield point, the bridge is off, ...) goes through dl3_call (the exact
   hy_call_core + call_hook) with the site's memo; hy_call_K only where dl3_call does not take it */
void hy_dl2_gen_v(CPUState* ctx,u32 t,void (*g)(CPUState*),hy_dl_site_t* s,int ni,const u32* ia,int nf,const f64* fa){ if(!dl2_gen_try(ctx,t,g,s,ni,ia,nf,fa) && !dl3_call(ctx,t,&s->slow,ni,ia,nf,fa)) hy_call_v(ctx,t,ni,ia,nf,fa); }
u32 hy_dl2_gen_i(CPUState* ctx,u32 t,void (*g)(CPUState*),hy_dl_site_t* s,int ni,const u32* ia,int nf,const f64* fa){ if(dl2_gen_try(ctx,t,g,s,ni,ia,nf,fa) || dl3_call(ctx,t,&s->slow,ni,ia,nf,fa)) return ctx->gpr[3]; return hy_call_i(ctx,t,ni,ia,nf,fa); }
u64 hy_dl2_gen_l(CPUState* ctx,u32 t,void (*g)(CPUState*),hy_dl_site_t* s,int ni,const u32* ia,int nf,const f64* fa){ if(dl2_gen_try(ctx,t,g,s,ni,ia,nf,fa) || dl3_call(ctx,t,&s->slow,ni,ia,nf,fa)) return ((u64)ctx->gpr[3]<<32)|ctx->gpr[4]; return hy_call_l(ctx,t,ni,ia,nf,fa); }
f64 hy_dl2_gen_f(CPUState* ctx,u32 t,void (*g)(CPUState*),hy_dl_site_t* s,int ni,const u32* ia,int nf,const f64* fa){ if(dl2_gen_try(ctx,t,g,s,ni,ia,nf,fa)){ hy_fp_claim(ctx); return ctx->fpr[1]; } if(dl3_call(ctx,t,&s->slow,ni,ia,nf,fa)){ hy_fp_claim(ctx); return ctx->fpr[1]; } return hy_call_f(ctx,t,ni,ia,nf,fa); }
void hy_dl3_leaf_v(CPUState* ctx,u32 t,void (*g)(CPUState*),int ch,hy_dl_site_t* s,int ni,const u32* ia,int nf,const f64* fa){ if(!dl3_leaf_try(ctx,t,g,ch,s,ni,ia,nf,fa) && !dl3_call(ctx,t,&s->slow,ni,ia,nf,fa)) hy_call_v(ctx,t,ni,ia,nf,fa); }
u32 hy_dl3_leaf_i(CPUState* ctx,u32 t,void (*g)(CPUState*),int ch,hy_dl_site_t* s,int ni,const u32* ia,int nf,const f64* fa){ if(dl3_leaf_try(ctx,t,g,ch,s,ni,ia,nf,fa) || dl3_call(ctx,t,&s->slow,ni,ia,nf,fa)) return ctx->gpr[3]; return hy_call_i(ctx,t,ni,ia,nf,fa); }
u64 hy_dl3_leaf_l(CPUState* ctx,u32 t,void (*g)(CPUState*),int ch,hy_dl_site_t* s,int ni,const u32* ia,int nf,const f64* fa){ if(dl3_leaf_try(ctx,t,g,ch,s,ni,ia,nf,fa) || dl3_call(ctx,t,&s->slow,ni,ia,nf,fa)) return ((u64)ctx->gpr[3]<<32)|ctx->gpr[4]; return hy_call_l(ctx,t,ni,ia,nf,fa); }
f64 hy_dl3_leaf_f(CPUState* ctx,u32 t,void (*g)(CPUState*),int ch,hy_dl_site_t* s,int ni,const u32* ia,int nf,const f64* fa){ if(dl3_leaf_try(ctx,t,g,ch,s,ni,ia,nf,fa)){ hy_fp_claim(ctx); return ctx->fpr[1]; } if(dl3_call(ctx,t,&s->slow,ni,ia,nf,fa)){ hy_fp_claim(ctx); return ctx->fpr[1]; } return hy_call_f(ctx,t,ni,ia,nf,fa); }
void hy_dl2_hy_v(CPUState* ctx,u32 t,int (*r)(CPUState*),unsigned i,int hc,int ni,const u32* ia,int nf,const f64* fa){ if(!dl2_hy_try(ctx,t,r,i,hc,ni,ia,nf,fa)) hy_call_v(ctx,t,ni,ia,nf,fa); }
u32 hy_dl2_hy_i(CPUState* ctx,u32 t,int (*r)(CPUState*),unsigned i,int hc,int ni,const u32* ia,int nf,const f64* fa){ if(dl2_hy_try(ctx,t,r,i,hc,ni,ia,nf,fa)) return ctx->gpr[3]; return hy_call_i(ctx,t,ni,ia,nf,fa); }
u64 hy_dl2_hy_l(CPUState* ctx,u32 t,int (*r)(CPUState*),unsigned i,int hc,int ni,const u32* ia,int nf,const f64* fa){ if(dl2_hy_try(ctx,t,r,i,hc,ni,ia,nf,fa)) return ((u64)ctx->gpr[3]<<32)|ctx->gpr[4]; return hy_call_l(ctx,t,ni,ia,nf,fa); }
f64 hy_dl2_hy_f(CPUState* ctx,u32 t,int (*r)(CPUState*),unsigned i,int hc,int ni,const u32* ia,int nf,const f64* fa){ if(dl2_hy_try(ctx,t,r,i,hc,ni,ia,nf,fa)){ hy_fp_claim(ctx); return ctx->fpr[1]; } return hy_call_f(ctx,t,ni,ia,nf,fa); }
void hy_dl2_ind_v(CPUState* ctx,u32 t,int ni,const u32* ia,int nf,const f64* fa){ if(!dl2_ind(ctx,t,ni,ia,nf,fa)) hy_call_v(ctx,t,ni,ia,nf,fa); }
u32 hy_dl2_ind_i(CPUState* ctx,u32 t,int ni,const u32* ia,int nf,const f64* fa){ if(dl2_ind(ctx,t,ni,ia,nf,fa)) return ctx->gpr[3]; return hy_call_i(ctx,t,ni,ia,nf,fa); }
u64 hy_dl2_ind_l(CPUState* ctx,u32 t,int ni,const u32* ia,int nf,const f64* fa){ if(dl2_ind(ctx,t,ni,ia,nf,fa)) return ((u64)ctx->gpr[3]<<32)|ctx->gpr[4]; return hy_call_l(ctx,t,ni,ia,nf,fa); }
f64 hy_dl2_ind_f(CPUState* ctx,u32 t,int ni,const u32* ia,int nf,const f64* fa){ if(dl2_ind(ctx,t,ni,ia,nf,fa)){ hy_fp_claim(ctx); return ctx->fpr[1]; } return hy_call_f(ctx,t,ni,ia,nf,fa); }
/* dl3: calls through a pointer, dl2_ind with the site's memo of the first lookup (it holds the last target) */
void hy_dl3_ind_v(CPUState* ctx,hy_rt_site_t* s,u32 t,int ni,const u32* ia,int nf,const f64* fa){ if(!dl3_call(ctx,t,s,ni,ia,nf,fa)) hy_call_v(ctx,t,ni,ia,nf,fa); }
u32 hy_dl3_ind_i(CPUState* ctx,hy_rt_site_t* s,u32 t,int ni,const u32* ia,int nf,const f64* fa){ if(dl3_call(ctx,t,s,ni,ia,nf,fa)) return ctx->gpr[3]; return hy_call_i(ctx,t,ni,ia,nf,fa); }
u64 hy_dl3_ind_l(CPUState* ctx,hy_rt_site_t* s,u32 t,int ni,const u32* ia,int nf,const f64* fa){ if(dl3_call(ctx,t,s,ni,ia,nf,fa)) return ((u64)ctx->gpr[3]<<32)|ctx->gpr[4]; return hy_call_l(ctx,t,ni,ia,nf,fa); }
f64 hy_dl3_ind_f(CPUState* ctx,hy_rt_site_t* s,u32 t,int ni,const u32* ia,int nf,const f64* fa){ if(dl3_call(ctx,t,s,ni,ia,nf,fa)){ hy_fp_claim(ctx); return ctx->fpr[1]; } return hy_call_f(ctx,t,ni,ia,nf,fa); }
/* the tree's thunks and indirect-call cache (sagas_dc.h): a replacement's raw index, and sagas_hybrid_dc_call with the
   lookup already done (r = that index, fn = hy_fn_table[r]) */
__attribute__((visibility("default"))) int sagas_bridge_replacement(u32 pc) { return replacement_raw(pc); }
int sagas_hybrid_dispatch(CPUState* ctx,u32 pc);
__attribute__((visibility("default"))) int sagas_hybrid_dc_call_r(CPUState* ctx,u32 pc,int r,int (*fn)(CPUState*)){
 if(r<0 || !hy_enabled[r]) return 0;                       /* replacement(pc) < 0 */
 if(!sagas_hybrid_has_calls[r]){
  ctx->pc=pc;BSTAT(hy_repl_hits[r]++);
  if(fn(ctx))return 1;
  return sagas_dispatch(ctx,pc);
 }
 if(yield_point(pc))return 0;
 if(active>=0){
  if(hy_depth>=8)return 0;
  ctx->pc=pc;BSTAT(hy_repl_hits[r]++);
  return fn(ctx)?1:sagas_dispatch(ctx,pc);
 }
 return sagas_hybrid_dispatch(ctx,pc);
}
void sagas_context_entry(SagasTransfer t) {
 if(strand_mode){            /* a fresh strand: run the host loop; on exit hand control back to main */
  strand_fix(t); hy_depth=0; sagas_dc_depth=0;
  strand_loop();
  g_from=active; active=-1;
  sagas_jump_context(main_ctx);
  abort();
 }
 caller=t.context;
 for(;;) {
  BSTAT(++entries);
  sagas_dispatch(guest,guest->pc);
  fibers[active].state=0;
  leave();
 }
}
static int available(void) {
 for(int k=0;k<count;k++)if(!fibers[k].state)return k;
 if(count==MAX_FIBERS){fprintf(stderr,"Sagas hybrid continuation pool exhausted\n");abort();}
 int k=count++;Fiber* f=&fibers[k];
 f->stack=malloc(STACK_BYTES);if(!f->stack)abort();
 f->uc=sagas_make_context((char*)f->stack+STACK_BYTES,STACK_BYTES);
 if(!f->uc)abort();
 return k;
}
void sagas_hybrid_init(void) {
 hy_replacements_init();
 if(hy_repl_count>=65535u)abort();
 for(unsigned i=0;i<hy_repl_count;i++){
  u32 off=hy_repl_addrs[i]-LOOKUP_BASE;
  if(off<LOOKUP_WORDS*4u && !(off&3u))replacement_index[off/4u]=(unsigned short)(i+1);
 }
 for(unsigned i=0;i<sizeof(yield_points)/sizeof(yield_points[0]);i++)
  sagas_dispatch_no_direct(yield_points[i]);
 hy_call_hook=call_hook;
 { const char* e=getenv("SAGAS_DIRECTLINK"); hy_direct_off=(e && *e=='0'); }
 sagas_dispatch_direct_calls(1);
 if(sagas_dc_hy_fill)sagas_dc_hy_fill(strand_mode);
 fprintf(stderr,"SAGAS HYBRID: native-C+modular-next, matched=%u, native continuations enabled\n",hy_repl_count);
}
extern int (*const hy_fn_table[])(CPUState*);  /* core-opt: hy_fn_table.c */
int sagas_hybrid_dispatch(CPUState* ctx,u32 pc) {
 guest=ctx;
 int k;
 if(strand_mode){
  if(staticrecomp_is_continuation(pc)){   /* resume the parked fiber; this strand idles until a park needs it */
   k=(pc-TOKEN_BASE)/4u; ++resumes;
   fibers[active].state=3; fibers[k].state=1;
   switch_to(k);
   return 1;
  }
  /* Nimbus dl2: what replacement_index and the dispatcher's tables would find for pc, cached under the tables'
     version; a hit runs it in the dispatcher's order (a replacement first, then a generated function; HLE through
     ctx->host_call and everything the cache does not know take the full path). */
  { DispEntry* e=&disp_cache[(pc>>2)&(DISP_N-1u)]; const u32 ver=(&sagas_dc_ver?sagas_dc_ver:1u)&0xFFFFu;
    if(__builtin_expect(e->pc==pc && (e->meta>>16)==ver,1)){
      const u32 kind=(e->meta>>14)&3u;
      if(kind==DK_REPL){ const int rr=(int)(e->meta&0x3FFFu); if(hy_enabled[rr]){ ctx->pc=pc;BSTAT(hy_repl_hits[rr]++); if(hy_fn_table[rr](ctx))return 1; } return sagas_dispatch(ctx,pc); }
      if(kind==DK_GEN && !ctx->host_call){ ctx->pc=pc; e->fn(ctx); return 1; }
    } else {
      u32 kind=DK_NONE, ri=0; void (*g)(CPUState*)=0;
      const int rr=replacement_raw(pc);
      if(rr>=0){ kind=DK_REPL; ri=(u32)rr; }
      else if(sagas_dc_generated && (g=sagas_dc_generated(pc))!=0) kind=DK_GEN;
      e->pc=pc; e->fn=g; e->meta=(ver<<16)|(kind<<14)|(ri&0x3FFFu);
    }
  }
  int r=replacement(pc);
  if(r>=0){ ctx->pc=pc;BSTAT(hy_repl_hits[r]++); if(hy_fn_table[r](ctx))return 1; }
  return sagas_dispatch(ctx,pc);
 }
 if(staticrecomp_is_continuation(pc)) k=(pc-TOKEN_BASE)/4u;
 else { int r=replacement(pc); if(r>=0 && sagas_hybrid_has_calls[r])k=available();
 else if(r>=0){  /* leaf replacement: call it directly instead of the ~5,900-case switch */
  ctx->pc=pc;BSTAT(hy_repl_hits[r]++);
  if(hy_fn_table[r](ctx))return 1;
  return sagas_dispatch(ctx,pc);
 }
 else return sagas_dispatch(ctx,pc); }
 const unsigned dd=sagas_dc_depth;  /* the dispatcher context's own direct-call depth (verifier L4) */
 active=k;fibers[k].state=1;hy_depth=fibers[k].depth;BSTAT(++swaps);
 SagasTransfer t=sagas_jump_context(fibers[k].uc); fibers[k].uc=t.context;
 active=-1;hy_depth=0;sagas_dc_depth=dd;
 return 1;
}
__attribute__((visibility("default"))) void sagas_bridge_set_service(int (*fn)(CPUState*)) { bridge_service=fn; }
/* strands entry for the host: runs loop() on fibers until it returns (quit). 0 if unavailable. */
__attribute__((visibility("default"))) int sagas_bridge_run(void (*loop)(void)) {
 if(active>=0 || strand_mode)return 0;
 strand_mode=1; strand_loop=loop;
 int k=available(); fibers[k].state=1; ++strands_made;
 g_from=-1; active=k;
 SagasTransfer t=sagas_jump_context(fibers[k].uc);
 if(g_from>=0)fibers[g_from].uc=t.context;
 active=-1;
 return 1;
}
__attribute__((destructor)) static void report(void) {
 if(strand_mode)fprintf(stderr,"SAGAS STRANDS: parks=%lu resumes=%lu strands=%lu serviced=%lu\n",parks,resumes,strands_made,serviced);
 unsigned used=0;unsigned long hits=0;
 for(unsigned i=0;i<hy_repl_count;i++)if(hy_repl_hits[i]){used++;hits+=hy_repl_hits[i];}
 fprintf(stderr,"SAGAS HYBRID: C_entries=%lu callouts=%lu swaps=%lu fibers=%d matched_used=%u matched_hits=%lu inline_leaf=%lu fp_claims=%lu assertions=%lu\n",entries,callouts,swaps,count,used,hits,inline_leaf,hy_fp_claims,hy_assert_failures);
 fprintf(stderr,"SAGAS DIRECTLINK: attempts=%lu completed=%lu finished=%lu fallbacks=%lu\n",hy_dl_attempts,hy_dl_completed,hy_dl_finished,hy_dl_fallbacks);
 fprintf(stderr,"SAGAS DL3: leaf calls that did not return straight=%lu, run_to_token first-callee memo fills=%lu\n",hy_dl_leaf_tail,dl3_memo_fills);
 { int any=0; for(int i=0;i<11;i++)any|=dl_why[i]!=0; if(any){ fprintf(stderr,"SAGAS DL2: slow-path refusals:"); for(int i=0;i<11;i++)if(dl_why[i])fprintf(stderr," %s=%lu",dl_why_name[i],dl_why[i]); fprintf(stderr,"\n"); } }
 for(int k=0;k<count;k++)free(fibers[k].stack);
}

const unsigned char sagas_hybrid_has_calls[]={1,1,1,1,0,0,0,0,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,0,0,0,1,1,1,0,0,1,1,1,0,1,0,1,1,0,0,0,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,1,1,0,0,0,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,1,1,1,1,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,1,0,0,1,1,0,1,1,0,1,0,0,0,0,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,1,0,0,1,1,1,1,1,1,0,0,1,1,1,1,1,0,1,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,0,1,1,1,1,1,0,1,0,1,1,1,0,0,0,0,1,1,1,1,1,1,1,1,1,0,0,1,0,0,0,1,1,1,1,1,0,0,1,0,0,0,0,1,0,1,1,0,1,1,1,0,0,1,1,1,1,1,0,1,1,0,0,1,1,0,0,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,1,1,0,1,1,1,1,1,0,1,1,1,0,0,1,1,1,1,0,0,1,1,0,0,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,1,0,0,0,1,1,0,1,0,1,0,0,0,0,0,1,1,1,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,1,1,1,1,1,0,1,0,1,1,0,1,1,1,1,1,0,0,1,1,0,1,0,1,1,1,1,1,1,1,1,0,0,1,1,1,1,0,1,1,1,0,0,1,1,0,1,1,0,0,0,0,0,0,0,0,0,1,0,0,1,1,1,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,1,1,1,1,1,1,1,1,0,1,1,0,0,1,1,1,1,1,0,1,1,1,0,0,1,1,1,1,0,0,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1,0,1,1,0,0,1,0,1,0,1,1,1,1,0,1,1,1,1,1,0,0,1,1,1,1,1,0,1,0,0,0,1,0,0,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,0,1,1,1,1,1,1,1,0,1,0,0,0,1,0,0,1,1,0,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,0,0,1,1,1,0,1,0,0,1,0,0,0,1,1,1,1,1,0,1,1,1,1,0,0,1,1,1,1,1,0,1,1,0,0,0,0,0,0,0,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,1,1,0,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,0,1,1,1,0,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0,0,0,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1,1,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,0,1,0,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,1,1,1,1,1,1,1,1,0,1,0,1,0,0,0,1,1,0,0,0,1,0,1,1,1,1,1,1,1,1,1,0,0,1,1,0,0,1,1,1,1,0,0,0,0,1,1,1,1,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,1,1,1,0,1,0,0,1,0,0,1,0,0,1,0,0,1,1,1,0,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,0,1,0,1,0,1,1,1,1,1,1,0,1,1,0,0,0,0,1,0,1,0,0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,1,0,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,0,0,0,0,1,1,0,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,0,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,0,0,0,1,1,1,0,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,1,0,1,0,0,1,0,1,0,0,0,1,1,0,0,1,0,0,1,0,0,1,0,0,1,0,0,1,0,0,1,0,1,0,1,0,0,1,0,0,1,0,0,0,0,1,1,1,1,1,1,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,0,0,0,1,1,0,0,0,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,1,0,0,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,0,1,1,1,1,1,1,1,0,1,0,1,0,0,0,1,1,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,1,1,1,1,1,0,1,0,1,1,0,0,0,0,1,1,1,1,1,1,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,1,1,1,0,0,0,1,1,1,0,1,1,1,1,1,1,1,1,1,0,0,1,1,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,0,1,0,0,1,1,1,1,0,1,1,1,1,0,1,1,0,1,1,1,1,1,0,0,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,0,0,1,0,0,1,0,1,0,1,1,0,0,1,1,1,1,0,0,1,1,1,1,0,0,0,0,1,1,1,1,1,1,0,0,1,1,0,1,0,1,1,1,1,1,1,1,1,1,0,1,0,1,1,0,1,1,0,1,0,0,1,1,1,0,1,1,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,1,1,0,0,0,1,0,1,0,1,0,1,1,1,0,0,0,1,1,0,1,0,1,1,0,1,0,0,1,0,0,0,0,1,0,0,1,1,1,1,1,1,1,1,0,1,1,0,0,0,1,1,1,0,0,1,0,0,0,1,0,1,1,1,1,1,1,1,1,1,0,0,0,0,1,0,0,1,1,0,1,1,0,1,0,0,1,0,0,0,0,1,1,0,1,1,1,0,1,1,1,1,1,1,0,0,0,0,1,0,1,0,0,1,0,0,1,0,1,1,1,1,1,0,0,1,1,1,0,0,0,0,0,1,1,1,1,0,0,0,0,0,1,1,1,1,1,1,1,1,0,1,1,0,1,1,0,1,1,0,1,1,0,1,1,0,1,1,0,1,1,0,1,1,0,1,1,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,0,0,0,1,0,0,0,0,1,0,0,1,0,0,1,1,1,0,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,1,1,1,1,0,1,1,0,1,1,1,1,1,1,1,1,0,0,0,0,1,0,0,0,1,0,0,0,1,0,0,0,0,0,0,0,1,1,0,1,1,1,0,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,0,1,0,0,0,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,0,1,0,0,0,0,1,1,1,1,0,1,0,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,0,0,1,0,0,0,1,1,1,1,1,0,1,1,0,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,0,0,1,1,0,0,0,1,1,0,0,1,1,1,1,1,1,1,0,0,0,0,0,0,1,1,1,1,1,1,1,1,0,0,1,1,0,1,1,0,1,1,0,0,1,0,0,0,0,0,0,0,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,0,0,0,0,0,0,0,0,1,0,1,1,0,1,1,1,0,0,0,0,1,1,0,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,0,1,1,1,1,0,1,1,0,0,0,0,1,1,1,1,1,1,0,1,1,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,0,0,0,0,1,1,1,1,1,1,0,0,1,1,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,0,1,0,1,1,0,1,1,0,0,1,1,0,0,0,1,1,0,0,1,1,0,1,1,1,1,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,0,1,1,0,0,1,1,1,0,1,1,1,1,0,0,1,0,0,0,0,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0,1,1,1,1,1,1,1,1,1,1,0,1,0,0,0,1,1,0,0,1,1,1,1,1,0,1,1,0,0,0,1,1,1,1,0,0,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,0,0,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,0,0,0,0,0,1,1,1,0,1,1,1,0,1,0,1,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,1,1,0,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,0,0,1,0,1,1,1,0,0,0,0,1,1,1,1,1,0,1,1,0,1,0,1,0,1,1,1,0,0,0,0,1,1,0,0,1,0,0,1,1,1,1,1,1,1,0,1,1,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,0,1,0,0,0,1,0,0,0,1,1,0,0,0,1,0,0,0,1,1,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,1,1,0,0,0,0,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,1,1,1,1,1,0,0,1,0,0,0,1,1,1,1,0,0,0,0,0,0,0,1,0,0,0,0,0,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,0,1,0,0,1,1,1,1,1,1,0,1,1,1,0,0,0,0,0,0,0,1,0,0,1,1,1,1,1,1,0,1,0,1,0,0,0,0,1,1,1,1,0,1,1,1,1,1,1,0,0,1,1,1,0,0,0,1,1,0,0,1,0,1,1,0,0,1,1,1,0,1,1,0,1,0,0,1,1,0,0,0,1,1,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,1,1,1,1,0,0,0,1,1,1,0,1,1,1,1,1,0,1,1,1,1,1,0,0,1,0,0,1,0,1,1,1,0,1,0,1,1,0,0,0,0,0,0,1,1,0,0,0,0,0,0,0,0,0,1,1,1,0,1,1,1,1,1,1,0,0,1,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,0,1,1,0,0,0,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,1,0,1,1,1,0,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,1,0,1,0,0,1,1,0,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1,1,0,1,1,0,1,1,1,1,1,0,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,0,1,1,0,0,0,1,1,1,1,0,1,1,1,1,0,0,1,0,0,0,0,0,0,1,1,1,0,0,0,0,0,1,0,0,1,1,0,0,0,0,1,1,1,0,1,1,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0,1,1,1,1,0,1,0,0,0,1,0,1,0,0,1,1,0,1,1,1,0,1,1,0,1,1,1,1,0,0,0,0,1,1,1,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,0,0,1,1,1,1,1,1,0,1,1,1,1,1,1,0,1,0,0,1,0,1,1,1,1,0,0,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0,0,0,0,0,1,1,0,1,1,1,1,1,0,0,0,0,0,0,0,0,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,0,1,1,0,0,1,1,0,0,1,1,0,1,1,0,0,1,1,1,0,1,0,0,0,0,1,1,1,1,0,1,1,1,1,0,0,0,0,0,1,1,0,0,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,0,1,1,0,1,1,1,1,0,0,1,1,0,1,1,1,1,0,0,1,0,0,0,0,1,0,0,1,0,0,0,1,1,1,0,0,1,0,0,1,0,0,0,0,1,1,1,1,1,1,1,0,1,0,1,0,0,0,0,0,1,1,0,1,0,0,0,0,0,1,1,0,0,1,1,1,1,0,1,1,1,1,0,0,1,1,0,1,0,0,0,1,1,0,0,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,0,1,1,0,0,0,0,0,0,0,0,1,1,1,0,1,0,0,1,0,1,1,1,1,1,1,1,0,1,1,1,1,0,0,0,0,0,0,0,0,0,0,1,1,1,1,0,1,1,1,1,1,1,1,1,0,0,0,0,0,0,0,1,1,1,1,1,0,1,1,0,1,0,1,0,1,0,1,1,1,1,1,1,1,0,1,0,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,0,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,0,1,0,1,1,1,1,0,0,0,0,1,0,0,1,1,1,1,1,0,1,1,1,1,1,0,1,1,1,1,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,1,0,0,1,1,1,1,1,1,0,0,0,1,0,1,0,1,1,1,1,1,1,1,0,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,0,1,0,1,0,0,1,0,0,0,0,1,0,0,1,0,1,0,0,1,0,1,1,1,0,0,1,1,1,1,1,0,0,0,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,1,0,1,1,0,0,0,0,0,0,1,0,1,1,1,0,1,0,0,1,1,0,0,1,0,1,1,1,1,1,0,1,1,1,1,1,0,1,0,0,1,0,0,1,1,1,1,0,1,1,1,1,0,1,1,1,1,1,0,1,0,0,1,1,1,0,1,1,0,0,0,1,1,0,0,0,1,1,0,0,0,0,0,1,1,1,1,0,1,0,1,0,1,0,1,0,1,1,0,1,0,1,1,1,0,1,0,0,1,0,0,0,0,0,0,0,0,0,1,0,0,1,0,0,1,0,0,0,0,0,1,1,0,0,1,1,1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,0,1,1,0,1,1,1,1,1,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,0,0,1,0,1,1,0,0,1,1,1,1,0,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,0,1,1,0,0,1,1,1,1,1,0,1,1,0,1,1,1,1,1,1,0,1,1,0,0,1,1,0,0,0,0,0,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,0,1,1,0,1,1,0,0,0,0,0,0,0,0,0,1,1,1,0,0,0,0,1,1,1,1,0,1,1,1,0,0,0,1,0,1,1,1,1,1,1,1,1,0,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,1,1,1,0,0,0,0,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0,1,1,0,0,0,1,1,0,1,1,1,0,0,0,0,1,1,0,1,1,1,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1,0};
_Static_assert(sizeof(sagas_hybrid_has_calls)==5935,"replacement call metadata");


/* core-opt: in-place leaf replacement call for the transformed tree
   (tree-dcx sagas_dc_leaf.c); 0 when pc is not an enabled leaf replacement. */
__attribute__((visibility("default"))) int sagas_hybrid_leaf_call(CPUState* ctx,u32 pc){
 int r=replacement(pc);
 if(r<0||sagas_hybrid_has_calls[r])return 0;
 ctx->pc=pc;BSTAT(hy_repl_hits[r]++);
 if(hy_fn_table[r](ctx))return 1;
 return sagas_dispatch(ctx,pc);
}

/* core-opt: in-place call of any replacement from a transformed tree's direct-call site.
   Leaf: called directly. With guest calls: outside a fiber it starts one exactly as the
   dispatcher would (if it parks, the caller sees pc != its return address and returns to the
   dispatcher, as before); inside a fiber it runs nested on that fiber, as call_hook does,
   within the same depth limit. 0: not handled here (the caller returns to the dispatcher). */
__attribute__((visibility("default"))) int sagas_hybrid_dc_call(CPUState* ctx,u32 pc){
 int r=replacement(pc);
 if(r<0)return 0;
 if(!sagas_hybrid_has_calls[r]){
  ctx->pc=pc;BSTAT(hy_repl_hits[r]++);
  if(hy_fn_table[r](ctx))return 1;
  return sagas_dispatch(ctx,pc);
 }
 if(yield_point(pc))return 0;
 if(active>=0){
  if(hy_depth>=8)return 0;
  ctx->pc=pc;BSTAT(hy_repl_hits[r]++);
  return hy_fn_table[r](ctx)?1:sagas_dispatch(ctx,pc);
 }
 return sagas_hybrid_dispatch(ctx,pc);
}

#pragma GCC visibility pop
