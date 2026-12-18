# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compile independent opcode vectors and compare their C execution to Python semantics."""
from recomp.workspace import SOURCE_ROOT
import argparse
import ctypes
from pathlib import Path
import random
import struct
import subprocess
from recomp.frontend.decode import TABLE,decode
from recomp.frontend.dol import Image,Section
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from recomp.ir.verify import verify
from recomp.ir.effects import runtime_table
from recomp.passes import CANDIDATE_NAMES, apply_candidate
from recomp.backend.cprint import emit
from recomp.backend.header import emit as header
from recomp.tests.integer_reference import execute


def main():
    p=argparse.ArgumentParser();p.add_argument('--out',required=True);p.add_argument('--cases',type=int,default=128)
    p.add_argument('--candidate-pass',choices=CANDIDATE_NAMES)
    a=p.parse_args();out=Path(a.out);(out/'funcs').mkdir(parents=True,exist_ok=True)
    runtime=SOURCE_ROOT/'runtime/nimbus-cpu-r2'
    effects=runtime_table() if a.candidate_pass else None
    def generate(image,function_range):
        function=build(image,function_range)
        if a.candidate_pass:
            verify(function,effects)
            function=apply_candidate(a.candidate_pass,function,effects)
        return function
    rng=random.Random(0x750);instructions=[];ranges=[]
    families={'immediate','arithmetic','multiply','compare','logical','logical_imm','shift','rotate','cr'}
    for spec in TABLE:
        if spec.family not in families:continue
        for alias in ((3,4,5),(3,3,5),(3,4,3),(3,3,3)):
            for mode in (0,1,1024,1025):
                d,ra,rb=alias;word=spec.bits|(d<<21)|(ra<<16)|(rb<<11)
                if spec.mask==0xFC000000 and spec.family!='rotate':word=(word&~65535)|rng.choice((0,1,32767,32768,65535))
                if spec.family=='rotate':word|=(rng.randrange(32)<<6)|(rng.randrange(32)<<1)
                if spec.record:word|=mode&1
                if spec.overflow:word|=mode&1024
                address=0x80010000+8*len(instructions);ins=decode(word,address)
                instructions.append(ins);r=FunctionRange(address,address+8);ranges.append(r)
                image=Image((Section(0,address,struct.pack('>II',word,0x4E800020),True),),address)
                text,_=emit(generate(image,r),'integer-golden')
                (out/'funcs'/(r.symbol+'.c')).write_text(text)
    (out/'generated.h').write_text(header(ranges,ranges[0].start,'integer-golden'))
    source='\n'.join(f'#include "funcs/{r.symbol}.c"' for r in ranges)
    source+='''
unsigned char sagas_gp_buf[NIMBUS_GP_CAP+8]; unsigned sagas_gp_n;
int sagas_gp_direct; unsigned char *sagas_vmem; char sagas_fm_dep; int sagas_fp_fast;
static NimbusFunction functions[] = {
'''+','.join(r.symbol for r in ranges)+'''};
void nimbus_vector(unsigned index, u32 *state) {
    NimbusCPU cpu = {0};
    memcpy(cpu.gpr, state, sizeof(cpu.gpr));
    cpu.cr=state[32]; cpu.xer=state[33]; cpu.lr=0xDEAD0000u;
    cpu.pc=0x80010000u+index*8u; cpu.downcount=12345;
    functions[index](&cpu);
    memcpy(state,cpu.gpr,sizeof(cpu.gpr));state[32]=cpu.cr;state[33]=cpu.xer;
    state[34]=cpu.pc;state[35]=(u32)cpu.downcount;
}
'''
    (out/'vectors.c').write_text(source)
    so=out/'vectors.so'
    subprocess.run(['clang-20','-std=c11','-O2','-shared','-fPIC','-Wall','-Wextra','-Werror',
                    '-DNIMBUS_NO_FASTMEM','-ffp-contract=off','-fno-fast-math','-fno-strict-aliasing','-DNIMBUS_NO_LEGACY_NAMES','-I'+str(runtime/'include'),
                    str(out/'vectors.c'),str(runtime/'src/nimbus_cpu.c'),'-o',str(so),'-lm'],check=True)
    library=ctypes.CDLL(str(so));run=library.nimbus_vector
    run.argtypes=[ctypes.c_uint32,ctypes.POINTER(ctypes.c_uint32)];run.restype=None
    edges=[0,1,0xFFFFFFFF,0x80000000,0x7FFFFFFF,31,32,63,0xFFFFFFE0]
    count=0
    for index,ins in enumerate(instructions):
        for case in range(a.cases):
            values=[rng.getrandbits(32) for _ in range(34)]
            if case<81:
                values[ins.a]=edges[case%9];values[ins.b]=edges[case//9]
            expected=execute(ins,values[:32],values[32],values[33])
            state=(ctypes.c_uint32*36)(*values,0,0);run(index,state)
            want=expected[0]+[expected[1],expected[2],0xDEAD0000,12345-ins.cost-1]
            if list(state)!=want:
                raise AssertionError({'op':ins.name,'word':hex(ins.word),'case':case,
                                      'input':values,'actual':list(state),'expected':want})
            count+=1
    suffix=f' with candidate pass {a.candidate_pass}' if a.candidate_pass else ''
    print(f'{count} integer cases passed across {len(instructions)} instruction/alias/form vectors{suffix}',flush=True)


if __name__=='__main__':main()
