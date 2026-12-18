#pragma GCC visibility push(default)
#define _XOPEN_SOURCE 700
#include "/home/charles-ruble/nimbus/runtime/nimbus-cpu-r2/include/cpu/cpu.h"
#include "/home/charles-ruble/sagas-gpu-test/llvm-core-20261022/compile_sources/opus-276726d50ce6/fastdeps/274a4f35bdf7/hy_rt.h"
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
 f->depth=hy_depth; f->dcdepth=sagas_dc_depth; f->parked_fpscr=guest?guest->fpscr:0; ++swaps;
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
 f->depth=hy_depth; f->dcdepth=sagas_dc_depth; f->parked_fpscr=guest->fpscr; hy_depth=0; ++swaps;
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
  if(sagas_dc_generated){ void (*g0)(CPUState*)=sagas_dc_generated(ctx->pc); if(g0){ ++inline_leaf; g0(ctx); continue; } }
  if(yield_point(ctx->pc) || staticrecomp_is_continuation(ctx->pc))break;
  int r=replacement(ctx->pc);
  if(r>=0 && sagas_hybrid_has_calls[r] && hy_depth>=8)break;
  ++inline_leaf;
  if(r>=0){  /* core-opt: replacement callee - direct table call instead of the dispatcher's switch */
   const u32 at=ctx->pc;hy_repl_hits[r]++;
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
 ++callouts;
 ctx->lr=TOKEN_BASE+4u*(u32)active;
 run_to_token(ctx,ctx->lr);
}
/* SAGAS_DC_TRY protocol for a statically-known hy_call target (see hy_rt.h). All return-0
   checks run before any guest-visible state changes, so the caller can fall back to
   hy_call_core. On entry the argument registers are already marshalled and hy_depth bumped. */
static int hy_direct_off;  /* SAGAS_DIRECTLINK=0: A/B kill switch, set in sagas_hybrid_init */
__attribute__((visibility("default"))) int sagas_hy_direct_run(CPUState* ctx,u32 target,void* fn,int is_repl) {
 if(hy_direct_off || active<0 || !fn || ctx->exception) return 0;
 if(hy_call_hook!=call_hook) return 0;  /* verifier L3: a recorder/other hook must see the call */
 if(yield_point(target) || staticrecomp_is_continuation(target)) return 0;
 if(sagas_dc_depth>=48u || ctx->downcount<=-(s64)4096) return 0;  /* SAGAS_DC_MAX_DEPTH / SAGAS_DC_BUDGET */
 /* Opus review: call_hook services events (strands) or parks at downcount <= -1024 BEFORE the first callee runs;
    defer to it there instead of running the callee with events overdue */
 if(!sagas_bridge_no_park && ctx->downcount <= -1024) return 0;
 if(is_repl){
  int r=replacement(target);
  if(r<0 || hy_fn_table[r]!=(int (*)(CPUState*))fn) return 0;  /* disabled or mismatched: dispatcher decides */
  if(sagas_hybrid_has_calls[r] && hy_depth>=8) return 0;      /* Opus review: call_hook parks here (depth limit) */
 } else {
  if(replacement(target)>=0) return 0;  /* dispatcher would run the replacement, not func_* */
  u32 w=(target-LOOKUP_BASE)>>2;
  if(target<LOOKUP_BASE || w>=LOOKUP_WORDS || !sagas_dc_allow[w]) return 0;
  if(!sagas_dc_generated || sagas_dc_generated(target)!=(void (*)(CPUState*))fn) return 0;  /* verifier L2 */
 }
 ++callouts;
 u32 token=TOKEN_BASE+4u*(u32)active;
 ctx->lr=token;
 ctx->pc=target;
 s64 before=ctx->downcount;
 ctx->downcount=0;                /* the callee's loops get their own slice, as from the dispatcher */
 sagas_dc_depth++;
 int failed=0;  /* verifier L1: as call_hook's loop: a replacement returning 0 -> sagas_dispatch; if that fails too, park */
 if(is_repl){ hy_repl_hits[replacement(target)]++; int rr=((int (*)(CPUState*))fn)(ctx); if(!rr && !sagas_dispatch(ctx,target)) failed=1; }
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
  ++entries;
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
  int r=replacement(pc);
  if(r>=0){ ctx->pc=pc;hy_repl_hits[r]++; if(hy_fn_table[r](ctx))return 1; }
  return sagas_dispatch(ctx,pc);
 }
 if(staticrecomp_is_continuation(pc)) k=(pc-TOKEN_BASE)/4u;
 else { int r=replacement(pc); if(r>=0 && sagas_hybrid_has_calls[r])k=available();
 else if(r>=0){  /* leaf replacement: call it directly instead of the ~5,900-case switch */
  ctx->pc=pc;hy_repl_hits[r]++;
  if(hy_fn_table[r](ctx))return 1;
  return sagas_dispatch(ctx,pc);
 }
 else return sagas_dispatch(ctx,pc); }
 const unsigned dd=sagas_dc_depth;  /* the dispatcher context's own direct-call depth (verifier L4) */
 active=k;fibers[k].state=1;hy_depth=fibers[k].depth;++swaps;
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
 for(int k=0;k<count;k++)free(fibers[k].stack);
}

const unsigned char sagas_hybrid_has_calls[]={1,1,1,1,0,0,0,0,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,0,0,0,1,1,1,0,0,1,1,1,0,1,0,1,1,0,0,0,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,1,1,0,0,0,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,1,1,1,1,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,1,0,0,1,1,0,1,1,0,1,0,0,0,0,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,1,0,0,1,1,1,1,1,1,0,0,1,1,1,1,1,0,1,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,0,1,1,1,1,1,0,1,0,1,1,1,0,0,0,0,1,1,1,1,1,1,1,1,1,0,0,1,0,0,0,1,1,1,1,1,0,0,1,0,0,0,0,1,0,1,1,0,1,1,1,0,0,1,1,1,1,1,0,1,1,0,0,1,1,0,0,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,1,1,0,1,1,1,1,1,0,1,1,1,0,0,1,1,1,1,0,0,1,1,0,0,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,1,0,0,0,1,1,0,1,0,1,0,0,0,0,0,1,1,1,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,1,1,1,1,1,0,1,0,1,1,0,1,1,1,1,1,0,0,1,1,0,1,0,1,1,1,1,1,1,1,1,0,0,1,1,1,1,0,1,1,1,0,0,1,1,0,1,1,0,0,0,0,0,0,0,0,0,1,0,0,1,1,1,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,1,1,1,1,1,1,1,1,0,1,1,0,0,1,1,1,1,1,0,1,1,1,0,0,1,1,1,1,0,0,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1,0,1,1,0,0,1,0,1,0,1,1,1,1,0,1,1,1,1,1,0,0,1,1,1,1,1,0,1,0,0,0,1,0,0,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,0,1,1,1,1,1,1,1,0,1,0,0,0,1,0,0,1,1,0,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,0,0,1,1,1,0,1,0,0,1,0,0,0,1,1,1,1,1,0,1,1,1,1,0,0,1,1,1,1,1,0,1,1,0,0,0,0,0,0,0,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,1,1,0,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,0,1,1,1,0,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0,0,0,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1,1,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,0,1,0,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,1,1,1,1,1,1,1,1,1,0,1,0,1,0,0,0,1,1,0,0,0,1,0,1,1,1,1,1,1,1,1,1,0,0,1,1,0,0,1,1,1,1,0,0,0,0,1,1,1,1,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,1,1,1,0,1,0,0,1,0,0,1,0,0,1,0,0,1,1,1,0,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,0,1,0,1,0,1,1,1,1,1,1,0,1,1,0,0,0,0,1,0,1,0,0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,1,0,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,0,0,0,0,1,1,0,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,0,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,0,0,0,1,1,1,0,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,1,0,1,0,0,1,0,1,0,0,0,1,1,0,0,1,0,0,1,0,0,1,0,0,1,0,0,1,0,0,1,0,1,0,1,0,0,1,0,0,1,0,0,0,0,1,1,1,1,1,1,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,0,0,0,1,1,0,0,0,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,1,0,0,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,0,1,1,1,1,1,1,1,0,1,0,1,0,0,0,1,1,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,1,1,1,1,1,0,1,0,1,1,0,0,0,0,1,1,1,1,1,1,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,1,1,1,0,0,0,1,1,1,0,1,1,1,1,1,1,1,1,1,0,0,1,1,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,0,1,0,0,1,1,1,1,0,1,1,1,1,0,1,1,0,1,1,1,1,1,0,0,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,0,0,1,0,0,1,0,1,0,1,1,0,0,1,1,1,1,0,0,1,1,1,1,0,0,0,0,1,1,1,1,1,1,0,0,1,1,0,1,0,1,1,1,1,1,1,1,1,1,0,1,0,1,1,0,1,1,0,1,0,0,1,1,1,0,1,1,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,1,1,0,0,0,1,0,1,0,1,0,1,1,1,0,0,0,1,1,0,1,0,1,1,0,1,0,0,1,0,0,0,0,1,0,0,1,1,1,1,1,1,1,1,0,1,1,0,0,0,1,1,1,0,0,1,0,0,0,1,0,1,1,1,1,1,1,1,1,1,0,0,0,0,1,0,0,1,1,0,1,1,0,1,0,0,1,0,0,0,0,1,1,0,1,1,1,0,1,1,1,1,1,1,0,0,0,0,1,0,1,0,0,1,0,0,1,0,1,1,1,1,1,0,0,1,1,1,0,0,0,0,0,1,1,1,1,0,0,0,0,0,1,1,1,1,1,1,1,1,0,1,1,0,1,1,0,1,1,0,1,1,0,1,1,0,1,1,0,1,1,0,1,1,0,1,1,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,0,0,0,1,0,0,0,0,1,0,0,1,0,0,1,1,1,0,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,1,1,1,1,0,1,1,0,1,1,1,1,1,1,1,1,0,0,0,0,1,0,0,0,1,0,0,0,1,0,0,0,0,0,0,0,1,1,0,1,1,1,0,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,0,1,0,0,0,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,0,1,0,0,0,0,1,1,1,1,0,1,0,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,0,0,1,0,0,0,1,1,1,1,1,0,1,1,0,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,0,0,1,1,0,0,0,1,1,0,0,1,1,1,1,1,1,1,0,0,0,0,0,0,1,1,1,1,1,1,1,1,0,0,1,1,0,1,1,0,1,1,0,0,1,0,0,0,0,0,0,0,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,0,0,0,0,0,0,0,0,1,0,1,1,0,1,1,1,0,0,0,0,1,1,0,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,0,1,1,1,1,0,1,1,0,0,0,0,1,1,1,1,1,1,0,1,1,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,0,0,0,0,1,1,1,1,1,1,0,0,1,1,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,0,1,0,1,1,0,1,1,0,0,1,1,0,0,0,1,1,0,0,1,1,0,1,1,1,1,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,0,1,1,0,0,1,1,1,0,1,1,1,1,0,0,1,0,0,0,0,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0,1,1,1,1,1,1,1,1,1,1,0,1,0,0,0,1,1,0,0,1,1,1,1,1,0,1,1,0,0,0,1,1,1,1,0,0,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,0,0,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,0,0,0,0,0,1,1,1,0,1,1,1,0,1,0,1,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,1,1,0,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,0,0,1,0,1,1,1,0,0,0,0,1,1,1,1,1,0,1,1,0,1,0,1,0,1,1,1,0,0,0,0,1,1,0,0,1,0,0,1,1,1,1,1,1,1,0,1,1,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,0,1,0,0,0,1,0,0,0,1,1,0,0,0,1,0,0,0,1,1,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,1,1,0,0,0,0,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,1,1,1,1,1,0,0,1,0,0,0,1,1,1,1,0,0,0,0,0,0,0,1,0,0,0,0,0,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,0,1,0,0,1,1,1,1,1,1,0,1,1,1,0,0,0,0,0,0,0,1,0,0,1,1,1,1,1,1,0,1,0,1,0,0,0,0,1,1,1,1,0,1,1,1,1,1,1,0,0,1,1,1,0,0,0,1,1,0,0,1,0,1,1,0,0,1,1,1,0,1,1,0,1,0,0,1,1,0,0,0,1,1,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,1,1,1,1,0,0,0,1,1,1,0,1,1,1,1,1,0,1,1,1,1,1,0,0,1,0,0,1,0,1,1,1,0,1,0,1,1,0,0,0,0,0,0,1,1,0,0,0,0,0,0,0,0,0,1,1,1,0,1,1,1,1,1,1,0,0,1,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,0,1,1,0,0,0,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,0,0,0,1,1,1,1,1,1,1,0,1,1,1,0,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,1,0,1,0,0,1,1,0,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1,1,0,1,1,0,1,1,1,1,1,0,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,0,1,1,0,0,0,1,1,1,1,0,1,1,1,1,0,0,1,0,0,0,0,0,0,1,1,1,0,0,0,0,0,1,0,0,1,1,0,0,0,0,1,1,1,0,1,1,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0,1,1,1,1,0,1,0,0,0,1,0,1,0,0,1,1,0,1,1,1,0,1,1,0,1,1,1,1,0,0,0,0,1,1,1,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,0,0,1,1,1,1,1,1,0,1,1,1,1,1,1,0,1,0,0,1,0,1,1,1,1,0,0,1,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0,0,0,0,0,1,1,0,1,1,1,1,1,0,0,0,0,0,0,0,0,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,0,1,1,0,0,1,1,0,0,1,1,0,1,1,0,0,1,1,1,0,1,0,0,0,0,1,1,1,1,0,1,1,1,1,0,0,0,0,0,1,1,0,0,1,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,0,0,1,1,0,1,1,1,1,0,0,1,1,0,1,1,1,1,0,0,1,0,0,0,0,1,0,0,1,0,0,0,1,1,1,0,0,1,0,0,1,0,0,0,0,1,1,1,1,1,1,1,0,1,0,1,0,0,0,0,0,1,1,0,1,0,0,0,0,0,1,1,0,0,1,1,1,1,0,1,1,1,1,0,0,1,1,0,1,0,0,0,1,1,0,0,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,0,1,1,0,0,0,0,0,0,0,0,1,1,1,0,1,0,0,1,0,1,1,1,1,1,1,1,0,1,1,1,1,0,0,0,0,0,0,0,0,0,0,1,1,1,1,0,1,1,1,1,1,1,1,1,0,0,0,0,0,0,0,1,1,1,1,1,0,1,1,0,1,0,1,0,1,0,1,1,1,1,1,1,1,0,1,0,1,1,1,1,0,0,1,1,1,1,1,1,1,1,1,0,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,0,1,0,1,1,1,1,0,0,0,0,1,0,0,1,1,1,1,1,0,1,1,1,1,1,0,1,1,1,1,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,1,0,0,1,1,1,1,1,1,0,0,0,1,0,1,0,1,1,1,1,1,1,1,0,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,1,1,1,1,0,1,0,1,0,0,1,0,0,0,0,1,0,0,1,0,1,0,0,1,0,1,1,1,0,0,1,1,1,1,1,0,0,0,0,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,1,0,1,1,0,0,0,0,0,0,1,0,1,1,1,0,1,0,0,1,1,0,0,1,0,1,1,1,1,1,0,1,1,1,1,1,0,1,0,0,1,0,0,1,1,1,1,0,1,1,1,1,0,1,1,1,1,1,0,1,0,0,1,1,1,0,1,1,0,0,0,1,1,0,0,0,1,1,0,0,0,0,0,1,1,1,1,0,1,0,1,0,1,0,1,0,1,1,0,1,0,1,1,1,0,1,0,0,1,0,0,0,0,0,0,0,0,0,1,0,0,1,0,0,1,0,0,0,0,0,1,1,0,0,1,1,1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,0,1,1,0,1,1,1,1,1,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,0,0,1,0,1,1,0,0,1,1,1,1,0,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,0,1,1,0,0,1,1,1,1,1,0,1,1,0,1,1,1,1,1,1,0,1,1,0,0,1,1,0,0,0,0,0,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,0,1,1,0,1,1,0,0,0,0,0,0,0,0,0,1,1,1,0,0,0,0,1,1,1,1,0,1,1,1,0,0,0,1,0,1,1,1,1,1,1,1,1,0,1,1,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,1,0,1,1,1,0,0,0,0,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0,1,1,0,0,0,1,1,0,1,1,1,0,0,0,0,1,1,0,1,1,1,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1,0};
_Static_assert(sizeof(sagas_hybrid_has_calls)==5935,"replacement call metadata");


/* core-opt: in-place leaf replacement call for the transformed tree
   (tree-dcx sagas_dc_leaf.c); 0 when pc is not an enabled leaf replacement. */
__attribute__((visibility("default"))) int sagas_hybrid_leaf_call(CPUState* ctx,u32 pc){
 int r=replacement(pc);
 if(r<0||sagas_hybrid_has_calls[r])return 0;
 ctx->pc=pc;hy_repl_hits[r]++;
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
  ctx->pc=pc;hy_repl_hits[r]++;
  if(hy_fn_table[r](ctx))return 1;
  return sagas_dispatch(ctx,pc);
 }
 if(yield_point(pc))return 0;
 if(active>=0){
  if(hy_depth>=8)return 0;
  ctx->pc=pc;hy_repl_hits[r]++;
  return hy_fn_table[r](ctx)?1:sagas_dispatch(ctx,pc);
 }
 return sagas_hybrid_dispatch(ctx,pc);
}

#pragma GCC visibility pop
