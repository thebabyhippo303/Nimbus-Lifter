# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Check emitted FP helper ABI/lowering contracts with asymmetric stubs.

The deterministic helpers are ABI probes, not an IEEE arithmetic oracle.
Actual FP arithmetic qualification is separate.
"""
import argparse
import ctypes
import json
from pathlib import Path
import struct
import subprocess

from recomp.frontend.decode import decode
from recomp.frontend.dol import Image, Section
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from recomp.ir.effects import runtime_table
from recomp.ir.verify import verify
from recomp.passes import CANDIDATE_NAMES, apply_candidate
from recomp.backend.cprint import emit


BASE = 0x80080000
HELPERS = {
    'nimbus_ppc_fadds': 1, 'nimbus_ppc_fsubs': 2, 'nimbus_ppc_fmuls': 3,
    'nimbus_ppc_fdivs': 4, 'nimbus_ppc_fadd': 5, 'nimbus_ppc_fsub': 6, 'nimbus_ppc_fmul': 7,
    'nimbus_ppc_fdiv': 8, 'nimbus_ppc_frsp': 9, 'nimbus_ppc_fma': 10, 'nimbus_ppc_fres': 11,
    'nimbus_ppc_frsqrte': 12, 'nimbus_ppc_fctiw': 13, 'nimbus_ppc_ps_add_op': 20,
    'nimbus_ppc_ps_sub_op': 21, 'nimbus_ppc_ps_mul_op': 22, 'nimbus_ppc_ps_div_op': 23,
    'nimbus_ppc_ps_madd_op': 24, 'nimbus_ppc_ps_sum0': 25, 'nimbus_ppc_ps_sum1': 26,
    'nimbus_ppc_ps_madds0': 27, 'nimbus_ppc_ps_madds1': 28, 'nimbus_ppc_ps_muls0': 29,
    'nimbus_ppc_ps_muls1': 30, 'nimbus_ppc_ps_res_op': 31, 'nimbus_ppc_ps_rsqrte_op': 32,
    'nimbus_ppc_fcmp': 40,
}
SCALAR_XO = {
    'fdivs': (59, 18), 'fsubs': (59, 20), 'fadds': (59, 21), 'fmuls': (59, 25),
    'fdiv': (63, 18), 'fsub': (63, 20), 'fadd': (63, 21), 'fmul': (63, 25),
    'fmsubs': (59, 28), 'fmadds': (59, 29), 'fnmsubs': (59, 30), 'fnmadds': (59, 31),
    'fmsub': (63, 28), 'fmadd': (63, 29), 'fnmsub': (63, 30), 'fnmadd': (63, 31),
    'fres': (59, 24), 'frsqrte': (63, 26), 'frsp': (63, 12),
    'fctiw': (63, 14), 'fctiwz': (63, 15),
}
PAIRED_XO = {
    'ps_sum0': 10, 'ps_sum1': 11, 'ps_muls0': 12, 'ps_muls1': 13,
    'ps_madds0': 14, 'ps_madds1': 15, 'ps_div': 18, 'ps_sub': 20,
    'ps_add': 21, 'ps_res': 24, 'ps_mul': 25, 'ps_rsqrte': 26,
    'ps_msub': 28, 'ps_madd': 29, 'ps_nmsub': 30, 'ps_nmadd': 31,
}
COMPARE_XO = {'ps_cmpu0': 0, 'ps_cmpo0': 32, 'ps_cmpu1': 64, 'ps_cmpo1': 96}
SCALAR_COMPARE_XO = {'fcmpu': 0, 'fcmpo': 32}
ALIASES = ((7, 3, 5, 11), (3, 3, 5, 11), (5, 3, 5, 11), (11, 3, 5, 11),
           (7, 3, 3, 11), (7, 3, 5, 3), (7, 3, 5, 5))
F64_FROM_BITS = 0x400921FB54442D18


def _encode_scalar(name, d, a, b, c, rc):
    primary, xo = SCALAR_XO[name]
    has_c=(name in ('fmuls','fmul') or 'madd' in name or 'msub' in name)
    c_field=c if has_c else 0
    if name in ('fres','frsqrte','fctiw','fctiwz','frsp'):a=0
    if name in ('fmuls','fmul'):b=0
    return (primary << 26) | (d << 21) | (a << 16) | (b << 11) | (c_field << 6) | (xo << 1) | rc


def _encode_paired(name, d, a, b, c, rc):
    xo = PAIRED_XO[name]
    has_c=(name in ('ps_mul','ps_muls0','ps_muls1','ps_madds0','ps_madds1',
                    'ps_sum0','ps_sum1','ps_madd','ps_msub','ps_nmadd','ps_nmsub'))
    c_field=c if has_c else 0
    if name in ('ps_res','ps_rsqrte'):a=0
    if name in ('ps_mul','ps_muls0','ps_muls1'):b=0
    return (4 << 26) | (d << 21) | (a << 16) | (b << 11) | (c_field << 6) | (xo << 1) | rc


def _encode_compare(name, d, a, b):
    primary,xo=(63,SCALAR_COMPARE_XO[name]) if name in SCALAR_COMPARE_XO else (4,COMPARE_XO[name])
    return (primary << 26) | (d << 23) | (a << 16) | (b << 11) | (xo << 1)


def _vectors():
    vectors=[]
    for name in SCALAR_XO:
        for d,a,b,c in ALIASES:
            for rc in (0,1):
                vectors.append({'name':name,'word':_encode_scalar(name,d,a,b,c,rc),
                                'd':d,'a':a,'b':b,'c':c,'rc':rc})
    for name in PAIRED_XO:
        for d,a,b,c in ALIASES:
            for rc in (0,1):
                vectors.append({'name':name,'word':_encode_paired(name,d,a,b,c,rc),
                                'd':d,'a':a,'b':b,'c':c,'rc':rc})
    for name in COMPARE_XO:
        for d,a,b,c in ALIASES:
            crfd=d&7
            vectors.append({'name':name,'word':_encode_compare(name,crfd,a,b),
                            'd':crfd,'a':a,'b':b,'c':c,'rc':0})
    for name in SCALAR_COMPARE_XO:
        for d,a,b,c in ALIASES:
            crfd=d&7
            vectors.append({'name':name,'word':_encode_compare(name,crfd,a,b),
                            'd':crfd,'a':a,'b':b,'c':c,'rc':0})
    return vectors


def _helper_name(vector):
    name=vector['name']
    if name in ('fadds','fsubs','fmuls'):
        return {'fadds':'nimbus_ppc_fadds','fsubs':'nimbus_ppc_fsubs','fmuls':'nimbus_ppc_fmuls'}[name]
    if name in ('fdivs','fadd','fsub','fmul','fdiv','frsp'):
        return {'fdivs':'nimbus_ppc_fdivs','fadd':'nimbus_ppc_fadd','fsub':'nimbus_ppc_fsub','fmul':'nimbus_ppc_fmul',
                'fdiv':'nimbus_ppc_fdiv','frsp':'nimbus_ppc_frsp'}[name]
    if name.startswith('f') and ('madd' in name or 'msub' in name):
        return 'nimbus_ppc_fma'
    if name in ('fres','frsqrte','fctiw','fctiwz'):
        return 'nimbus_ppc_fctiw' if name.startswith('fctiw') else 'nimbus_ppc_'+name
    if name.startswith('ps_cmp') or name in SCALAR_COMPARE_XO:
        return 'nimbus_ppc_fcmp'
    if name in ('ps_add','ps_sub','ps_mul','ps_div'):
        return 'nimbus_ppc_'+name+'_op'
    if name in ('ps_madd','ps_msub','ps_nmadd','ps_nmsub'):
        return 'nimbus_ppc_ps_madd_op'
    if name in ('ps_res','ps_rsqrte'):
        return 'nimbus_ppc_'+name+'_op'
    return 'nimbus_ppc_'+name


def _header(names):
    prototypes=['bool nimbus_ppc_fp_available(NimbusCPU *,u32);',
                'bool nimbus_ppc_fp_available_inline(NimbusCPU *,u32);']
    scalar=('nimbus_ppc_fadds','nimbus_ppc_fsubs','nimbus_ppc_fmuls','nimbus_ppc_fdivs',
            'nimbus_ppc_fadd','nimbus_ppc_fsub','nimbus_ppc_fmul','nimbus_ppc_fdiv')
    prototypes.extend(f'void {name}(NimbusCPU *,u8,u8,u8);' for name in scalar)
    prototypes.extend([
        'bool nimbus_ppc_fma(NimbusCPU *,f64,f64,f64,bool,bool,bool,f64 *);',
        'bool nimbus_ppc_fres(NimbusCPU *,f64,f64 *);',
        'bool nimbus_ppc_frsqrte(NimbusCPU *,f64,f64 *);',
        'bool nimbus_ppc_fctiw(NimbusCPU *,f64,bool,u64 *);',
        'void nimbus_ppc_fcmp(NimbusCPU *,u8,f64,f64,bool);',
        'void nimbus_ppc_ps_add_op(NimbusCPU *,u8,u8,u8);',
        'void nimbus_ppc_ps_sub_op(NimbusCPU *,u8,u8,u8);',
        'void nimbus_ppc_ps_mul_op(NimbusCPU *,u8,u8,u8);',
        'void nimbus_ppc_ps_div_op(NimbusCPU *,u8,u8,u8);',
        'void nimbus_ppc_ps_madd_op(NimbusCPU *,u8,u8,u8,u8,bool,bool);',
        'void nimbus_ppc_ps_sum0(NimbusCPU *,u8,u8,u8,u8);',
        'void nimbus_ppc_ps_sum1(NimbusCPU *,u8,u8,u8,u8);',
        'void nimbus_ppc_ps_madds0(NimbusCPU *,u8,u8,u8,u8);',
        'void nimbus_ppc_ps_madds1(NimbusCPU *,u8,u8,u8,u8);',
        'void nimbus_ppc_ps_muls0(NimbusCPU *,u8,u8,u8);',
        'void nimbus_ppc_ps_muls1(NimbusCPU *,u8,u8,u8);',
        'void nimbus_ppc_ps_res_op(NimbusCPU *,u8,u8);',
        'void nimbus_ppc_ps_rsqrte_op(NimbusCPU *,u8,u8);',
        'void nimbus_ppc_frsp(NimbusCPU *,u8,u8);',
        'static inline f64 nimbus_f64_from_bits(u64 bits) { union { u64 u; f64 d; } v; v.u=bits; return v.d; }',
    ])
    lines=['#ifndef FP_ABI_GENERATED_H','#define FP_ABI_GENERATED_H',
           '#include <stdbool.h>','#include <stdint.h>',
           'typedef uint8_t u8; typedef uint32_t u32; typedef uint64_t u64; typedef int64_t s64; typedef float f32; typedef double f64;',
           '/* Asymmetric ABI stubs exercise fallback; real arithmetic gates exercise fast acceptance. */',
           'static inline bool nimbus_recomp_fast_fp(void) { return false; }',
           'static inline f64 nimbus_recomp_fp_operand(f64 x) { return x; }',
           'u64 nimbus_f64_bits(f64); f32 nimbus_round_single(u32,f64); f64 nimbus_multiplier25(u64);',
           'typedef struct NimbusCPU {',
           '    u32 pc; u32 lr; int64_t downcount; f64 fpr[32]; f64 ps1[32]; u32 cr; u32 fpscr;',
           '    bool available; bool helper_success; u32 availability_calls; u32 available_address;',
           '    u32 last_helper; u32 index_args[8]; f64 value_args[8]; u32 flags[3];',
           '} NimbusCPU;']
    lines.extend(prototypes)
    lines.extend([
        'static inline void nimbus_ppc_single_result_(NimbusCPU *c,u8 d,f64 v) { (void)c;(void)d;(void)v; __builtin_trap(); }',
        'static inline u32 nimbus_fpscr_with_fprf(u32 fpscr,u32 cls) { (void)fpscr;(void)cls; __builtin_trap(); }',
        'static inline u32 nimbus_ppc_classify_f64_(f64 v) { (void)v; __builtin_trap(); }',
    ])
    lines.extend(['void fp_abi_run(u32,NimbusCPU *);','#endif',''])
    return '\n'.join(lines)


def _stubs():
    lines=[
        'static void mark(NimbusCPU *c,u32 id,u32 n,u32 a,u32 b,u32 d) {',
        '    c->last_helper=id; c->index_args[0]=n; c->index_args[1]=a;',
        '    c->index_args[2]=b; c->index_args[3]=d; c->fpscr=0xD0000000u;',
        '}',
        'static f64 result(u32 id,u32 d) { return 9000.0+(f64)(id*16+d); }',
        'bool nimbus_ppc_fp_available(NimbusCPU *c,u32 cia) { c->availability_calls++; c->available_address=cia; return c->available; }',
        'bool nimbus_ppc_fp_available_inline(NimbusCPU *c,u32 cia) { return nimbus_ppc_fp_available(c,cia); }',
    ]
    direct={
        'nimbus_ppc_fadds':1,'nimbus_ppc_fsubs':2,'nimbus_ppc_fmuls':3,'nimbus_ppc_fdivs':4,
        'nimbus_ppc_fadd':5,'nimbus_ppc_fsub':6,'nimbus_ppc_fmul':7,'nimbus_ppc_fdiv':8,
        'nimbus_ppc_ps_add_op':20,'nimbus_ppc_ps_sub_op':21,'nimbus_ppc_ps_mul_op':22,'nimbus_ppc_ps_div_op':23,
    }
    for name,ident in direct.items():
        lines.append(f'void {name}(NimbusCPU *c,u8 d,u8 a,u8 b) {{ mark(c,{ident},d,a,b,0);')
        if ident>=20:
            lines.append('    c->value_args[0]=c->fpr[a]; c->value_args[1]=c->ps1[a];')
            lines.append('    c->value_args[2]=c->fpr[b]; c->value_args[3]=c->ps1[b];')
        else:
            lines.append('    c->value_args[0]=c->fpr[a]; c->value_args[1]=c->fpr[b];')
        lines.append(f'    c->fpr[d]=result({ident},d);')
        if ident>=20:lines.append('    c->ps1[d]=result(120,d);')
        lines.append('}')
    lines.extend([
        'void nimbus_ppc_frsp(NimbusCPU *c,u8 d,u8 b) { mark(c,9,d,b,0,0); c->value_args[0]=c->fpr[b]; c->fpr[d]=result(9,d); }',
        'bool nimbus_ppc_fma(NimbusCPU *c,f64 a,f64 x,f64 b,bool single,bool subtract,bool negative,f64 *out) {',
        '    mark(c,10,0,0,0,0); c->value_args[0]=a; c->value_args[1]=x; c->value_args[2]=b;',
        '    c->flags[0]=single; c->flags[1]=subtract; c->flags[2]=negative; *out=result(10,0); return c->helper_success;',
        '}',
        'bool nimbus_ppc_fres(NimbusCPU *c,f64 value,f64 *out) { mark(c,11,0,0,0,0); c->value_args[0]=value; *out=result(11,0); return c->helper_success; }',
        'bool nimbus_ppc_frsqrte(NimbusCPU *c,f64 value,f64 *out) { mark(c,12,0,0,0,0); c->value_args[0]=value; *out=result(12,0); return c->helper_success; }',
        'bool nimbus_ppc_fctiw(NimbusCPU *c,f64 value,bool zero,u64 *out) { mark(c,13,0,0,0,0); c->value_args[0]=value; c->flags[0]=zero; *out=0x400921FB54442D18ull; return c->helper_success; }',
        'void nimbus_ppc_fcmp(NimbusCPU *c,u8 field,f64 a,f64 b,bool ordered) {',
        '    mark(c,40,field,0,0,0); c->value_args[0]=a; c->value_args[1]=b; c->flags[0]=ordered;',
        '    u32 shift=28u-4u*field; c->cr=(c->cr&~(15u<<shift))|(10u<<shift);',
        '}',
        'static void paired(NimbusCPU *c,u32 id,u8 d,u8 a,u8 b,u8 x,u8 y) {',
        '    mark(c,id,d,a,b,x); c->index_args[4]=y;',
        '    if (id==24 || (id>=25 && id<=28)) {',
        '        c->value_args[0]=c->fpr[a]; c->value_args[1]=c->ps1[a];',
        '        c->value_args[2]=c->fpr[b]; c->value_args[3]=c->ps1[b];',
        '        c->value_args[4]=c->fpr[x]; c->value_args[5]=c->ps1[x];',
        '    } else if (id==29 || id==30) {',
        '        c->value_args[0]=c->fpr[a]; c->value_args[1]=c->ps1[a];',
        '        c->value_args[2]=id==29 ? c->fpr[b] : c->ps1[b];',
        '    } else if (id==31 || id==32) {',
        '        c->value_args[0]=c->fpr[a]; c->value_args[1]=c->ps1[a];',
        '    } else {',
        '        c->value_args[0]=c->fpr[a]; c->value_args[1]=c->ps1[a];',
        '        c->value_args[2]=c->fpr[b]; c->value_args[3]=c->ps1[b];',
        '    }',
        '    c->fpr[d]=result(id,d); c->ps1[d]=result(id,d)+0.25;',
        '}',
        'void nimbus_ppc_ps_madd_op(NimbusCPU *c,u8 d,u8 a,u8 x,u8 b,bool sub,bool neg) { paired(c,24,d,a,x,b,sub); c->flags[0]=sub; c->flags[1]=neg; }',
    ])
    for name,ident in (('nimbus_ppc_ps_sum0',25),('nimbus_ppc_ps_sum1',26),('nimbus_ppc_ps_madds0',27),('nimbus_ppc_ps_madds1',28)):
        lines.append(f'void {name}(NimbusCPU *c,u8 d,u8 a,u8 x,u8 b) {{ paired(c,{ident},d,a,x,b,0); }}')
    for name,ident in (('nimbus_ppc_ps_muls0',29),('nimbus_ppc_ps_muls1',30)):
        lines.append(f'void {name}(NimbusCPU *c,u8 d,u8 a,u8 x) {{ paired(c,{ident},d,a,x,0,0); }}')
    for name,ident in (('nimbus_ppc_ps_res_op',31),('nimbus_ppc_ps_rsqrte_op',32)):
        lines.append(f'void {name}(NimbusCPU *c,u8 d,u8 b) {{ paired(c,{ident},d,b,0,0,0); }}')
    return '\n'.join(lines)+'\n'


class NimbusCPU(ctypes.Structure):
    _fields_=[('pc',ctypes.c_uint32),('lr',ctypes.c_uint32),('downcount',ctypes.c_int64),
              ('fpr',ctypes.c_double*32),('ps1',ctypes.c_double*32),
              ('cr',ctypes.c_uint32),('fpscr',ctypes.c_uint32),
              ('available',ctypes.c_bool),('helper_success',ctypes.c_bool),
              ('availability_calls',ctypes.c_uint32),('available_address',ctypes.c_uint32),
              ('last_helper',ctypes.c_uint32),('index_args',ctypes.c_uint32*8),
              ('value_args',ctypes.c_double*8),('flags',ctypes.c_uint32*3)]


def _state(available=True,success=True):
    cpu=NimbusCPU();cpu.pc=BASE;cpu.lr=0xDEAD0000;cpu.downcount=1000;cpu.cr=0x12345678
    cpu.fpscr=0x10000000;cpu.available=available;cpu.helper_success=success
    for index in range(32):
        cpu.fpr[index]=100.25+index*10
        cpu.ps1[index]=500.75+index*13
    return cpu


def _expected_call(v):
    name,d,a,b,c=v['name'],v['d'],v['a'],v['b'],v['c']
    helper=_helper_name(v);ident=HELPERS[helper]
    if name.startswith('ps_cmp') or name in SCALAR_COMPARE_XO:
        lane=int(name[-1]) if name.startswith('ps_cmp') else 0
        pair=([100.25+a*10,100.25+b*10] if not lane else
              [500.75+a*13,500.75+b*13])
        return ident,[d],pair,[int('cmpo' in name)]
    if name in ('fres','frsqrte','fctiw','fctiwz'):
        return ident,[],[100.25+b*10],[int(name=='fctiwz') if name.startswith('fctiw') else 0]
    if name.startswith('f') and ('madd' in name or 'msub' in name):
        return (ident,[],[100.25+a*10,100.25+c*10,100.25+b*10],
                [int(name.endswith('s')),int('msub' in name),int(name.startswith('fn'))])
    if name in ('fadds','fsubs','fmuls','fdivs','fadd','fsub','fmul','fdiv','frsp'):
        if name=='frsp':return ident,[d,b],[100.25+b*10],[]
        operand=c if 'mul' in name else b
        return ident,[d,a,operand],[100.25+a*10,100.25+operand*10],[]
    if name in ('ps_add','ps_sub','ps_div'):
        return ident,[d,a,b],[100.25+a*10,500.75+a*13,100.25+b*10,500.75+b*13],[]
    if name=='ps_mul':return ident,[d,a,c],[100.25+a*10,500.75+a*13,100.25+c*10,500.75+c*13],[]
    if name in ('ps_madd','ps_msub','ps_nmadd','ps_nmsub'):
        return (ident,[d,a,c,b],[100.25+a*10,500.75+a*13,100.25+c*10,
                                 500.75+c*13,100.25+b*10,500.75+b*13],
                [int('msub' in name),int(name.startswith('ps_n'))])
    if name in ('ps_sum0','ps_sum1','ps_madds0','ps_madds1'):
        return ident,[d,a,c,b],[100.25+a*10,500.75+a*13,100.25+c*10,
                                500.75+c*13,100.25+b*10,500.75+b*13],[]
    if name in ('ps_muls0','ps_muls1'):
        lane=100.25+c*10 if name.endswith('0') else 500.75+c*13
        return ident,[d,a,c],[100.25+a*10,500.75+a*13,lane],[]
    if name in ('ps_res','ps_rsqrte'):
        return ident,[d,b],[100.25+b*10,500.75+b*13],[]
    raise ValueError(f'no ABI expectation for {name}')


def _verify_vector(library,index,v,*,available=True,success=True):
    cpu=_state(available,success)
    cpu.pc=BASE+index*16
    before_fpr=list(cpu.fpr);before_ps1=list(cpu.ps1);before_cr=cpu.cr
    library.fp_abi_run(index,ctypes.byref(cpu))
    if cpu.availability_calls!=1 or cpu.available_address!=BASE+(index*16):
        raise AssertionError({'vector':v,'availability_calls':cpu.availability_calls,
                              'available_address':hex(cpu.available_address)})
    helper=_helper_name(v);ident=HELPERS[helper]
    if not available:
        if cpu.last_helper!=0 or list(cpu.fpr)!=before_fpr or list(cpu.ps1)!=before_ps1 or cpu.cr!=before_cr:
            raise AssertionError({'vector':v,'error':'availability-false path called or wrote helper',
                                  'last_helper':cpu.last_helper})
        return 'availability_false'
    if cpu.last_helper!=ident:
        raise AssertionError({'vector':v,'expected_helper':helper,'actual_id':cpu.last_helper})
    expected_id,indices,values,flags=_expected_call(v)
    if expected_id!=ident:raise AssertionError('internal helper identity mismatch')
    expected_indices={i:value for i,value in enumerate(indices)}
    name=v['name']
    scalar_fma=name.startswith('f') and ('madd' in name or 'msub' in name)
    if name in ('fres','frsqrte','fctiw','fctiwz') or scalar_fma:
        expected_indices={}
    elif name.startswith('ps_cmp') or name in SCALAR_COMPARE_XO:
        expected_indices={0:v['d']}
    for position,value in expected_indices.items():
        if cpu.index_args[position]!=value:
            raise AssertionError({'vector':v,'index_argument':position,
                                  'actual':cpu.index_args[position],'expected':value})
    if len(values):
        for position,value in enumerate(values):
            actual=cpu.value_args[position]
            if actual!=value:
                raise AssertionError({'vector':v,'value_argument':position,'actual':actual,'expected':value})
    for position,value in enumerate(flags):
        if cpu.flags[position]!=value:
            raise AssertionError({'vector':v,'flag':position,'actual':cpu.flags[position],'expected':value})

    d=v['d']
    conditional=name in ('fres','frsqrte','fctiw','fctiwz') or scalar_fma
    writes=success or not conditional
    after_fpr=list(before_fpr);after_ps1=list(before_ps1)
    if writes:
        if name=='fctiw' or name=='fctiwz':
            value=struct.unpack('>d',struct.pack('>Q',F64_FROM_BITS))[0]
            after_fpr[d]=value
        elif name in ('fres','frsqrte'):
            after_fpr[d]=9000.0+HELPERS['nimbus_ppc_'+name]*16
            if name=='fres':after_ps1[d]=after_fpr[d]
        elif scalar_fma:
            after_fpr[d]=9000.0+10*16
            if name.endswith('s'):after_ps1[d]=after_fpr[d]
        elif name.startswith('ps_cmp') or name in SCALAR_COMPARE_XO:
            pass
        elif name.startswith('ps_'):
            after_fpr[d]=9000.0+ident*16+d
            after_ps1[d]=9000.0+120*16+d if ident<24 else 9000.0+ident*16+d+0.25
        elif name.startswith('f'):
            after_fpr[d]=9000.0+ident*16+d
    if list(cpu.fpr)!=after_fpr or list(cpu.ps1)!=after_ps1:
        raise AssertionError({'vector':v,'fpr_actual':list(cpu.fpr),'fpr_expected':after_fpr,
                              'ps1_actual':list(cpu.ps1),'ps1_expected':after_ps1,'success':success})
    if name.startswith('ps_cmp') or name in SCALAR_COMPARE_XO:
        shift=28-4*d
        expected_cr=(before_cr&~(15<<shift))|(10<<shift)
    elif v['rc']:
        expected_cr=(before_cr&~0x0F000000)|0x0D000000
    else:expected_cr=before_cr
    if cpu.cr!=expected_cr:
        raise AssertionError({'vector':v,'cr_actual':hex(cpu.cr),'cr_expected':hex(expected_cr)})
    return 'success' if success else 'writeback_suppressed'


def main(argv=None):
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out',required=True)
    parser.add_argument('--compiler',default='clang-20')
    parser.add_argument('--candidate-pass',choices=CANDIDATE_NAMES)
    args=parser.parse_args(argv)
    out=Path(args.out).resolve();(out/'funcs').mkdir(parents=True,exist_ok=True)
    effects=runtime_table() if args.candidate_pass else None
    vectors=_vectors();ranges=[];symbols=[]
    for index,vector in enumerate(vectors):
        start=BASE+16*index
        words=(vector['word'],0x4E800020)
        function_range=FunctionRange(start,start+8);ranges.append(function_range);symbols.append(function_range.symbol)
        decoded=decode(vector['word'],start)
        if decoded.name!=vector['name']:
            raise AssertionError({'vector':vector,'decoded_name':decoded.name})
        image=Image((Section(0,start,struct.pack('>II',*words),True),),start)
        function=build(image,function_range)
        if args.candidate_pass:
            verify(function,effects)
            function=apply_candidate(args.candidate_pass,function,effects)
        source,_=emit(function,'fp-abi-golden')
        (out/'funcs'/f'{function_range.symbol}.c').write_text(source,encoding='utf-8')

    (out/'generated.h').write_text(_header(symbols),encoding='utf-8')
    c_lines=['#include "generated.h"']
    c_lines.extend(f'#include "funcs/{symbol}.c"' for symbol in symbols)
    c_lines.append('static void (*const fp_functions[])(NimbusCPU *) = {'+','.join(symbols)+'};')
    c_lines.append('void fp_abi_run(u32 index,NimbusCPU *cpu) { fp_functions[index](cpu); }')
    c_lines.append(_stubs())
    c_source='\n'.join(c_lines)+'\n'
    (out/'fp_abi.c').write_text(c_source,encoding='utf-8')
    library_path=out/'fp_abi.so'
    subprocess.run([args.compiler,'-std=c11','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared',
                    '-ffp-contract=off','-fno-fast-math','-fno-strict-aliasing','-DNIMBUS_NO_LEGACY_NAMES','-I'+str(out),str(out/'fp_abi.c'),
                    '-o',str(library_path)],check=True)
    library=ctypes.CDLL(str(library_path));run=library.fp_abi_run
    run.argtypes=[ctypes.c_uint32,ctypes.POINTER(NimbusCPU)];run.restype=None
    counts={'success':0,'writeback_suppressed':0,'availability_false':0}
    conditional={'fres','frsqrte','fctiw','fctiwz'}
    for index,vector in enumerate(vectors):
        counts[_verify_vector(library,index,vector,available=True,success=True)]+=1
        name=vector['name']
        if name in conditional or (name.startswith('f') and ('madd' in name or 'msub' in name)):
            counts[_verify_vector(library,index,vector,available=True,success=False)]+=1
        counts[_verify_vector(library,index,vector,available=False,success=True)]+=1
    report={'status':'ok','vectors':len(vectors),'checks':sum(counts.values()),'counts':counts,
            'candidate_pass':args.candidate_pass,
            'scope':'FP helper ABI, operand/index lowering, destination routing, guarded writeback, availability and Rc; not an IEEE arithmetic oracle'}
    (out/'report.json').write_text(json.dumps(report,indent=2,sort_keys=True)+'\n',encoding='utf-8')
    print(json.dumps(report,sort_keys=True),flush=True)


if __name__=='__main__':main()
