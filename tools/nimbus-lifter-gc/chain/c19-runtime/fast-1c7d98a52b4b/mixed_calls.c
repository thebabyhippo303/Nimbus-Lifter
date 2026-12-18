#pragma GCC visibility push(default)
#include "/home/charles-ruble/nimbus/runtime/nimbus-cpu-r2/include/cpu/cpu.h"
#include <stdint.h>
extern unsigned char sagas_dc_allow[];
extern unsigned sagas_dc_depth;
extern void (*sagas_dc_hook)(CPUState*,u32);
extern unsigned char sagas_llvm_native_allow[];
extern unsigned char hy_enabled[] __attribute__((weak));
extern unsigned long hy_repl_hits[] __attribute__((weak));
extern int sagas_hybrid_dc_call(CPUState*,u32);
/* Constants at the IR callsite let ThinLTO import this body and resolve both
   generated and replacement callees. State is committed only at guest calls. */
__attribute__((always_inline,visibility("hidden")))
int sagas_llvm_direct_try(CPUState*c,u32 target,void(*generated)(CPUState*),
                         int(*native)(CPUState*),u32 index,u32 leaf,u32 ret){
 unsigned w=(target-0x80003000u)>>2;
 int adapted=index!=UINT32_MAX && hy_enabled && hy_enabled[index];
 if(adapted ? !sagas_llvm_native_allow[w] : !sagas_dc_allow[w])return 0;
 if(sagas_dc_depth>=48 || c->downcount<=-4096)return 0;
 s64 before=c->downcount;c->downcount=0;sagas_dc_depth++;
 if(adapted){
  if(leaf){if(hy_repl_hits)hy_repl_hits[index]++;if(!native(c))generated(c);}
  else sagas_hybrid_dc_call(c,target);
 }else{if(sagas_dc_hook)sagas_dc_hook(c,target);generated(c);}
 sagas_dc_depth--;c->downcount+=before;
 return c->pc==ret && !c->exception && c->downcount>-4096;
}

#pragma GCC visibility pop
