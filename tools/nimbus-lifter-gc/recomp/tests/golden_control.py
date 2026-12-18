# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Independent branch conditions, resume entries and exception-observation vectors."""
from recomp.workspace import SOURCE_ROOT
import argparse
import ctypes
from pathlib import Path
import random
import struct
import subprocess
from recomp.frontend.dol import Image,Section
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from recomp.ir.verify import verify
from recomp.ir.effects import runtime_table
from recomp.passes import CANDIDATE_NAMES, apply_candidate
from recomp.backend.cprint import emit
from recomp.backend.header import emit as header


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--out',required=True)
    parser.add_argument('--candidate-pass',choices=CANDIDATE_NAMES)
    args=parser.parse_args();out=Path(args.out);(out/'funcs').mkdir(parents=True,exist_ok=True)
    runtime=SOURCE_ROOT/'runtime/nimbus-cpu-r2'
    effects=runtime_table() if args.candidate_pass else None
    ranges=[];vectors=[]
    def generate(image,function_range):
        function=build(image,function_range)
        if args.candidate_pass:
            verify(function,effects)
            function=apply_candidate(args.candidate_pass,function,effects)
        return function
    def add(words):
        start=0x80010000+256*len(ranges);r=FunctionRange(start,start+4*len(words));ranges.append(r)
        image=Image((Section(0,start,struct.pack('>'+str(len(words))+'I',*words),True),),start)
        text,_=emit(generate(image,r),'control-golden');(out/'funcs'/(r.symbol+'.c')).write_text(text)
        return r
    for kind in ('b','bc','bclr','bcctr'):
        for bo in ((20,) if kind=='b' else range(32)):
            if kind=='bcctr' and not bo&4:continue  # architectural bcctr requires BO[2]
            for bi in (0,7,31):
                for link in (0,1):
                    if kind=='b':word=(18<<26)|0x200000|link
                    elif kind=='bc':word=(16<<26)|(bo<<21)|(bi<<16)|0x7000|link
                    else:word=(19<<26)|(bo<<21)|(bi<<16)|((16 if kind=='bclr' else 528)<<1)|link
                    r=add([word,0x4E800020]);vectors.append((r,kind,bo,bi,link))
    fp=add([0x38630001,0xC0240000,0x38A50001,0x4E800020])  # addi; lfs; addi; blr
    trap=add([(3<<26)|(4<<21)|(3<<16)|7,0x4E800020])  # twi EQ,r3,7
    overlap=add([(31<<26)|(4<<21)|(4<<16)|(5<<11)|(533<<1),0x4E800020])
    loop=add([0x38630001,0x4200FFFC,0x4E800020])  # counted direct loop
    quantized=add([(57<<26)|(1<<21)|(4<<16)|4,0x4E800020])  # psq_lu f1,4(r4),W=0,I=0
    timebase=add([(31<<26)|(3<<21)|(371<<1),0x4E800020])  # invalid TBR, result still written
    data_head=add([0,0x38630001,0x4E800020])
    split_loop=add([0x48000008,0x38630001,0x38A50001,0x4200FFF8,0x4E800020])
    (out/'generated.h').write_text(header(ranges,ranges[0].start,'control-golden'))
    source='\n'.join(f'#include "funcs/{r.symbol}.c"' for r in ranges)
    source+='''
#include <assert.h>
#include <sys/mman.h>
unsigned char sagas_gp_buf[NIMBUS_GP_CAP+8]; unsigned sagas_gp_n;
int sagas_gp_direct; unsigned char *sagas_vmem; char sagas_fm_dep; int sagas_fp_fast;
static NimbusFunction functions[] = {
'''+','.join(r.symbol for r in ranges)+'''};
void nimbus_branch(unsigned index, u32 *state) {
    NimbusCPU cpu={0};
    cpu.pc=state[0];cpu.lr=state[1];cpu.ctr=state[2];cpu.cr=state[3];cpu.xer=state[4];cpu.downcount=(s32)state[5];
    functions[index](&cpu);
    state[0]=cpu.pc;state[1]=cpu.lr;state[2]=cpu.ctr;state[3]=cpu.cr;state[4]=cpu.xer;state[5]=(u32)cpu.downcount;
}
static unsigned faults;
static u64 read_fault(NimbusCPU *cpu,u32 address,u8 width) {
    (void)width;
    if (++faults==1) nimbus_ppc_dsi_exception(cpu,address,cpu->pc,0x40000000u);
    return 0;
}
void nimbus_exception_vectors(void) {
    NimbusCPU cpu={0};
    cpu.pc=FP_START;cpu.lr=0xDEAD0000;cpu.downcount=100;
    FP_SYMBOL(&cpu);
    assert(cpu.gpr[3]==1 && cpu.gpr[5]==0);
    assert(cpu.exception==NIMBUS_PPC_EXC_FP_UNAVAILABLE && cpu.srr0==FP_START+4);
    assert(cpu.pc==NIMBUS_PPC_VECTOR_FP_UNAVAILABLE && cpu.downcount==96);
    /* Resume at each instruction; no unreachable entry may silently start over. */
    u8 *ram=mmap(NIMBUS_FIXED_RAM,NIMBUS_FIXED_RAM_SIZE,PROT_READ|PROT_WRITE,
                 MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
    assert(ram==NIMBUS_FIXED_RAM);ram[0]=0x3F;ram[1]=0x80;
    for (unsigned entry=0;entry<4;++entry) {
        memset(&cpu,0,sizeof(cpu));cpu.ram=ram;cpu.ram_size=NIMBUS_FIXED_RAM_SIZE;cpu.gpr[4]=NIMBUS_GC_RAM_BASE;
        cpu.pc=FP_START+entry*4;cpu.lr=0xDEAD0000;cpu.msr=NIMBUS_MSR_FP;cpu.downcount=100;
        FP_SYMBOL(&cpu);
        assert(cpu.gpr[3]==(entry==0));assert(cpu.gpr[5]==(entry<=2));
        assert(cpu.fpr[1]==(entry<=1 ? 1.0 : 0.0) && cpu.ps1[1]==cpu.fpr[1]);
        assert(cpu.pc==0xDEAD0000 && cpu.downcount==(entry==0 ? 96 : 100));
    }
    assert(munmap(ram,NIMBUS_FIXED_RAM_SIZE)==0);
    memset(&cpu,0,sizeof(cpu));cpu.pc=TRAP_START;cpu.gpr[3]=7;cpu.downcount=100;
    TRAP_SYMBOL(&cpu);
    assert(cpu.pc==NIMBUS_PPC_VECTOR_PROGRAM && cpu.srr0==TRAP_START);
    assert(cpu.program_exception==NIMBUS_PPC_PROGRAM_TRAP && cpu.exception==NIMBUS_PPC_EXC_PROGRAM && cpu.downcount==98);
    memset(&cpu,0,sizeof(cpu));cpu.pc=OVERLAP_START;cpu.xer=1;cpu.downcount=100;
    OVERLAP_SYMBOL(&cpu);
    assert(cpu.pc==NIMBUS_PPC_VECTOR_PROGRAM && cpu.srr0==OVERLAP_START);
    assert(cpu.program_exception==NIMBUS_PPC_PROGRAM_ILLEGAL && cpu.exception==NIMBUS_PPC_EXC_PROGRAM);
    /* Budget comparisons include the exact boundary, with a live CTR loop. */
    for (int budget=-257;budget<=-253;++budget) {
        memset(&cpu,0,sizeof(cpu));cpu.pc=LOOP_START;cpu.lr=0xDEAD0000;cpu.ctr=3;cpu.downcount=budget;
        LOOP_SYMBOL(&cpu);
        assert(cpu.gpr[3]==(budget<=-254 ? 1u : 2u));
        assert(cpu.ctr==3-cpu.gpr[3] && cpu.pc==LOOP_START);
        assert(cpu.downcount==budget-(s64)(2*cpu.gpr[3]));
    }
    /* Quantized update must bail before writing rA when its access raises DSI. */
    memset(&cpu,0,sizeof(cpu));cpu.pc=QUANTIZED_START;cpu.gpr[4]=0xCC001000;
    cpu.msr=NIMBUS_MSR_FP;cpu.hid2=NIMBUS_PPC_HID2_PSE|NIMBUS_PPC_HID2_LSQE;cpu.downcount=100;
    cpu.external_read=read_fault;QUANTIZED_SYMBOL(&cpu);
    assert(faults && cpu.gpr[4]==0xCC001000 && cpu.exception==NIMBUS_PPC_EXC_DSI);
    assert(cpu.srr0==QUANTIZED_START && cpu.downcount==98);
    memset(&cpu,0,sizeof(cpu));cpu.pc=TIMEBASE_START;cpu.gpr[3]=0xFFFFFFFFu;
    TIMEBASE_SYMBOL(&cpu);
    assert(cpu.exception==NIMBUS_PPC_EXC_PROGRAM && cpu.srr0==TIMEBASE_START && cpu.gpr[3]==0);
    memset(&cpu,0,sizeof(cpu));cpu.pc=DATA_START;cpu.lr=0xDEAD0000;cpu.downcount=100;
    DATA_SYMBOL(&cpu);
    assert(cpu.gpr[3]==1 && cpu.pc==0xDEAD0000 && cpu.downcount==100);
    for (unsigned entry=0;entry<3;++entry) {
        memset(&cpu,0,sizeof(cpu));cpu.pc=SPLIT_START+4*entry;cpu.lr=0xDEAD0000;cpu.ctr=3;cpu.downcount=100;
        SPLIT_SYMBOL(&cpu);
        assert(cpu.gpr[3]==(entry==1 ? 3u : 2u) && cpu.gpr[5]==3 && cpu.ctr==0);
        assert(cpu.pc==0xDEAD0000 && cpu.downcount==(entry==0 ? 94 : entry==1 ? 96 : 95));
    }
}
'''
    for name,r in [('FP',fp),('TRAP',trap),('OVERLAP',overlap),('LOOP',loop),('QUANTIZED',quantized),
                   ('TIMEBASE',timebase),('DATA',data_head),('SPLIT',split_loop)]:
        source=source.replace(name+'_START',f'0x{r.start:08X}u').replace(name+'_SYMBOL',r.symbol)
    (out/'control.c').write_text(source);library_path=out/'control.so'
    subprocess.run(['clang-20','-std=c11','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared',
                    '-DNIMBUS_NO_FASTMEM','-D_GNU_SOURCE','-ffp-contract=off','-fno-fast-math','-fno-strict-aliasing','-DNIMBUS_NO_LEGACY_NAMES',
                    '-I'+str(runtime/'include'),str(out/'control.c'),str(runtime/'src/nimbus_cpu.c'),
                    '-o',str(library_path),'-lm'],check=True)
    library=ctypes.CDLL(str(library_path));run=library.nimbus_branch
    run.argtypes=[ctypes.c_uint32,ctypes.POINTER(ctypes.c_uint32)];run.restype=None
    rng=random.Random(750);count=0;mask=0xFFFFFFFF
    for index,(r,kind,bo,bi,link) in enumerate(vectors):
        for case in range(64):
            lr=rng.getrandbits(32);ctr=case if case<4 else rng.getrandbits(32)
            cr=rng.getrandbits(32);xer=rng.getrandbits(32)
            for pc in (r.start,r.start+4,r.end):
                before=[pc,lr,ctr,cr,xer,12345];want=before[:]
                if pc==r.start:
                    want[5]-=1
                    if kind!='b' and not bo&4:want[2]=(ctr-1)&mask
                    taken=kind=='b' or ((bo&4 or bool(want[2])!=bool(bo&2)) and
                                               (bo&16 or bool(cr&(1<<(31-bi)))==bool(bo&8)))
                    if taken:
                        want[0]=(r.start+0x200000 if kind=='b' else r.start+0x7000 if kind=='bc' else lr if kind=='bclr' else ctr)&~3
                        if link:want[1]=r.start+4
                    else:want[0]=lr&~3;want[5]-=1
                elif pc==r.start+4:want[0]=lr&~3;want[5]-=1
                state=(ctypes.c_uint32*6)(*before);run(index,state)
                if list(state)!=want:raise AssertionError({'kind':kind,'bo':bo,'bi':bi,'link':link,'before':before,'got':list(state),'want':want})
                count+=1
    library.nimbus_exception_vectors()
    suffix=f' with candidate pass {args.candidate_pass}' if args.candidate_pass else ''
    print(f'{count} branch/resume cases and explicit FP, trap, string, PSQ and budget vectors passed{suffix}',flush=True)


if __name__=='__main__':main()
