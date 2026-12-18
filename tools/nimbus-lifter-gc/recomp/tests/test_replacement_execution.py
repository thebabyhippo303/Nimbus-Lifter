# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compile independent synthetic wrappers and exercise the public dispatch ABI."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from recomp.replacements import Entry,Registry
from recomp.backend import replacements,dispatch,hand
from recomp.frontend.ranges import FunctionRange


HEADER='''#include <stdint.h>
typedef uint32_t u32;
typedef struct NimbusCPU { u32 pc, lr, ram_size, result; int exception; } NimbusCPU;
typedef void (*NimbusFunction)(NimbusCPU *);
extern unsigned char nimbus_replacement_enabled_flags[];
int nimbus_ppc_host_call(NimbusCPU *,u32);
int nimbus_call(NimbusCPU *,u32);
void func_80001000(NimbusCPU *);
'''


class ReplacementExecutionTests(unittest.TestCase):
    def compile(self,root,*files):
        result=subprocess.run(['clang-20','-std=c11','-O2','-Wall','-Wextra','-Werror',
                               '-DNIMBUS_REPLACEMENT_STATS','-I'+str(root),
                               *map(str,files),'-o',str(root/'test')],capture_output=True,text=True)
        self.assertEqual(result.returncode,0,result.stderr)

    def run_program(self,root,disable=None):
        env=dict(os.environ);env.pop('HY_DISABLE',None)
        if disable is not None:env['HY_DISABLE']=disable
        result=subprocess.run([str(root/'test')],env=env,capture_output=True,text=True)
        self.assertEqual(result.returncode,0,result.stderr)

    def test_legacy_aliases_toggles_counters_and_exact_entries(self):
        entries=[Entry(0x80001000,'matched_c','hy_80001000',True,True,'test',{}),
                 Entry(0x80002000,'matched_c','hy_80002000',True,False,'test',{}),
                 Entry(0x80003000,'hand','func_80003000',True,False,'test',{})]
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);(root/'generated.h').write_text(HEADER)
            (root/'replacements.c').write_text(replacements.emit(Registry(entries),[e.address for e in entries]))
            self.compile(root,root/'replacements.c',Path(__file__).with_name('replacements_driver.c'))
            for disable in (None,'all','80002000'):self.run_program(root,disable)

    def test_empty_registry_dispatch_order_and_physical_alias(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);(root/'generated.h').write_text(HEADER)
            (root/'replacements.c').write_text(replacements.emit(Registry()))
            (root/'driver.c').write_text('''#include "generated.h"
#include <assert.h>
static u32 seen[4]; static unsigned calls; static int accept;
int nimbus_ppc_host_call(NimbusCPU *cpu,u32 address) {
    seen[calls++]=address; if(accept) {cpu->result=2;return 1;} return 0;
}
void func_80001000(NimbusCPU *cpu) {cpu->result=3;cpu->pc=cpu->lr;}
int main(void) {
    NimbusCPU cpu={.lr=0x80002000,.ram_size=0x1800000};
    assert(nimbus_call(&cpu,0x1000));
    assert(calls==2 && seen[0]==0x1000 && seen[1]==0x80001000);
    assert(cpu.result==3 && cpu.pc==cpu.lr);
    accept=1;calls=0;cpu.result=0;
    assert(nimbus_call(&cpu,0x80001000)); assert(calls==1 && cpu.result==2);
    accept=0;calls=0;cpu.result=0;
    assert(nimbus_call(&cpu,0x80001004));assert(cpu.result==3);
    calls=0;assert(!nimbus_call(&cpu,0x90001000));assert(calls==1);
    return 0;
}
''')
            for enabled in (False,True):
                (root/'dispatch.c').write_text(dispatch.emit([FunctionRange(0x80001000,0x80001008)],enabled))
                self.compile(root,root/'replacements.c',root/'dispatch.c',root/'driver.c')
                self.run_program(root)

    def test_hand_guard_precedes_writes_and_keeps_hidden_base(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)
            (root/'generated.h').write_text(HEADER)
            unit=root/'unit.c'
            unit.write_text('void func_80001000(NimbusCPU *cpu) {cpu->result=17;cpu->pc=cpu->lr;}\n')
            entry=Entry(0x80001000,'hand','func_80001000',True,False,'test',{},(str(unit),))
            hand.validate_sources(entry)
            base='#include "generated.h"\nvoid func_80001000_base(NimbusCPU *cpu) {cpu->result=9;}\n'
            source,_=hand.attach(base,[],entry,0);(root/'attached.c').write_text(source)
            (root/'driver.c').write_text('''#include "generated.h"
#include <assert.h>
unsigned char nimbus_replacement_enabled_flags[]={1};
int main(void) {
    NimbusCPU cpu={.pc=0x80001000,.lr=0x80002000};
    func_80001000(&cpu);assert(cpu.result==17 && cpu.pc==cpu.lr);
    cpu.pc=0x80001004;func_80001000(&cpu);assert(cpu.result==9);
    cpu.pc=0x80001000;nimbus_replacement_enabled_flags[0]=0;
    func_80001000(&cpu);assert(cpu.result==9 && cpu.pc==0x80001000);
    return 0;
}
''')
            self.compile(root,root/'attached.c',root/'driver.c');self.run_program(root)


if __name__=='__main__':unittest.main()
