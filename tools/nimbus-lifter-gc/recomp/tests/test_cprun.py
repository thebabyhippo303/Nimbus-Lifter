# Copyright (c) 2026 The Nimbus Project. All rights reserved.
from recomp.workspace import SOURCE_ROOT
import unittest
from pathlib import Path
import subprocess
import tempfile
import os
import json
import hashlib
import shutil
from dataclasses import replace

from recomp.backend.cprint import emit
from recomp.ir.verify import verify
from recomp.passes.f32bits import f32bits

from recomp.ir.effects import runtime_table
from recomp.ir.ops import Node, Type, Value, const, expr, MemoryAccess
from recomp.passes.cprun import cprun
from recomp.tests.test_promote import function, lifted


def load(bits):
    return expr('helper', 'nimbus_f64_from_f32_bits', bits, type=Type.F64)


def store(value):
    return expr('helper', 'nimbus_f32_bits_from_f64', value)


class CopyRunTests(unittest.TestCase):
    def test_forwarding_preserves_order_and_state_writes(self):
        bits, fp = Value(0, Type.U32), Value(1, Type.F64)
        nodes = [Node('call', ('nimbus_mem_read32', (const(16),)), bits, MemoryAccess(32, 'read')),
                 Node('let', (load(bits),), fp),
                 Node('write', ('fpr[1]', fp)), Node('write', ('ps1[1]', fp)),
                 Node('call', ('nimbus_mem_write32', (const(16), store(fp))), memory=MemoryAccess(32, 'write'))]
        raw = function(0x1000, [nodes])
        result = cprun(raw)
        self.assertEqual(result.instructions[0].nodes[:-1], nodes[:-1])
        self.assertEqual(result.instructions[0].nodes[-1].args[1], (const(16), bits))
        self.assertEqual(result.instructions[0].cost, raw.instructions[0].cost)
        self.assertEqual(raw.instructions[0].nodes, nodes)
        self.assertEqual(cprun(result), result)

    def test_scalar_aliases_and_callback_observations(self):
        # Execute the transformed IR over an ordinary word array. Floating
        # values here are exact IEEE-754 bit patterns, including signaling NaN.
        def widen(word):
            sign, exponent, fraction = word >> 31, (word >> 23) & 255, word & 0x7fffff
            if exponent == 0 and fraction:
                shift = 24 - fraction.bit_length()
                return (sign << 63) | ((897 - shift) << 52) | ((fraction << shift & 0x7fffff) << 29)
            if 0 < exponent < 255:
                return (sign << 63) | ((exponent + 896) << 52) | (fraction << 29)
            return ((word & 0xc0000000) << 32) | ((exponent >> 7) * 0x3800000000000000) | ((word & 0x3fffffff) << 29)

        def narrow(bits):
            exponent = (bits >> 52) & 2047
            if 874 <= exponent <= 896:
                return ((bits >> 32) & 0x80000000) | ((0x80000000 | ((bits >> 21) & 0x7fffffff)) >> (905 - exponent))
            return ((bits >> 32) & 0xc0000000) | ((bits >> 29) & 0x3fffffff)

        def execute(ir, source):
            memory, state, trace = list(source), {}, []
            for row in ir.instructions:
                values = {}
                def evaluate(value):
                    if isinstance(value, Value): return values[value]
                    if value.op == 'constant': return value.args[0]
                    if value.op == 'state': return state[value.args[0]]
                    if value.op == 'helper':
                        operand = evaluate(value.args[1])
                        return widen(operand) if value.args[0] == 'nimbus_f64_from_f32_bits' else narrow(operand)
                    raise AssertionError(value)
                for node in row.nodes:
                    if node.op == 'let': values[node.result] = evaluate(node.args[0])
                    elif node.op == 'write': state[node.args[0]] = evaluate(node.args[1])
                    elif node.op == 'call':
                        name, arguments = node.args
                        arguments = tuple(evaluate(arg) for arg in arguments)
                        trace.append((name, arguments, dict(state), tuple(memory)))
                        # Model a callback that changes FPR state at every access.
                        state['fpr[1]'] = 0x4000000000000000
                        if node.memory.direction == 'read': values[node.result] = memory[arguments[0]]
                        else: memory[arguments[0]] = arguments[1]
            return memory, state, trace

        for target in (0, 1, 2):
            bits, fp = Value(0, Type.U32), Value(1, Type.F64)
            nodes = [Node('call', ('nimbus_mem_read32', (const(0),)), bits, MemoryAccess(32, 'read')),
                     Node('let', (load(bits),), fp), Node('write', ('fpr[1]', fp)),
                     Node('write', ('ps1[1]', fp)),
                     Node('call', ('nimbus_mem_write32', (const(target), store(fp))), memory=MemoryAccess(32, 'write')),
                     Node('call', ('nimbus_mem_write32', (const(2), store(expr('state', 'fpr[1]', type=Type.F64)))), memory=MemoryAccess(32, 'write'))]
            raw = function(0x1000, [nodes, nodes])
            candidate = cprun(raw)
            for word in (0, 1, 0x80000000, 0x7fffff, 0x3f800000, 0x7f800001, 0xffffffff):
                self.assertEqual(execute(raw, [word, 7, 9]), execute(candidate, [word, 7, 9]))

    def test_all_encoding_classes_are_eligible(self):
        for word in (0, 0x80000000, 1, 0x7fffff, 0x800000, 0x7f7fffff,
                     0x7f800000, 0xff800000, 0x7f800001, 0x7fc00000, 0xffffffff):
            raw = function(0x1000, [[Node('let', (store(load(const(word))),), Value(0, Type.U32))]])
            self.assertEqual(cprun(raw).instructions[0].nodes[0].args, (const(word),))

    def test_state_read_is_never_forwarded(self):
        raw = function(0x1000, [[Node('let', (load(expr('state', 'gpr[3]')),), Value(0, Type.F64)),
                                Node('write', ('gpr[3]', const(123))),
                                Node('let', (store(Value(0, Type.F64)),), Value(1, Type.U32))]])
        self.assertEqual(cprun(raw), raw)

    def test_real_copy_runs_and_update_forms_keep_all_observations(self):
        # Aliased source/destination, repeated FPR, update-form GPR writes,
        # FP-unavailable checks, pc/downcount and resume boundaries all stay.
        for words in ([0xC0230000, 0xD0230000, 0xC0230004, 0xD0230008, 0x4E800020],
                      [0xC4230004, 0xD4230004, 0x4E800020]):
            raw = lifted(0x80001000, words)
            candidate = cprun(raw, runtime_table())
            self.assertTrue(candidate.temp_types)
            for before, after in zip(raw.instructions, candidate.instructions):
                self.assertEqual(before.cost, after.cost)
                self.assertEqual(before.materialize_pc, after.materialize_pc)
                self.assertEqual([n for n in before.nodes if n.op in ('write', 'if')],
                                 [n for n in after.nodes if n.op in ('write', 'if')])
            self.assertEqual(cprun(candidate), candidate)

    def test_temporaries_are_verified(self):
        raw = function(0x1000, [[Node('temp_write', (0, const(1))) ]])
        with self.assertRaises(ValueError): verify(raw)
        with self.assertRaises(ValueError): verify(replace(raw, temp_types=(Type.U64,)))
        verify(replace(raw, temp_types=(Type.U32,)))

    def test_compiled_real_pairs(self):
        runtime = SOURCE_ROOT / 'runtime/nimbus-cpu-r2/include'
        bodies, cases = [], []
        for number, words in enumerate(([0xC0230000, 0xD0230000, 0xC0230004, 0xD0230008, 0x4E800020],
                                        [0xC4230004, 0xD4230004, 0x4E800020],
                                        [0x48000008, 0xC0230000, 0xD0230000, 0x4E800020])):
            raw = lifted(0x80001000, words)
            for conversion in (0, 1):
                base = f32bits(raw) if conversion else raw
                fast = cprun(base)
                self.assertTrue(fast.temp_types)
                key = f'{number}_{conversion}'
                for label, body in (('raw', base), ('opt', fast)):
                    bodies.append(emit(body, 'cprun-test', f'{label}_{key}', include_header=False)[0])
                cases.append('{raw_%s,opt_%s,%d}' % (key, key, len(words)))
        prelude = r'''#include "nimbus_prelude.h"
#include <assert.h>
#include <stdio.h>
#define NIMBUS_TEST_INDIRECT(target, continuation) ((void)0)
typedef void (*TestFunction)(NimbusCPU *);
typedef struct { unsigned kind; u32 address,word; NimbusCPU state; u32 memory[16]; } Event;
static u32 memory[16]; static Event events[32]; static unsigned count,mode,fp_count;
static void observe(unsigned kind, NimbusCPU *cpu,u32 address,u32 word) {
    assert(count<32); Event *e=&events[count++];
    e->kind=kind;e->address=address;e->word=word;e->state=*cpu;
    memcpy(e->memory,memory,sizeof(memory));
}
static u32 test_read(NimbusCPU *cpu,u32 address) {
    observe(1,cpu,address,0);
    if(mode&1)cpu->fpr[1]=nimbus_f64_from_bits(0x4000000000000000ull);
    if(mode&16) {cpu->exception=2;cpu->pc=0x80000400;}
    return memory[(address>>2)&15];
}
static void test_write(NimbusCPU *cpu,u32 address,u32 word) {
    observe(2,cpu,address,word);memory[(address>>2)&15]=word;
    if(mode&32) {cpu->exception=3;cpu->pc=0x80000500;}
    if(mode&2) {cpu->fpr[1]=nimbus_f64_from_bits(0x7ff0000000000001ull);cpu->ps1[1]=3.0;}
}
static bool test_fp(NimbusCPU *cpu,u32 address) {
    observe(3,cpu,address,0);++fp_count;
    if((mode&4) && fp_count==2)cpu->fpr[1]=nimbus_f64_from_bits(0x4008000000000000ull);
    if(!(cpu->msr&0x2000) || ((mode&8) && fp_count==2)) {
        cpu->exception=7;cpu->pc=address;return false;
    }
    return true;
}
#define nimbus_mem_read32 test_read
#define nimbus_mem_write32 test_write
#define nimbus_ppc_fp_available_inline test_fp
'''
        driver = r'''
typedef struct { TestFunction raw,opt;unsigned length; } Case;
int main(void) {
    Case cases[]={CASES};
    const u32 words[]={0,1,0x80000000,0x7fffff,0x800000,0x3f800000,0x7f800000,0x7f800001,0xffffffff};
    unsigned checks=0;
    for(unsigned k=0;k<sizeof(cases)/sizeof(cases[0]);++k)
     for(unsigned entry=0;entry<cases[k].length;++entry)
      for(mode=0;mode<64;++mode)
       for(unsigned fp=0;fp<2;++fp)
        for(unsigned w=0;w<sizeof(words)/sizeof(words[0]);++w) {
        NimbusCPU initial={0},a,b;Event saved[32];u32 memsaved[16];unsigned saved_count;
        initial.pc=0x80001000+4*entry;initial.lr=0x80009000;initial.gpr[3]=(w%3)*4;
        initial.msr=fp?0x2000:0;initial.downcount=-4097+(w%3);
        initial.fpr[1]=nimbus_f64_from_bits(0x7ff0000000000001ull);initial.ps1[1]=7.0;
        for(unsigned arm=0;arm<2;++arm) {
            for(unsigned j=0;j<16;++j)memory[j]=words[(w+j)%9];
            memset(events,0,sizeof(events));count=fp_count=0;
            if(!arm) {a=initial;cases[k].raw(&a);saved_count=count;memcpy(saved,events,sizeof(events));memcpy(memsaved,memory,sizeof(memory));}
            else {b=initial;cases[k].opt(&b);
                if(memcmp(&a,&b,sizeof(a)) || count!=saved_count || memcmp(saved,events,sizeof(events)) || memcmp(memsaved,memory,sizeof(memory))) {
                    fprintf(stderr,"case=%u entry=%u mode=%u fp=%u word=%08x\n",k,entry,mode,fp,words[w]);return 1;
                }
            }
        }
        ++checks;
       }
    printf("%u compiled state/observer/alias/fault-entry comparisons passed\n",checks);
    return 0;
}
'''.replace('CASES', ','.join(cases))
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'test.c').write_text(prelude + '\n'.join(bodies) + driver)
            command = ['clang-20', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                       '-DNIMBUS_NO_FASTMEM', '-DNIMBUS_NO_LEGACY_NAMES',
                       '-ffp-contract=off', '-fno-fast-math', '-I' + str(runtime),
                       str(root / 'test.c'), '-lm', '-o', str(root / 'test')]
            result = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            result = subprocess.run([str(root / 'test')], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn('comparisons passed', result.stdout)
            if os.environ.get('CPRUN_TEST_ARTIFACTS'):
                out = Path(os.environ['CPRUN_TEST_ARTIFACTS'])
                out.mkdir(parents=True, exist_ok=False)
                for name in ('test.c', 'test'):
                    shutil.copy2(root / name, out / name)
                (out / 'result.json').write_text(json.dumps(dict(
                    compile_command=command, run_command=[str(root / 'test')],
                    stdout=result.stdout, pass_result=True,
                    source_sha256=hashlib.sha256((root / 'test.c').read_bytes()).hexdigest(),
                    binary_sha256=hashlib.sha256((root / 'test').read_bytes()).hexdigest()), indent=2) + '\n')

    def test_arithmetic_destroys_provenance(self):
        fp = Value(0, Type.F64)
        raw = function(0x1000, [[Node('let', (load(const(0x3f800000)),), fp),
                                Node('let', (store(expr('+', fp, fp, type=Type.F64)),), Value(1, Type.U32))]])
        self.assertEqual(cprun(raw), raw)

    def test_callback_state_read_is_not_load_provenance(self):
        fp = Value(0, Type.F64)
        raw = function(0x1000, [[Node('let', (load(const(0x3f800000)),), fp),
                                Node('write', ('fpr[1]', fp)),
                                Node('call', ('nimbus_mem_read32', (const(4),)), Value(1, Type.U32), MemoryAccess(32, 'read')),
                                Node('let', (store(expr('state', 'fpr[1]', type=Type.F64)),), Value(2, Type.U32))]])
        self.assertEqual(cprun(raw), raw)


if __name__ == '__main__':
    unittest.main()
