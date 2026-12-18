# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compile actual owned host SC/vector fragments against the published runtime.

No host code is edited. Honest callbacks compare handler CPU effects and cycle
ledgers; callback observations and IRQs check the owner host-n5 contract.
This is a bounded host-fragment test, not a complete game/IRQ scheduler gate.
"""
import argparse,hashlib,json,subprocess
from pathlib import Path

PRELUDE=r'''
#include "nimbus_cpu.h"
#include "nimbus_prelude.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static NimbusCPU *cpu;
static u8 *ram;
static u64 now;
static u32 pi_cause,pi_mask;static int dec_pending;
static void (*take_exception)(NimbusCPU*,u32,u32,u32,u32);
static struct { int n_sc; u32 sc_words[SC_MAX_PAT][SC_MAX_WORDS]; int sc_len[SC_MAX_PAT]; } prof;
static const char *nimbus_env(const char *name) { (void)name; return NULL; }
static u32 rd32(const u8 *p) { return (u32)p[0]<<24 | (u32)p[1]<<16 | (u32)p[2]<<8 | p[3]; }
static u8 *direct_ptr(u32 ea,u32 size) { u32 off=ea&0x3fffffffu; return size<=0x01800000u && off<=0x01800000u-size ? ram+off : NULL; }
static u64 hook_read(NimbusCPU *c,u32 ea,u8 width) { (void)c;(void)ea;(void)width;assert(!"unexpected vector MMIO read");return 0; }
static void hook_write(NimbusCPU *c,u32 ea,u64 value,u8 width) { (void)c;(void)ea;(void)value;(void)width;assert(!"unexpected vector MMIO write"); }
static void tlb_flush(void) { assert(!"unexpected TLB operation"); }
static u64 timebase(void) { return now; }
'''

DRIVER=r'''
static u32 spr_values[1024];
struct Event { u32 kind,cia,pc; s64 dc; };
static struct Event events[64];static unsigned event_n;
static int inject;

static void trace(u32 kind,NimbusCPU *c,u32 cia) { assert(event_n<64);events[event_n++]=(struct Event){kind,cia,c->pc,c->downcount}; }
static u32 read_spr(NimbusCPU *c,u16 spr,u32 cia) { (void)c;(void)cia;return spr_values[spr]; }
static void write_spr(NimbusCPU *c,u16 spr,u32 v,u32 cia) { spr_values[spr]=v;if(inject==2)nimbus_ppc_program_exception(c,0x20000u,cia); }
static u32 traced_mfspr(NimbusCPU *c,u16 spr,u32 cia) { trace(1,c,cia);return nimbus_ppc_mfspr(c,spr,cia); }
static void traced_mtspr(NimbusCPU *c,u16 spr,u32 v,u32 cia) { trace(2,c,cia);nimbus_ppc_mtspr(c,spr,v,cia); }
static void traced_rfi(NimbusCPU *c,u32 cia) { trace(3,c,cia);nimbus_ppc_rfi(c,cia);if(inject==1)c->pc+=4;if(inject==3)c->downcount-=5; }
static void word(u32 at,u32 value) { for(unsigned i=0;i<4;i++)ram[at+i]=(u8)(value>>(24-8*i)); }
static void install(int p) { memset(ram+0xc00,0,SC_MAX_WORDS*4);for(int i=0;i<sc_len[p];i++)word(0xc00+4*(u32)i,sc_pat[p][i]); }
static u32 spr_insn(u32 base,unsigned reg,unsigned spr) { return base|(reg<<21)|((spr&31u)<<16)|((spr>>5)<<11); }
static void reset_sprs(unsigned seed) { for(unsigned i=0;i<1024;i++)spr_values[i]=(i*2654435761u)^seed;event_n=0; }
int main(void) {
    NimbusCPU initial;assert(nimbus_cpu_init(&initial));ram=initial.ram;
    initial.spr_read=read_spr;initial.spr_write=write_spr;
    take_exception=nimbus_ppc_take_exception;module_mfspr=traced_mfspr;module_mtspr=traced_mtspr;module_rfi=traced_rfi;
    prof.n_sc=1;prof.sc_len[0]=4;
    prof.sc_words[0][0]=spr_insn(0x7c0002a6u,5,920);
    prof.sc_words[0][1]=(24u<<26)|(5u<<21)|(6u<<16)|0x80u;
    prof.sc_words[0][2]=spr_insn(0x7c0003a6u,6,920);
    prof.sc_words[0][3]=0x4c000064u;sc_init();assert(sc_npat==3);
    unsigned normal=0,pc_observer_differences=0,callback_pc_contract_failures=0;
    for(int pattern=0;pattern<3;pattern++)for(unsigned seed=0;seed<64;seed++) {
        NimbusCPU a=initial,b;
        for(unsigned reg=0;reg<32;reg++)a.gpr[reg]=(seed+reg)*2654435761u;
        a.pc=0x80004000u;a.lr=0x80002000u;a.cr=0x12345678u^seed;a.xer=0xabcdef00u|seed;
        a.msr=0x32u|((seed&1)?0x8000u:0)|((seed&2)?0x4000u:0)|((seed&4)?0x2000u:0)|((seed&8)?0x10000u:0);
        a.downcount=4096-(s64)seed;b=a;install(pattern);reset_sprs(seed);cpu=&a;now=0;inject=0;
        nimbus_ppc_system_call_exception(cpu,0x80004000u);
        cpu->exception=0; /* actual dispatch clears the taken exception before vector entry */
        assert(run_vector_stub());assert(now==(u64)sc_len[pattern]);
        /* Normalize vector's host-now charge into the HLE CPU-downcount ledger. */
        a.downcount-=(s64)now;
        struct Event reference[64];unsigned n=event_n;memcpy(reference,events,sizeof events);
        u32 spr_reference[1024];memcpy(spr_reference,spr_values,sizeof spr_values);
        reset_sprs(seed);cpu=&b;now=0;
        assert(host_sc_hle(cpu,0x80004000u)==1);
        assert(memcmp(&a,&b,sizeof a)==0);assert(memcmp(spr_reference,spr_values,sizeof spr_values)==0);
        assert(b.pc==0x80004004u);assert(b.downcount==4096-(s64)seed-sc_len[pattern]);assert(n==event_n);
        for(unsigned i=0;i<n;i++) {
            assert(reference[i].kind==events[i].kind && reference[i].cia==events[i].cia && reference[i].dc==events[i].dc);
            if(reference[i].pc!=events[i].pc)pc_observer_differences++;
            if(events[i].pc!=events[i].cia+4u)callback_pc_contract_failures++;
        }
        normal++;
    }
    unsigned refusals=0;NimbusCPU a=initial,b;
    a.pc=0x80004000u;a.downcount=100;cpu=&a;install(0);a.msr|=0x40u;b=a;
    assert(!host_sc_hle(&a,0x80004000u));assert(!memcmp(&a,&b,sizeof a));refusals++;
    a=initial;a.pc=0x80004000u;a.downcount=100;b=a;word(0xc00,0x60000000u);
    assert(!host_sc_hle(&a,0x80004000u));assert(!memcmp(&a,&b,sizeof a));refusals++;
    int saved_n=sc_npat;sc_npat=0;b=a;assert(!host_sc_hle(&a,0x80004000u));assert(!memcmp(&a,&b,sizeof a));sc_npat=saved_n;refusals++;
    u32 invalid[][2]={{0x80000000u,0x4c000064u},{0x4c000064u,0x60000000u},{0x60000000u,0x60000000u},
                     {0x7c1a02a6u,0x4c000064u}};
    for(unsigned i=0;i<4;i++){int before=sc_npat;assert(!sc_add(invalid[i],2,"adversarial"));assert(sc_npat==before);refusals++;}
    unsigned irq_cases=0,exception_cases=0;
    for(unsigned enabled=0;enabled<2;enabled++)for(unsigned source=0;source<3;source++) {
        a=initial;a.pc=0x80004000u;a.downcount=100;a.msr=(a.msr&~0x8000u)|(enabled?0x8000u:0);
        install(0);inject=0;pi_cause=source==0?1u:0u;pi_mask=1;dec_pending=source==1;
        int result=host_sc_hle(&a,0x80004000u);
        assert(result==((enabled&&source<2)?2:1));assert(a.pc==0x80004004u);
        assert(a.downcount==99);assert(a.exception==initial.exception);irq_cases++;
    }
    pi_cause=pi_mask=0;dec_pending=0;
    a=initial;a.pc=0x80004000u;a.downcount=100;install(1);reset_sprs(0);inject=2;
    assert(host_sc_hle(&a,0x80004000u)==2);assert(a.exception!=0 && a.program_exception!=0);
    assert(a.downcount==100-sc_len[1]);exception_cases++;
    printf("{\"normal_handler_equivalence\":%u,\"refusal_checks\":%u,\"callback_pc_observer_differences\":%u,\"callback_pc_contract_failures\":%u,\"irq_boundary_checks\":%u,\"callback_exception_preserved_checks\":%u,\"contract_pass\":%s}\n",normal,refusals,pc_observer_differences,callback_pc_contract_failures,irq_cases,exception_cases,callback_pc_contract_failures?"false":"true");
    nimbus_cpu_free(&initial);return 0;
}
'''


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--host-source',type=Path,required=True);parser.add_argument('--runtime',type=Path,required=True)
    parser.add_argument('--out',type=Path,required=True)
    parser.add_argument('--host-binary',type=Path,required=True)
    parser.add_argument('--contract',type=Path,required=True);args=parser.parse_args()
    source=args.host_source.read_bytes();text=source.decode();start=text.index('static u32 (*module_mfspr)')
    end=text.index('// ---------------------------------------------------------------------------\n// Events, interrupts, pacing',start)
    fragment=text[start:end]
    defines='\n'.join(line for line in text.splitlines() if line.startswith(('#define SC_MAX_WORDS ','#define SC_MAX_PAT ')))+'\n'
    args.out.mkdir(parents=True,exist_ok=False);c=args.out/'host_contract.c';c.write_text(defines+PRELUDE+fragment+DRIVER)
    exe=args.out/'host_contract'
    command=['clang-20','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-fno-fast-math','-fno-strict-aliasing',
             '-DNIMBUS_NO_FASTMEM','-DNIMBUS_NO_LEGACY_NAMES','-I'+str(args.runtime/'include'),str(c),str(args.runtime/'src/nimbus_cpu.c'),'-lm','-o',str(exe)]
    with (args.out/'compile.log').open('w') as log:subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,check=True)
    result=subprocess.run([str(exe)],capture_output=True,text=True)
    (args.out/'stdout.log').write_text(result.stdout);(args.out/'stderr.log').write_text(result.stderr)
    report={'schema':1,'qualified':False,'exit':result.returncode,'command':command,
            'host_source_sha256':hashlib.sha256(source).hexdigest(),
            'host_binary_sha256':hashlib.sha256(args.host_binary.read_bytes()).hexdigest(),
            'contract_sha256':hashlib.sha256(args.contract.read_bytes()).hexdigest(),'fragment_sha256':hashlib.sha256(fragment.encode()).hexdigest(),
            'runtime_source_sha256':hashlib.sha256((args.runtime/'src/nimbus_cpu.c').read_bytes()).hexdigest(),
            'fixture_sha256':hashlib.sha256(c.read_bytes()).hexdigest(),
            'scope':'Actual owned host interpreter/SC fragments, published runtime; cycle-ledger normalization explicit; no full scheduler/game claim'}
    if result.returncode==0:report['observations']=json.loads(result.stdout.strip().splitlines()[-1])
    (args.out/'RESULT.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report));raise SystemExit(result.returncode)


if __name__=='__main__':main()
