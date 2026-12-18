# Copyright (c) 2026 The Nimbus Project. All rights reserved.
from dataclasses import replace
from pathlib import Path
import struct
import subprocess
import tempfile
from types import SimpleNamespace
import unittest

from recomp.backend.cprint import emit
from recomp.frontend.dol import Image,Section
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from recomp.ir.effects import Effects
from recomp.ir.ops import Expr,Function,InstructionIR,MemoryAccess,Node,Type,Value,const,expr
from recomp.ir.verify import verify
from recomp.passes.promote import promote


def effect(reads=(),writes=(),raises=False,dispatch=False):
    return Effects(frozenset(reads),frozenset(writes),raises,dispatch,False)


class TestEffects:
    def __init__(self,entries=None):
        self.entries={'observer':effect(('gpr',),('gpr[3]',)),
                      'writer':effect((),('gpr[4]',)),
                      'wildcard':effect(('*',),('*',)),
                      'fault':effect((),('pc','exception'),True),
                      'pure':effect(),**(entries or {})}
    def lookup(self,name):
        if name not in self.entries:raise ValueError('no runtime effects for '+name)
        return self.entries[name]


def state(slot):return expr('state',slot)
def write(slot,value):return Node('write',(slot,value))
def add(left,right):return expr('+',left,right)


def function(start,rows,return_points=()):
    instructions=[]
    for index,nodes in enumerate(rows):
        instruction=SimpleNamespace(address=start+4*index,word=0,name='addi')
        instructions.append(InstructionIR(instruction,list(nodes),cost=1,block=start))
    return Function(FunctionRange(start,start+4*len(rows)),instructions,return_points,frozenset())


def lifted(start,words):
    image=Image((Section(0,start,struct.pack('>'+str(len(words))+'I',*words),True),),start)
    return build(image,FunctionRange(start,start+4*len(words)))


def all_nodes(nodes):
    for node in nodes:
        yield node
        if node.op=='if':yield from all_nodes(node.args[1]);yield from all_nodes(node.args[2])


def observer_function():
    result=Value(0,Type.U32)
    first=[write('gpr[3]',add(state('gpr[3]'),const(1))),write('gpr[4]',const(20)),
           Node('if',(expr('&',state('gpr[6]'),const(1)),
                      (Node('call',('observer',(const(1),)),result),write('gpr[5]',result)),
                      (Node('call',('writer',(const(30),))),write('gpr[5]',state('gpr[4]'))))),
           Node('call',('wildcard',())),write('gpr[8]',state('gpr[31]')),
           write('gpr[3]',add(state('gpr[3]'),const(5))),
           write('gpr[7]',expr('helper','value_mix',state('gpr[3]'),state('gpr[4]'))),
           Node('call',('fault',(expr('&',state('gpr[6]'),const(2)),))),
           Node('if',(state('exception'),(write('gpr[9]',const(111)),Node('return',())),()))]
    last=[write('gpr[3]',add(state('gpr[3]'),const(2))),write('pc',state('lr')),Node('return',())]
    return function(0x80001000,[first,last])


def alias_function():
    value=Value(0,Type.U32)
    first=[write('gpr[3]',const(100)),Node('array_write',('gpr',state('gpr[4]'),const(77))),
           Node('let',(expr('array_state','gpr',const(3)),),value),write('gpr[5]',value),
           write('gpr[10]',expr('array_state','gpr',expr('select',
                 expr('array_state','gpr',const(6)),const(3),const(4)))),
           Node('if',(expr('array_state','gpr',const(6)),
                      (write('gpr[3]',const(200)),),(write('gpr[3]',const(300)),)))]
    last=[write('gpr[7]',add(state('gpr[3]'),const(1))),write('pc',state('lr')),Node('return',())]
    return function(0x80002000,[first,last])


HEADER='''#ifndef PROMOTION_STUB_H
#define PROMOTION_STUB_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
typedef uint32_t u32; typedef uint64_t u64; typedef int32_t s32; typedef int64_t s64;
typedef float f32; typedef double f64;
typedef struct NimbusCPU {
    u32 gpr[32],pc,lr,ctr,cr,xer,exception;
    s64 downcount;
    u32 trace[64],trace_count;
} NimbusCPU;
typedef void (*NimbusFunction)(NimbusCPU *);
u32 observer(NimbusCPU *,u32);
void writer(NimbusCPU *,u32);
void wildcard(NimbusCPU *);
void fault(NimbusCPU *,u32);
void indirect_watch(NimbusCPU *,u32,u32);
#define NIMBUS_TEST_INDIRECT(target,ret) indirect_watch(cpu,(target),(ret))
static inline u32 value_mix(u32 left,u32 right) {return (left^0x12345678u)+right;}
#endif
'''


DRIVER='''
#include <assert.h>
static void snapshot(NimbusCPU *cpu,u32 tag) {
    assert(cpu->trace_count+6<=64);
    u32 *out=cpu->trace+cpu->trace_count;cpu->trace_count+=6;
    out[0]=tag;out[1]=cpu->gpr[3];out[2]=cpu->gpr[4];out[3]=cpu->gpr[5];
    out[4]=cpu->pc;out[5]=(u32)cpu->downcount;
}
u32 observer(NimbusCPU *cpu,u32 tag) {snapshot(cpu,tag);cpu->gpr[3]+=10;return cpu->gpr[3]^tag;}
void writer(NimbusCPU *cpu,u32 value) {cpu->gpr[4]=value;}
void wildcard(NimbusCPU *cpu) {snapshot(cpu,7);cpu->gpr[3]^=0x55;cpu->gpr[4]+=7;cpu->gpr[31]=0xAA;}
void fault(NimbusCPU *cpu,u32 raise) {snapshot(cpu,9);if(raise) {cpu->exception|=1;cpu->pc=0x300;}}
void indirect_watch(NimbusCPU *cpu,u32 target,u32 ret) {
    (void)target;(void)ret;snapshot(cpu,11);cpu->gpr[3]+=5;
}
static NimbusCPU initial(unsigned seed,u32 pc,s64 budget) {
    NimbusCPU cpu;memset(&cpu,0,sizeof(cpu));
    for(unsigned i=0;i<32;++i) cpu.gpr[i]=seed*100+i;
    cpu.gpr[4]=(seed%4==0 ? 3u : seed%4==1 ? 5u : seed%4==2 ? 7u : 31u);
    cpu.gpr[6]=seed%4;cpu.lr=0xDEAD0000;cpu.ctr=3;cpu.cr=0x98765432;cpu.xer=0x81234567;
    cpu.pc=pc;cpu.downcount=budget;return cpu;
}
static NimbusCPU compare(NimbusFunction raw,NimbusFunction promoted,unsigned seed,u32 pc,s64 budget) {
    NimbusCPU before=initial(seed,pc,budget),left,right;
    memcpy(&left,&before,sizeof(left));memcpy(&right,&before,sizeof(right));
    raw(&left);promoted(&right);
    assert(memcmp(&left,&right,sizeof(left))==0);
    assert(left.cr==before.cr && left.xer==before.xer);
    return right;
}
int main(void) {
    for(unsigned seed=1;seed<=32;++seed) {
        for(unsigned entry=0;entry<=2;++entry) {
            NimbusCPU cpu=compare(OBSERVER_RAW,OBSERVER_PROMOTED,seed,0x80001000u+4*entry,1000);
            if(entry==0) {
                u32 value=seed*100+4;
                if(seed&1) value+=10;
                value^=0x55;value+=5;
                assert(cpu.gpr[3]==value+((seed&2) ? 0u : 2u));
                assert(cpu.gpr[4]==((seed&1) ? 27u : 37u));
                assert(cpu.gpr[8]==0xAA && cpu.gpr[31]==0xAA);
                assert(cpu.gpr[7]==value_mix(value,cpu.gpr[4]));
                assert(cpu.pc==((seed&2) ? 0x300u : 0xDEAD0000u));
                assert(cpu.gpr[9]==((seed&2) ? 111u : seed*100+9));
                assert(cpu.trace[1]==seed*100+4); /* first helper sees current local writes */
            }
            compare(ALIAS_RAW,ALIAS_PROMOTED,seed,0x80002000u+4*entry,1000);
        }
        NimbusCPU alias=compare(ALIAS_RAW,ALIAS_PROMOTED,seed,0x80002000u,1000);
        assert(alias.gpr[3]==((seed%4) ? 200u : 300u));
        assert(alias.gpr[5]==((seed%4==0) ? 77u : 100u));
        assert(alias.gpr[7]==alias.gpr[3]+1);
        assert(alias.gpr[10]==((seed%4) ? 100u : 3u));
        for(int budget=-257;budget<=-253;++budget)
            for(unsigned entry=0;entry<=3;++entry)
                compare(LOOP_RAW,LOOP_PROMOTED,seed,0x80003000u+4*entry,budget);
        NimbusCPU loop=compare(LOOP_RAW,LOOP_PROMOTED,seed,0x80003000,1000);
        assert(loop.gpr[3]==seed*100+6 && loop.ctr==0 && loop.pc==0xDEAD0000);
        for(unsigned entry=0;entry<=5;++entry) {
            compare(RESUME_RAW,RESUME_PROMOTED,seed,0x80004000u+4*entry,1000);
            compare(RESUME_RAW,RESUME_PROMOTED,seed,0x80004000u+4*entry,-256);
        }
        NimbusCPU resume=compare(RESUME_RAW,RESUME_PROMOTED,seed,0x80004000,-256);
        assert(resume.gpr[3]==seed*100+4 && resume.pc==0x80004008);
        assert(resume.gpr[4]==initial(seed,0,0).gpr[4]);
        NimbusCPU fall=compare(FALL_RAW,FALL_PROMOTED,seed,0x80005000,1000);
        assert(fall.gpr[3]==123 && fall.pc==0x80005004);
        compare(FALL_RAW,FALL_PROMOTED,seed,0x80005004,1000);
        NimbusCPU indirect=compare(INDIRECT_RAW,INDIRECT_PROMOTED,seed,0x80006000,1000);
        assert(indirect.gpr[3]==45 && indirect.gpr[4]==45 && indirect.trace[1]==40);
    }
    return 0;
}
'''


class PromotionTests(unittest.TestCase):
    def test_effect_barriers_are_selective_and_unknown_helpers_fail(self):
        fn=function(0x80001000,[[write('gpr[3]',const(1)),write('gpr[4]',const(2)),
                                Node('call',('writer',(const(30),))),Node('call',('observer',(const(1),))),
                                Node('return',())]])
        result=promote(fn,TestEffects())
        self.assertEqual(result.promoted_slots,('gpr[3]','gpr[4]'))
        self.assertEqual(result.written_slots,('gpr[3]','gpr[4]'))
        nodes=result.instructions[0].nodes
        writer_index=next(i for i,node in enumerate(nodes) if node.op=='call' and node.args[0]=='writer')
        self.assertEqual(nodes[writer_index-1].op,'state_flush')
        self.assertEqual(nodes[writer_index-1].args,(('gpr[4]',),))
        self.assertEqual(nodes[writer_index+1].args,(('gpr[4]',),))
        observer_index=next(i for i,node in enumerate(nodes) if node.op=='call' and node.args[0]=='observer')
        self.assertEqual(nodes[observer_index-1].op,'state_flush')
        self.assertEqual(nodes[observer_index-1].args,(('gpr[3]',),))
        self.assertEqual(nodes[observer_index+1].args,(('gpr[3]',),))
        self.assertEqual(fn.promoted_slots,())
        self.assertEqual(fn.instructions[0].nodes[0].op,'write')
        unknown=function(0x80001000,[[Node('call',('unlisted',()))]])
        with self.assertRaisesRegex(ValueError,'no runtime effects'):promote(unknown,TestEffects())
        dispatch=function(0x80001000,[[write('gpr[3]',const(1)),
                                      Node('call',('dispatch',())),Node('return',())]])
        synchronized=promote(dispatch,TestEffects({'dispatch':effect(dispatch=True)})).instructions[0].nodes
        position=next(i for i,node in enumerate(synchronized) if node.op=='call')
        self.assertEqual(synchronized[position-1].op,'state_flush')
        self.assertEqual(synchronized[position+1].op,'state_reload')

    def test_memory_metadata_and_original_effect_provenance_survive(self):
        memory=MemoryAccess(32,'read','ram')
        value=Value(0,Type.U32)
        fn=function(0x80001000,[[write('gpr[3]',const(1)),Node('call',('nimbus_mem_read32',(const(0),)),value,memory,'raw'),
                                write('gpr[4]',value),Node('return',())]])
        result=promote(fn,TestEffects({'nimbus_mem_read32':effect(('*',),('*',),True,True)}))
        call=next(node for node in result.instructions[0].nodes if node.op=='call')
        self.assertIs(call.memory,memory)
        self.assertEqual(call.producer,'raw')
        self.assertTrue(all(node.producer=='promote' for node in result.instructions[0].nodes if node.op in ('state_flush','state_reload','local_write')))

    def test_dynamic_condition_is_captured_before_branch_local_writes(self):
        result=promote(alias_function(),TestEffects())
        nodes=result.instructions[0].nodes
        branch=next(node for node in nodes if node.op=='if')
        self.assertIsInstance(branch.args[0],Value)
        position=nodes.index(branch)
        self.assertEqual(nodes[position-1].op,'state_reload')
        self.assertEqual(nodes[position-2].op,'let')
        self.assertEqual(nodes[position-3].op,'state_reload')
        self.assertTrue(all(child.op=='local_write' for child in branch.args[1]+branch.args[2]))
        destination=next(i for i,node in enumerate(nodes) if node.op=='write' and node.args[0]=='gpr[10]')
        self.assertEqual(nodes[destination-1].op,'state_flush')
        self.assertEqual(nodes[destination+1].op,'state_reload')
        verify(result,TestEffects())

    def test_verifier_rejects_missing_locals_wrong_types_and_transfers(self):
        fn=function(0x80001000,[[Node('return',())]])
        for node in (write('gpr[3]',Expr('local',('gpr[3]',))),
                     Node('local_write',('gpr[3]',const(1))),
                     Node('state_flush',(('gpr[3]',),))):
            with self.subTest(node=node),self.assertRaisesRegex(ValueError,'local'):
                verify(replace(fn,instructions=[replace(fn.instructions[0],nodes=[node])]))
        typed=replace(fn,promoted_slots=('gpr[3]',))
        for node in (Node('local_write',('gpr[3]',const(1,Type.F64))),
                     write('gpr[4]',Expr('local',('gpr[3]',),Type.F64))):
            with self.subTest(node=node),self.assertRaisesRegex(ValueError,'type'):
                verify(replace(typed,instructions=[replace(typed.instructions[0],nodes=[node])]))
        with self.assertRaisesRegex(ValueError,'canonical GPR'):verify(replace(fn,promoted_slots=('cr',)))
        with self.assertRaisesRegex(ValueError,'written promoted slots'):
            verify(replace(fn,written_slots=('gpr[3]',)))

    def _read_only_fixture(self):
        effects=TestEffects({
            'pure_fp':effect(('host_fp_environment',),()),
            'observe3':effect(('gpr[3]',),('gpr[4]','memory')),
            'fault_probe':effect(('gpr[3]','gpr[5]','gpr[6]'),('pc','exception','memory'),True),
        })
        fn=function(0x80007000,[
            [write('gpr[3]',const(11)),write('gpr[7]',state('gpr[4]')),
             Node('call',('pure_fp',())),Node('call',('observe3',(const(700),))),
             write('gpr[5]',state('gpr[4]')),
             Node('array_write',('gpr',const(4),const(44))),
             write('gpr[6]',state('gpr[4]')),
             Node('call',('fault_probe',(state('gpr[9]'),))),
             Node('if',(state('exception'),(Node('return',()),),())),
             write('gpr[3]',const(99)),Node('return',())],
        ])
        promoted=promote(fn,effects)
        self.assertEqual(promoted.written_slots,('gpr[3]','gpr[5]','gpr[6]','gpr[7]'))
        self.assertIn('gpr[4]',promoted.promoted_slots)
        self.assertIn('gpr[9]',promoted.promoted_slots)
        nodes=promoted.instructions[0].nodes
        index=lambda name:next(i for i,node in enumerate(nodes) if node.op=='call' and node.args[0]==name)
        self.assertNotEqual(nodes[index('pure_fp')-1].op,'state_flush')
        self.assertEqual(nodes[index('observe3')-1].args,(('gpr[3]',),))
        self.assertEqual(nodes[index('observe3')+1].args,(('gpr[4]',),))
        self.assertEqual(nodes[index('fault_probe')-1].args,(('gpr[6]',),))
        self.assertTrue(all('gpr[4]' not in node.args[0] for node in nodes if node.op=='state_flush'))
        verify(promoted,effects)
        return fn,promoted,effects

    def test_read_only_slots_and_exact_observer_flushes(self):
        self._read_only_fixture()

    def test_compiled_read_only_reload_selective_observer_and_fault_exit(self):
        fn,promoted,_=self._read_only_fixture()
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);(root/'funcs').mkdir()
            declarations='''void pure_fp(NimbusCPU *cpu);
void observe3(NimbusCPU *cpu,u32 value);
void fault_probe(NimbusCPU *cpu,u32 raise);
'''
            (root/'generated.h').write_text(HEADER.replace('#endif\n',declarations+'#endif\n'))
            names=[]
            for suffix,version in (('raw',fn),('promoted',promoted)):
                name=f'func_80007000_{suffix}'
                source,_=emit(version,'selective-flush-test',name)
                (root/'funcs'/(name+'.c')).write_text(source)
                names.append(name)
                if suffix=='promoted':self.assertNotIn('cpu->gpr[4] = n_gpr_4;',source)
            driver=f'''#include <assert.h>
#include <string.h>
#include "funcs/{names[0]}.c"
#include "funcs/{names[1]}.c"
static unsigned pure_calls;
void pure_fp(NimbusCPU *cpu) {{(void)cpu; ++pure_calls;}}
void observe3(NimbusCPU *cpu,u32 value) {{cpu->trace[0]=cpu->gpr[3];cpu->gpr[4]=value;}}
void fault_probe(NimbusCPU *cpu,u32 raise) {{
    cpu->trace[1]=cpu->gpr[3];cpu->trace[2]=cpu->gpr[5];cpu->trace[3]=cpu->gpr[6];
    if (raise) {{cpu->exception=1;cpu->pc=0x300u;}}
}}
int main(void) {{
    for (unsigned seed=0;seed<8;++seed) {{
        NimbusCPU before={{0}},left,right;
        before.pc=0x80007000u;before.downcount=100;
        before.gpr[4]=seed+4;before.gpr[9]=seed&1u;
        memcpy(&left,&before,sizeof(left));memcpy(&right,&before,sizeof(right));
        {names[0]}(&left);{names[1]}(&right);
        assert(memcmp(&left,&right,sizeof(left))==0);
        assert(right.gpr[7]==seed+4 && right.gpr[4]==44 && right.gpr[5]==700 && right.gpr[6]==44);
        assert(right.trace[0]==11 && right.trace[1]==11 && right.trace[2]==700 && right.trace[3]==44);
        assert(right.gpr[3]==((seed&1u)?11u:99u));
        if (seed&1u) assert(right.exception==1 && right.pc==0x300u);
    }}
    assert(pure_calls==16);
    return 0;
}}
'''
            (root/'driver.c').write_text(driver)
            compiled=subprocess.run(['clang-20','-std=c11','-O2','-Wall','-Wextra','-Werror',
                                     str(root/'driver.c'),'-o',str(root/'test')],capture_output=True,text=True)
            self.assertEqual(compiled.returncode,0,compiled.stderr)
            result=subprocess.run([str(root/'test')],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)

    def test_compiled_conditional_may_write_helper_preserves_dirty_local(self):
        # The runtime summary says MAY write gpr[4]. If flag is false, a
        # post-call reload must preserve the local 20 through a pre-call flush.
        fn=function(0x8000E000,[[write('gpr[4]',const(20)),
                                  Node('call',('writer',(state('gpr[6]'),))),
                                  write('gpr[5]',state('gpr[4]')),Node('return',())]])
        promoted=promote(fn,TestEffects())
        nodes=promoted.instructions[0].nodes
        call=next(i for i,node in enumerate(nodes) if node.op=='call')
        self.assertEqual(nodes[call-1].op,'state_flush')
        self.assertEqual(nodes[call-1].args,(('gpr[4]',),))
        self.assertEqual(nodes[call+1].op,'state_reload')
        self.assertEqual(nodes[call+1].args,(('gpr[4]',),))
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);(root/'funcs').mkdir()
            (root/'generated.h').write_text(HEADER)
            for label,version in (('raw',fn),('candidate',promoted)):
                symbol=f'func_8000E000_{label}'
                source,_=emit(version,'may-write-helper-test',symbol)
                (root/'funcs'/(symbol+'.c')).write_text(source)
            driver='''#include <assert.h>
#include <string.h>
#include "funcs/func_8000E000_raw.c"
#include "funcs/func_8000E000_candidate.c"
void writer(NimbusCPU *cpu, u32 flag) { if (flag) cpu->gpr[4]=77u; }
int main(void) {
    for (u32 flag=0;flag<2;++flag) {
        NimbusCPU before={0},left,right;
        before.pc=0x8000E000u;before.downcount=100;
        before.gpr[4]=5u;before.gpr[6]=flag;
        memcpy(&left,&before,sizeof(left));memcpy(&right,&before,sizeof(right));
        func_8000E000_raw(&left);func_8000E000_candidate(&right);
        assert(memcmp(&left,&right,sizeof(left))==0);
        assert(right.gpr[4]==(flag?77u:20u) && right.gpr[5]==right.gpr[4]);
    }
    return 0;
}
'''
            (root/'driver.c').write_text(driver)
            compiled=subprocess.run(['clang-20','-std=c11','-O2','-Wall','-Wextra','-Werror',
                                     str(root/'driver.c'),'-o',str(root/'test')],capture_output=True,text=True)
            self.assertEqual(compiled.returncode,0,compiled.stderr)
            result=subprocess.run([str(root/'test')],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)

    def test_compiled_may_dirty_joins_backedges_entries_and_aliases(self):
        effects=TestEffects({'watch':effect(('gpr[3]',),())})
        branch=function(0x80008000,[[
            Node('if',(state('gpr[4]'),
                       (write('gpr[3]',const(7)),Node('call',('watch',()))),
                       (Node('call',('watch',())),))),Node('return',()),
        ]])
        join=function(0x80009000,[
            [Node('if',(state('gpr[4]'),(write('gpr[3]',const(20)),),()))],
            [Node('call',('watch',())),Node('return',())],
        ])
        terminate=function(0x8000A000,[
            [Node('if',(state('gpr[4]'),
                        (write('gpr[3]',const(30)),Node('jump',(0x8000A008,))),
                        (Node('return',()),)))],
            [Node('call',('watch',())),Node('return',())],
            [Node('call',('watch',())),Node('return',())],
        ])
        loop=function(0x8000B000,[
            [Node('call',('watch',())),Node('jump',(0x8000B004,))],
            [write('gpr[3]',add(state('gpr[3]'),const(1))),
             Node('if',(expr('<',state('gpr[3]'),const(3),type=Type.BOOL),
                        (Node('jump',(0x8000B000,)),),(Node('return',()),)))],
        ])
        alias=function(0x8000C000,[
            [write('gpr[3]',const(11)),Node('array_write',('gpr',const(3),const(55))),
             Node('call',('watch',())),Node('return',())],
        ])
        resume=function(0x8000D000,[
            [write('gpr[3]',const(77)),write('pc',const(0x8000D004)),Node('resume',())],
            [Node('call',('watch',())),Node('return',())],
        ],return_points=(0x8000D004,))
        resume.instructions[0].instruction.name='bclr'
        cases={'BRANCH':branch,'JOIN':join,'TERMINATE':terminate,'LOOP':loop,
               'ALIAS':alias,'RESUME':resume}
        promoted={name:promote(fn,effects) for name,fn in cases.items()}

        child=promoted['BRANCH'].instructions[0].nodes[0]
        self.assertEqual(child.op,'if')
        self.assertEqual([node.op for node in child.args[1]],['local_write','state_flush','call'])
        self.assertEqual([node.op for node in child.args[2]],['call'])
        self.assertEqual(promoted['JOIN'].instructions[1].nodes[0].args,(('gpr[3]',),))
        self.assertEqual(promoted['TERMINATE'].instructions[1].nodes[0].op,'call')
        self.assertEqual(promoted['TERMINATE'].instructions[2].nodes[0].args,(('gpr[3]',),))
        self.assertEqual(promoted['LOOP'].instructions[0].nodes[0].args,(('gpr[3]',),))
        self.assertEqual(promoted['RESUME'].instructions[1].nodes[0].args,(('gpr[3]',),))
        self.assertEqual([node.op for node in promoted['ALIAS'].instructions[0].nodes
                          if node.op=='state_flush'],['state_flush'])

        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);(root/'funcs').mkdir()
            (root/'generated.h').write_text(HEADER.replace('#endif\n',
                'void watch(NimbusCPU *cpu);\n#endif\n'))
            includes=[];symbols={}
            for name,fn in cases.items():
                symbols[name]={}
                for label,version in (('RAW',fn),('PROMOTED',promoted[name])):
                    symbol=f'{fn.range.symbol}_{label.lower()}'
                    text,_=emit(version,'may-dirty-test',symbol)
                    (root/'funcs'/(symbol+'.c')).write_text(text)
                    includes.append(f'#include "funcs/{symbol}.c"')
                    symbols[name][label]=symbol
            driver='''#include <assert.h>
#include <string.h>
'''+ '\n'.join(includes)+'''\n
static u32 watch_log[64], last_watch[64];
static unsigned watch_count,last_watch_count;
void watch(NimbusCPU *cpu) {
    assert(watch_count < 64);
    watch_log[watch_count++] = cpu->gpr[3];
}
static NimbusCPU check(NimbusFunction raw, NimbusFunction candidate, u32 pc, unsigned seed) {
    NimbusCPU before={0},left,right;
    before.pc=pc;before.downcount=100;before.gpr[3]=seed+1;before.gpr[4]=seed&1u;
    memcpy(&left,&before,sizeof(left));memcpy(&right,&before,sizeof(right));
    watch_count=0;raw(&left);
    unsigned raw_count=watch_count;u32 raw_log[64];
    memcpy(raw_log,watch_log,raw_count*sizeof(u32));
    watch_count=0;candidate(&right);
    assert(memcmp(&left,&right,sizeof(left))==0);
    assert(watch_count==raw_count && memcmp(watch_log,raw_log,raw_count*sizeof(u32))==0);
    last_watch_count=watch_count;memcpy(last_watch,watch_log,watch_count*sizeof(u32));
    return right;
}
int main(void) {
    for (unsigned seed=0; seed<4; ++seed) {
        check(BRANCH_RAW,BRANCH_PROMOTED,0x80008000u,seed);
        assert(last_watch_count==1 && last_watch[0]==((seed&1u)?7u:seed+1));
        check(JOIN_RAW,JOIN_PROMOTED,0x80009000u,seed);
        assert(last_watch_count==1 && last_watch[0]==((seed&1u)?20u:seed+1));
        check(JOIN_RAW,JOIN_PROMOTED,0x80009004u,seed);
        assert(last_watch_count==1 && last_watch[0]==seed+1);
        check(TERMINATE_RAW,TERMINATE_PROMOTED,0x8000A000u,seed);
        assert(last_watch_count==(seed&1u));
        if (seed&1u) assert(last_watch[0]==30u);
        for (u32 pc=0x8000A004u;pc<=0x8000A008u;pc+=4) {
            check(TERMINATE_RAW,TERMINATE_PROMOTED,pc,seed);
            assert(last_watch_count==1 && last_watch[0]==seed+1);
        }
        check(LOOP_RAW,LOOP_PROMOTED,0x8000B000u,seed);
        assert(last_watch_count>=1 && last_watch[0]==seed+1);
        check(LOOP_RAW,LOOP_PROMOTED,0x8000B004u,seed);
        NimbusCPU alias=check(ALIAS_RAW,ALIAS_PROMOTED,0x8000C000u,seed);
        assert(alias.gpr[3]==55u && last_watch_count==1 && last_watch[0]==55u);
        check(RESUME_RAW,RESUME_PROMOTED,0x8000D000u,seed);
        assert(last_watch_count==1 && last_watch[0]==77u);
        check(RESUME_RAW,RESUME_PROMOTED,0x8000D004u,seed);
        assert(last_watch_count==1 && last_watch[0]==seed+1);
    }
    return 0;
}
'''
            for name,variants in symbols.items():
                for label,symbol in variants.items():
                    driver=driver.replace(name+'_'+label,symbol)
            (root/'driver.c').write_text(driver)
            compiled=subprocess.run(['clang-20','-std=c11','-O2','-Wall','-Wextra','-Werror',
                                     str(root/'driver.c'),'-o',str(root/'test')],capture_output=True,text=True)
            self.assertEqual(compiled.returncode,0,compiled.stderr)
            result=subprocess.run([str(root/'test')],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)

    def test_escaped_gpr_address_declines_promotion_and_pure_expr_helper_stays_pure(self):
        fn=function(0x80001000,[[write('gpr[3]',const(1)),
                               Node('call',('pure',(expr('address',state('gpr[3]')),))),Node('return',())]])
        self.assertIs(promote(fn,TestEffects()),fn)
        result=promote(observer_function(),TestEffects())
        self.assertIn('gpr[3]',result.promoted_slots)
        with self.assertRaisesRegex(ValueError,'already promoted'):promote(result,TestEffects())

    def test_compiled_observers_entries_faults_aliases_loop_budget_and_resume(self):
        loop=lifted(0x80003000,[0x38630001,0x4200FFFC,0x4E800020])
        resume=lifted(0x80004000,[0x38630001,0x4800000D,0x38840001,0x48010000,0x4E800020])
        fall=function(0x80005000,[[write('gpr[3]',const(123))]])
        indirect=function(0x80006000,[[write('gpr[3]',const(40)),
                           Node('observe_indirect',(const(0xDEAD0000),const(0x80006004),0x80006000,0x80006008)),
                           write('gpr[4]',state('gpr[3]')),write('pc',state('lr')),Node('return',())]])
        functions={'OBSERVER':observer_function(),'ALIAS':alias_function(),'LOOP':loop,'RESUME':resume,'FALL':fall,'INDIRECT':indirect}
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);(root/'funcs').mkdir();(root/'generated.h').write_text(HEADER)
            includes=[];driver=DRIVER
            for label,fn in functions.items():
                for suffix,version in (('RAW',fn),('PROMOTED',promote(fn,TestEffects()))):
                    symbol=fn.range.symbol+'_'+suffix.lower()
                    text,mapping=emit(version,'promote-test',symbol)
                    (root/'funcs'/(symbol+'.c')).write_text(text)
                    includes.append(f'#include "funcs/{symbol}.c"')
                    driver=driver.replace(label+'_'+suffix,symbol)
                    if suffix=='PROMOTED':self.assertTrue(any(row['producer']=='promote' for row in mapping))
            (root/'driver.c').write_text('\n'.join(includes)+'\n'+driver)
            command=['clang-20','-std=c11','-O2','-Wall','-Wextra','-Werror',str(root/'driver.c'),'-o',str(root/'test')]
            compiled=subprocess.run(command,capture_output=True,text=True)
            self.assertEqual(compiled.returncode,0,compiled.stderr)
            result=subprocess.run([str(root/'test')],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)


if __name__=='__main__':unittest.main()
