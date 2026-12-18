# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compile P11 tri-state lowering against published R2; no production hook activation."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
from .test_schle import lifted
from ..backend.cprint import emit
from ..ir.effects import runtime_table, Effects
from ..passes.schle import schle, HookPolicy

PREFIX = r'''
#include "nimbus_cpu.h"
#include "nimbus_prelude.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int (*sagas_sc_hle)(NimbusCPU*,u32);
static int nimbus_sc_hle_try(NimbusCPU *cpu,u32 cia) { return sagas_sc_hle ? sagas_sc_hle(cpu,cia) : 0; }
'''
DRIVER = r'''
static int mode, called;
static int hook(NimbusCPU *c,u32 cia) {
    called++;
    assert(cia==0x80001000u && c->pc==cia && c->downcount==98);
    if(mode==0)return 0;
    c->downcount-=7;c->pc=cia+4;c->gpr[3]^=0xdeadbeefu;
    if(mode==2)c->exception=0x100;
    if(mode==3)c->pc=0x80003000u;
    return mode==1?1:mode==3?3:2;
}
int main(void) {
 unsigned comparisons=0;
 for(unsigned seed=0;seed<64;seed++) {
  NimbusCPU initial={0},a,b;
  initial.pc=0x80001000;initial.lr=0x80002000;initial.downcount=100;initial.gpr[3]=seed;
  initial.msr=0x32u|((seed&1)?0x8000u:0u);initial.srr0=seed;initial.srr1=~seed;
  for(int selected=-1;selected<=4;selected++) {
   a=initial;b=initial;called=0;mode=selected;sagas_sc_hle=selected<0?0:hook;
   candidate(&a);
   if(selected<=0) { base(&b);assert(!memcmp(&a,&b,sizeof a)); }
   else { assert(a.gpr[3]==(seed^0xdeadbeefu));assert(a.lr==initial.lr);
    assert(a.downcount==(selected==1?90:91));
    assert(a.pc==(selected==1?initial.lr:selected==3?0x80003000u:0x80001004u));
    assert(a.exception==(selected==2?0x100u:0u));
   }
   assert(called==(selected<0?0:1));comparisons++;
  }
  a=initial;b=initial;a.pc=b.pc=0x80001004;called=0;mode=1;sagas_sc_hle=hook;
  candidate(&a);base(&b);assert(!memcmp(&a,&b,sizeof a));assert(!called);comparisons++;
 }
 printf("{\"compiled_state_and_boundary_comparisons\":%u}\n",comparisons);return 0;
}
'''

def main():
 p=argparse.ArgumentParser();p.add_argument('--out',type=Path,required=True);p.add_argument('--runtime',type=Path,required=True);a=p.parse_args()
 a.out.mkdir(parents=True,exist_ok=False)
 fn=lifted([0x44000002,0x4e800020]);effects=runtime_table();effects.entries=dict(effects.entries)
 effects.entries['nimbus_sc_hle_try']=Effects(frozenset({'*'}),frozenset({'*'}),True,True,True)
 changed=schle(fn,effects,policy=HookPolicy(True,True))
 src=a.out/'lowering.c';src.write_text(PREFIX+emit(fn,'test',symbol='base',include_header=False)[0]+emit(changed,'test',symbol='candidate',include_header=False)[0]+DRIVER)
 command=['clang-20','-std=c11','-O2','-Wall','-Wextra','-Werror','-fsanitize=undefined','-fno-sanitize-recover=all','-ffp-contract=off','-fno-fast-math','-fno-strict-aliasing','-DNIMBUS_NO_FASTMEM','-DNIMBUS_NO_LEGACY_NAMES','-I'+str(a.runtime/'include'),str(src),str(a.runtime/'src/nimbus_cpu.c'),'-lm','-o',str(a.out/'lowering')]
 with (a.out/'compile.log').open('w') as log:subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,check=True)
 r=subprocess.run([str(a.out/'lowering')],capture_output=True,text=True);(a.out/'stdout.log').write_text(r.stdout);(a.out/'stderr.log').write_text(r.stderr)
 report={'qualified':False,'pass':r.returncode==0,'command':command,'source_sha256':hashlib.sha256(src.read_bytes()).hexdigest(),'scope':'Synthetic hook and real published runtime; null/refused fallback, accepted continuation, dispatcher-only exception/IRQ-like exit, unknown code fail-closed, direct blr entry.'}
 if r.returncode==0:report.update(json.loads(r.stdout))
 (a.out/'RESULT.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report));raise SystemExit(r.returncode)

if __name__=='__main__':main()
