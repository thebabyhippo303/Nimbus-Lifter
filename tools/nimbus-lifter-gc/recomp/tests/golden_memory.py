# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Independent byte-array checks for emitted integer memory operations.

Run on the desktop only. This script emits/compiles our printer's output and
links only nimbus-cpu. The Python oracle uses byte operations, not runtime
accessor macros or generated C. Injected external faults occur after the
callback's access; plain integer memory operations deliberately keep executing,
as specified by EM-5/34/37. No hardware fault restart semantics are assumed.
"""
from recomp.workspace import SOURCE_ROOT
import argparse
import ctypes
from dataclasses import dataclass
import json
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


MASK=0xFFFFFFFF
WINDOW=512
RAM_START=0x80004000
FIELDS=('cr','xer','lr','ctr','pc','downcount','reserve_addr','reserve_valid','msr',
        'exception','program_exception','srr0','srr1','dar','dsisr','fpscr','ear','hid2')
INDEX={name:32+index for index,name in enumerate(FIELDS)}
COUNTS=(0,1,3,4,5,31,32,33,63,64,65,123,124,125,126,127)
ALIASES=((3,4,5),(3,3,5),(3,4,3),(3,3,3),(31,0,6),(0,4,0))


@dataclass(frozen=True)
class Operation:
    name: str
    d: int
    a: int
    b: int = 5
    displacement: int = 0
    count: int = 0

    @property
    def update(self):return self.name.endswith(('u','ux'))
    @property
    def indexed(self):return self.name.endswith('x') or self.name in ('stwcx.','dcbz')

    def ea(self,registers):
        base=registers[self.a] if self.a or self.update else 0
        if self.name in ('lswi','stswi'):offset=0
        else:offset=registers[self.b] if self.indexed else self.displacement
        return (base+offset)&MASK


# Encodings are ISA fields, independent of the decoder/lifter's selection.
D_PRIMARY={name:32+index for index,name in enumerate(
    'lwz lwzu lbz lbzu stw stwu stb stbu lhz lhzu lha lhau sth sthu lmw stmw'.split())}
X_OPCODE=dict(zip(
    'lwzx lwzux lbzx lbzux stwx stwux stbx stbux lhzx lhzux lhax lhaux sthx sthux lwbrx stwbrx lhbrx sthbrx lwarx stwcx. lswx lswi stswx stswi dcbz'.split(),
    (23,55,87,119,151,183,215,247,279,311,343,375,407,439,534,662,790,918,20,150,533,597,661,725,1014)))


def encode(operation):
    if operation.name in D_PRIMARY:
        return (D_PRIMARY[operation.name]<<26)|(operation.d<<21)|(operation.a<<16)|(operation.displacement&65535)
    operand=operation.count if operation.name in ('lswi','stswi') else operation.b
    return ((31<<26)|(operation.d<<21)|(operation.a<<16)|(operand<<11)|
            (X_OPCODE[operation.name]<<1)|(operation.name=='stwcx.'))


def vectors():
    result=[]
    for name in D_PRIMARY:
        aliases=ALIASES if name not in ('lmw','stmw') else ((0,4,5),(1,4,5),(29,4,5),(31,4,5),(3,3,5),(31,0,5))
        for d,a,b in aliases:
            for displacement in (-32768,-1,0,1,32767):
                result.append((Operation(name,d,a,b,displacement),))
    for name in X_OPCODE:
        if name in ('lswi','stswi'):
            for d,a,b in ALIASES:
                for count in range(32):result.append((Operation(name,d,a,b,count=count),))
        else:
            for d,a,b in ALIASES:result.append((Operation(name,d,a,b),))
    # Register wrap plus overlap in both base/index, including full 127-byte loads.
    for name in ('lswx','stswx'):
        for d,a,b in ((29,4,5),(31,4,5),(30,31,5),(31,4,0),(31,0,6),(0,4,5)):
            result.append((Operation(name,d,a,b),))
    # Pair tests preserve a separate store source and vary the second EA.
    for index in (5,7):
        result.append((Operation('lwarx',3,4,5),Operation('stwcx.',6,4,index)))
    return result


def take_exception(state,flag,vector,saved_pc,info=0):
    old=state[INDEX['msr']]
    cleared=sum(1<<(31-bit) for bit in (13,16,17,18,20,21,22,23,26,27,29,30,31))
    new=old&~cleared&MASK
    if old&(1<<16):new|=1  # MSR[ILE] chooses exception endianness.
    state[INDEX['srr0']]=saved_pc
    state[INDEX['srr1']]=(old&0x87C0FFFF)|info
    state[INDEX['exception']]|=flag
    state[INDEX['msr']]=new
    state[INDEX['pc']]=vector+(0xFFF00000 if new&0x40 else 0)


class Memory:
    def __init__(self,ram,external,state,fault_at):
        self.ram=bytearray(ram);self.external=bytearray(external)
        self.state=state;self.fault_at=fault_at;self.log=[]

    def access(self,address,width,value=None):
        address&=MASK
        canonical=address&~0x40000000
        offset=canonical-RAM_START
        in_ram=0<=offset and offset+width<=WINDOW
        if in_ram:
            offsets=range(offset,offset+width);buffer=self.ram
        else:
            offsets=[((address+index)&MASK)%WINDOW for index in range(width)];buffer=self.external
        if value is None:
            result=int.from_bytes(bytes(buffer[index] for index in offsets),'big')
        else:
            result=value&((1<<(8*width))-1)
            for index,byte in zip(offsets,result.to_bytes(width,'big')):buffer[index]=byte
        if not in_ram:
            self.log.append((int(value is not None),address,width,result,self.state[INDEX['pc']]))
            if self.fault_at and len(self.log)==self.fault_at:
                self.state[INDEX['dar']]=address;self.state[INDEX['dsisr']]=0x40000000
                take_exception(self.state,2,0x300,self.state[INDEX['pc']])
        return result


def execute_memory(operation,state,memory,pc):
    """Apply one instruction from byte transfers; return False on illegal lswx."""
    name=operation.name;address=operation.ea(state)
    if name in ('lswi','lswx','stswi','stswx'):
        count=(operation.count or 32) if name.endswith('i') else state[INDEX['xer']]&127
        registers=[(operation.d+index)%32 for index in range((count+3)//4)]
        if name=='lswx' and any(register in (operation.a,operation.b) for register in registers):
            state[INDEX['program_exception']]|=0x80000
            take_exception(state,1,0x700,pc,0x80000)
            return False
        if name.startswith('l'):
            # Decode complete register groups from the byte stream. Partial
            # words append zero bytes; r31 wraps to r0 without carry into EA.
            for first in range(0,count,4):
                chunk=bytes(memory.access(address+index,1) for index in range(first,min(first+4,count)))
                state[(operation.d+first//4)%32]=int.from_bytes(chunk.ljust(4,b'\0'),'big')
        else:
            for index in range(count):
                register=(operation.d+index//4)%32
                byte=state[register].to_bytes(4,'big')[index%4]
                memory.access(address+index,1,byte)
        return True
    if name in ('lmw','stmw'):
        for register in range(operation.d,32):
            location=address+4*(register-operation.d)
            if name=='lmw':state[register]=memory.access(location,4)
            else:memory.access(location,4,state[register])
        return True
    if name=='dcbz':
        block=address&~31
        for offset in range(0,32,4):memory.access(block+offset,4,0)
        return True
    if name=='lwarx':
        state[operation.d]=memory.access(address,4)
        state[INDEX['reserve_addr']]=address;state[INDEX['reserve_valid']]=1
        return True
    if name=='stwcx.':
        success=state[INDEX['reserve_valid']] and state[INDEX['reserve_addr']]==address
        if success:
            memory.access(address,4,state[operation.d]);state[INDEX['reserve_valid']]=0
        nibble=(2 if success else 0)|((state[INDEX['xer']]>>31)&1)
        state[INDEX['cr']]=(state[INDEX['cr']]&0x0FFFFFFF)|(nibble<<28)
        return True
    width=1 if name.startswith(('lb','stb')) else 2 if name.startswith(('lh','sth')) else 4
    if name.startswith('l'):
        data=memory.access(address,width).to_bytes(width,'big')
        if 'brx' in name:data=data[::-1]
        state[operation.d]=int.from_bytes(data,'big',signed=name.startswith('lha'))&MASK
    else:
        data=(state[operation.d]&((1<<(8*width))-1)).to_bytes(width,'big')
        if 'brx' in name:data=data[::-1]
        memory.access(address,width,int.from_bytes(data,'big'))
    if operation.update:state[operation.a]=address
    return True


def reference(program,before,ram,external,fault_at,start,entry):
    state=before[:];memory=Memory(ram,external,state,fault_at)
    length=len(program)+2
    if entry>=length:return state,bytes(memory.ram),bytes(memory.external),memory.log
    if entry==0:
        cost=sum(11 if op.name in ('lmw','stmw') else 5 if op.name=='dcbz' else 1 for op in program)+2
        state[INDEX['downcount']]=(state[INDEX['downcount']]-cost)&MASK
    for index in range(entry,length):
        pc=start+4*index;state[INDEX['pc']]=pc
        if index<len(program):
            if not execute_memory(program[index],state,memory,pc):break
        elif index==len(program):state[29]=(state[29]+1)&MASK
        else:state[INDEX['pc']]=state[INDEX['lr']]&~3
    return state,bytes(memory.ram),bytes(memory.external),memory.log


def prepare(program,rng,case,start,entry):
    state=[rng.getrandbits(32) for _ in range(32+len(FIELDS))]
    state[INDEX['pc']]=start+4*entry;state[INDEX['downcount']]=1000
    state[INDEX['lr']]=0xDEAD0003;state[INDEX['exception']]=0
    state[INDEX['program_exception']]=0;state[INDEX['reserve_valid']]=0
    state[INDEX['xer']]=(state[INDEX['xer']]&~127)|(COUNTS[case] if case<len(COUNTS) else rng.randrange(128))
    operation=program[0]
    target=(0x80004080,0xC0004083,0xCC004081,0xFFFFFFF0)[case%4]
    if operation.name in ('lswi','stswi'):
        if operation.a:state[operation.a]=target
    elif operation.indexed:
        if operation.a==operation.b and (operation.a or operation.update):
            state[operation.a]=((target&~1)//2)+(0x80000000 if case&4 else 0)
        elif operation.a or operation.update:
            state[operation.a]=(target-state[operation.b])&MASK
        else:state[operation.b]=target
    elif operation.a or operation.update:state[operation.a]=(target-operation.displacement)&MASK
    if len(program)>1:state[7]=(state[5]+4)&MASK
    address=operation.ea(state)
    if operation.name=='stwcx.':
        state[INDEX['reserve_valid']]=int(case%4!=0)
        state[INDEX['reserve_addr']]=(address if case%4==1 else address+4 if case%4==2 else address^0x40000000)&MASK
    elif operation.name=='lwarx':state[INDEX['reserve_valid']]=case&1
    ram=bytes(rng.getrandbits(8) for _ in range(WINDOW))
    external=bytes(rng.getrandbits(8) for _ in range(WINDOW))
    # Explicit high-bit/zero patterns exercise zero/sign extension independently
    # of the randomized backing bytes, including reversed halfword/word loads.
    patterns=(b'\0\0\0\0',b'\xff\xff\xff\xff',b'\x80\0\x7f\xff',b'\x01\x23\x45\x67')
    pattern=patterns[(case//4)%4]
    canonical=address&~0x40000000;offset=canonical-RAM_START
    if 0<=offset<=WINDOW-4:
        mutable=bytearray(ram);mutable[offset:offset+4]=pattern;ram=bytes(mutable)
    else:
        mutable=bytearray(external)
        for index,byte in enumerate(pattern):mutable[((address+index)&MASK)%WINDOW]=byte
        external=bytes(mutable)
    fault_at=(1,2,4)[case%3] if case%8 in (5,6,7) else 0
    return state,ram,external,fault_at


def bridge_source(ranges):
    source='\n'.join(f'#include "funcs/{r.symbol}.c"' for r in ranges)
    source+='''
#include <assert.h>
#include <sys/mman.h>
unsigned char sagas_gp_buf[NIMBUS_GP_CAP+8]; unsigned sagas_gp_n;
int sagas_gp_direct; unsigned char *sagas_vmem; char sagas_fm_dep; int sagas_fp_fast;
static NimbusFunction functions[] = {
'''+','.join(r.symbol for r in ranges)+'''};
static u8 *test_ram, *external_bytes;
static u32 *access_log, access_count, fault_number;
static void record_access(NimbusCPU *cpu,u32 address,u8 width,u32 value,u32 store) {
    assert(access_count<256);
    u32 *entry=access_log+5*access_count;
    entry[0]=store;entry[1]=address;entry[2]=width;entry[3]=value;entry[4]=cpu->pc;
    ++access_count;
    if (fault_number && access_count==fault_number)
        nimbus_ppc_dsi_exception(cpu,address,cpu->pc,0x40000000u);
}
static u64 external_load(NimbusCPU *cpu,u32 address,u8 width) {
    u32 value=0;
    for (unsigned i=0;i<width;++i) value=(value<<8)|external_bytes[(u32)(address+i)%512u];
    record_access(cpu,address,width,value,0);
    return value;
}
static void external_store(NimbusCPU *cpu,u32 address,u64 value,u8 width) {
    for (unsigned i=0;i<width;++i)
        external_bytes[(u32)(address+i)%512u]=(u8)(value>>(8*(width-1-i)));
    record_access(cpu,address,width,(u32)value,1);
}
int nimbus_memory_init(void) {
    void *mapped=mmap(NIMBUS_FIXED_RAM,NIMBUS_FIXED_RAM_SIZE,PROT_READ|PROT_WRITE,
                      MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
    if (mapped==MAP_FAILED) return -1;
    if (mapped!=NIMBUS_FIXED_RAM) { munmap(mapped,NIMBUS_FIXED_RAM_SIZE);return -2; }
    test_ram=mapped;return 0;
}
void nimbus_memory_close(void) {
    if (test_ram) { assert(munmap(test_ram,NIMBUS_FIXED_RAM_SIZE)==0);test_ram=NULL; }
}
u32 nimbus_memory_vector(unsigned index,u32 *state,u8 *ram,u8 *external,u32 *log,u32 fault_at) {
    NimbusCPU cpu={0};
    memcpy(cpu.gpr,state,sizeof(cpu.gpr));
    for (unsigned i=0;i<32;++i) {
        u64 bits=0x8123456789ABCDEFull+i;
        memcpy(&cpu.fpr[i],&bits,sizeof(bits));bits^=0x1111111111111111ull;
        memcpy(&cpu.ps1[i],&bits,sizeof(bits));
    }
'''
    for name in FIELDS:
        cast='(s32)' if name=='downcount' else ''
        source+=f'    cpu.{name}={cast}state[{INDEX[name]}];\n'
    source+='''
    cpu.ram=test_ram;cpu.ram_size=NIMBUS_FIXED_RAM_SIZE;
    cpu.external_read=external_load;cpu.external_write=external_store;
    memcpy(test_ram+0x4000,ram,512);
    external_bytes=external;access_log=log;access_count=0;fault_number=fault_at;
    NimbusCPU before=cpu;
    functions[index](&cpu);
    assert(memcmp(cpu.fpr,before.fpr,sizeof(cpu.fpr))==0);
    assert(memcmp(cpu.ps1,before.ps1,sizeof(cpu.ps1))==0);
    assert(memcmp(cpu.sr,before.sr,sizeof(cpu.sr))==0);
    assert(memcmp(cpu.gqr,before.gqr,sizeof(cpu.gqr))==0);
    assert(memcmp(cpu.locked_cache_tag,before.locked_cache_tag,sizeof(cpu.locked_cache_tag))==0);
    assert(memcmp(cpu.locked_cache_valid,before.locked_cache_valid,sizeof(cpu.locked_cache_valid))==0);
    assert(cpu.timebase==before.timebase && cpu.cycle_budget==before.cycle_budget);
    assert(cpu.tlb_last_vps==before.tlb_last_vps && cpu.tlb_last_index==before.tlb_last_index);
    assert(cpu.tlb_invalidate_count==before.tlb_invalidate_count);
    assert(cpu.external_addr==before.external_addr && cpu.external_value==before.external_value);
    assert(cpu.external_rid==before.external_rid && cpu.external_read_count==before.external_read_count);
    assert(cpu.external_write_count==before.external_write_count);
    memcpy(state,cpu.gpr,sizeof(cpu.gpr));memcpy(ram,test_ram+0x4000,512);
'''
    for name in FIELDS:source+=f'    state[{INDEX[name]}]=(u32)cpu.{name};\n'
    return source+'    return access_count;\n}\n'


def main(argv=None):
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out',required=True)
    parser.add_argument('--cases',type=int,default=32,help='random cases per encoding, in addition to 16 mandatory edge cases')
    parser.add_argument('--seed',type=lambda value:int(value,0),default=0x7505)
    parser.add_argument('--candidate-pass',choices=CANDIDATE_NAMES)
    args=parser.parse_args(argv)
    if args.cases<0:parser.error('--cases must be nonnegative')
    out=Path(args.out).resolve();(out/'funcs').mkdir(parents=True,exist_ok=True)
    runtime=SOURCE_ROOT/'runtime/nimbus-cpu-r2'
    effects=runtime_table() if args.candidate_pass else None
    programs=vectors();ranges=[]
    for index,program in enumerate(programs):
        start=0x80010000+32*index
        words=[encode(op) for op in program]+[0x3BBD0001,0x4E800020]  # addi r29,r29,1; blr
        r=FunctionRange(start,start+4*len(words));ranges.append(r)
        image=Image((Section(0,start,struct.pack('>'+str(len(words))+'I',*words),True),),start)
        function=build(image,r)
        if args.candidate_pass:
            verify(function,effects)
            function=apply_candidate(args.candidate_pass,function,effects)
        source,_=emit(function,'memory-golden')
        (out/'funcs'/(r.symbol+'.c')).write_text(source)
    (out/'generated.h').write_text(header(ranges,ranges[0].start,'memory-golden'))
    (out/'memory.c').write_text(bridge_source(ranges))
    library_path=out/'memory.so'
    subprocess.run(['clang-20','-std=c11','-O2','-shared','-fPIC','-Wall','-Wextra','-Werror',
                    '-DNIMBUS_NO_FASTMEM','-D_GNU_SOURCE','-ffp-contract=off','-fno-fast-math','-fno-strict-aliasing','-DNIMBUS_NO_LEGACY_NAMES',
                    '-I'+str(runtime/'include'),str(out/'memory.c'),str(runtime/'src/nimbus_cpu.c'),
                    '-o',str(library_path),'-lm'],check=True)
    library=ctypes.CDLL(str(library_path));library.nimbus_memory_init.restype=ctypes.c_int
    library.nimbus_memory_init.argtypes=[];library.nimbus_memory_close.argtypes=[]
    library.nimbus_memory_close.restype=None
    initialized=library.nimbus_memory_init()
    if initialized:raise RuntimeError(f'fixed RAM fixture mapping unavailable ({initialized}); existing mappings were preserved')
    run=library.nimbus_memory_vector
    run.argtypes=[ctypes.c_uint,ctypes.POINTER(ctypes.c_uint32),ctypes.POINTER(ctypes.c_uint8),
                  ctypes.POINTER(ctypes.c_uint8),ctypes.POINTER(ctypes.c_uint32),ctypes.c_uint32]
    run.restype=ctypes.c_uint32
    rng=random.Random(args.seed);count=0;fault_cases=0;illegal_cases=0;accesses=0
    try:
        for index,(program,r) in enumerate(zip(programs,ranges)):
            cases=[(case,0) for case in range(len(COUNTS)+args.cases)]
            cases.extend((case,entry) for case,entry in enumerate(range(1,len(program)+3)))
            for case,entry in cases:
                before,ram,external,fault_at=prepare(program,rng,case,r.start,entry)
                expected=reference(program,before,ram,external,fault_at,r.start,entry)
                state=(ctypes.c_uint32*len(before))(*before)
                ram_buffer=(ctypes.c_uint8*WINDOW).from_buffer_copy(ram)
                external_buffer=(ctypes.c_uint8*WINDOW).from_buffer_copy(external)
                log=(ctypes.c_uint32*(256*5))()
                actual_count=run(index,state,ram_buffer,external_buffer,log,fault_at)
                actual_log=[tuple(log[5*i:5*i+5]) for i in range(actual_count)]
                actual=(list(state),bytes(ram_buffer),bytes(external_buffer),actual_log)
                if actual!=expected:
                    differences={}
                    if actual[0]!=expected[0]:
                        labels=[f'r{number}' for number in range(32)]+list(FIELDS)
                        differences['state']={labels[i]:{'actual':hex(got),'expected':hex(want)}
                                              for i,(got,want) in enumerate(zip(actual[0],expected[0])) if got!=want}
                    for name,position in (('ram',1),('external',2)):
                        if actual[position]!=expected[position]:
                            differences[name]=[(i,got,want) for i,(got,want) in enumerate(zip(actual[position],expected[position])) if got!=want][:16]
                    if actual_log!=expected[3]:differences['access_log']={'actual':actual_log,'expected':expected[3]}
                    failure={'program':[op.__dict__ for op in program],'vector':index,'case':case,'entry':entry,
                             'seed':args.seed,'input_state':before,'fault_at':fault_at,'differences':differences}
                    if args.candidate_pass:failure['candidate_pass']=args.candidate_pass
                    (out/'failure.json').write_text(json.dumps(failure,indent=2))
                    raise AssertionError(f'memory golden mismatch: {out / "failure.json"}')
                count+=1;accesses+=actual_count
                fault_cases+=bool(actual[0][INDEX['exception']]&2)
                illegal_cases+=bool(actual[0][INDEX['exception']]&1)
    finally:library.nimbus_memory_close()
    report={'passed':True,'cases':count,'encodings':len(programs),'seed':args.seed,
            'external_accesses_checked':accesses,'injected_dsi_cases':fault_cases,'illegal_overlap_cases':illegal_cases,
            'scope':'integer memory, strings/multiple, reservations, dcbz, ordered callbacks, fault continuation and resume; no FP/PSQ, MMU or hardware DSI restart model'}
    if args.candidate_pass:report['candidate_pass']=args.candidate_pass
    (out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,sort_keys=True),flush=True)


if __name__=='__main__':main()
