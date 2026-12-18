# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Targeted independent golden checks for PPC state transfers and raw FP operations.

The oracle below uses integer/bit-field operations only. It intentionally omits
floating-point arithmetic; raw move/sign/select and lane routing are modeled
from recomp.workspace import SOURCE_ROOT
from their input encodings, independently of the IR and C printer.
"""
import argparse
import ctypes
from dataclasses import dataclass
import hashlib
import json
import random
from pathlib import Path
import struct
import subprocess

from recomp.frontend.decode import TABLE, decode
from recomp.frontend.dol import Image, Section
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from recomp.ir.verify import verify
from recomp.ir.effects import runtime_table
from recomp.passes import CANDIDATE_NAMES, apply_candidate
from recomp.backend.cprint import emit
from recomp.backend.header import emit as header


MASK32 = 0xFFFFFFFF
MASK64 = 0xFFFFFFFFFFFFFFFF
CR, XER, FPSCR, MSR = 32, 33, 34, 35
SR = 36
GQR = 52
HID2, LR, CTR, EAR, SRR0, SRR1 = 60, 61, 62, 63, 64, 65
FPR, PS1 = 66, 98
PC, EXCEPTION, PROGRAM_EXCEPTION = 130, 131, 132
STATE_SIZE = 133
MSR_FP = 0x00002000
NIMBUS_PPC_EXC_FP_UNAVAILABLE = 1 << 5
FPSCR_VX = 0x20000000
FPSCR_FEX = 0x40000000
FPSCR_VX_ALL = 0x01F80700


@dataclass
class Vector:
    start: int
    name: str
    instructions: tuple
    words: tuple


def _spec(name):
    return next(spec for spec in TABLE if spec.name == name)


def _word(name, *, d=0, a=0, b=0, c=0, rc=0, extra=0):
    return (_spec(name).bits | (d << 21) | (a << 16) | (b << 11) |
            (c << 6) | extra | (rc & 1))


def _spr_word(name, reg, spr):
    raw_spr = ((spr & 31) << 5) | (spr >> 5)
    xo = 339 if name == "mfspr" else 467
    return (31 << 26) | (reg << 21) | (raw_spr << 11) | (xo << 1)


def _mfsr_word(name, reg, selector):
    xo = {"mtsr": 210, "mtsrin": 242, "mfsr": 595, "mfsrin": 659}[name]
    return (31 << 26) | (reg << 21) | (selector << 16 if name in ("mtsr", "mfsr")
                                      else selector << 11) | (xo << 1)


def _cr_logic_word(name, destination, left, right):
    xo = {"crand": 257, "crandc": 129, "creqv": 289, "crnand": 225,
          "crnor": 33, "cror": 449, "crorc": 417, "crxor": 193}[name]
    return (19 << 26) | (destination << 21) | (left << 16) | (right << 11) | (xo << 1)


def _float32_as_f64_bits(bits):
    value = struct.unpack(">f", struct.pack(">I", bits & MASK32))[0]
    return struct.unpack(">Q", struct.pack(">d", value))[0]


def _f64(bits):
    return struct.unpack(">d", struct.pack(">Q", bits & MASK64))[0]


def _f32_bits_from_f64(bits):
    value = _f64(bits)
    return struct.unpack(">I", struct.pack(">f", value))[0]


def _f32_ge_zero(bits):
    single_bits = _f32_bits_from_f64(bits)
    if (single_bits & 0x7F800000) == 0x7F800000 and (single_bits & 0x007FFFFF):
        return False
    return not (single_bits & 0x80000000) or (single_bits & 0x7FFFFFFF) == 0


def _fpscr_summarise(value):
    value &= ~(FPSCR_VX | FPSCR_FEX)
    if value & FPSCR_VX_ALL:
        value |= FPSCR_VX
    if ((value >> 22) & value & 0xF8) != 0:
        value |= FPSCR_FEX
    return value & MASK32


def _write_cr_field(state, field, value):
    shift = 28 - 4 * field
    state[CR] = ((state[CR] & ~(15 << shift)) | ((value & 15) << shift)) & MASK32


def _read_cr_field(state, field):
    return (state[CR] >> (28 - 4 * field)) & 15


def _fp_record(state, ins):
    if ins.rc:
        _write_cr_field(state, 1, state[FPSCR] >> 28)


def _raise_fp_unavailable(state, address):
    old = state[MSR] & MASK32
    cleared = sum(1 << (31 - bit) for bit in
                  (13, 16, 17, 18, 20, 21, 22, 23, 26, 27, 29, 30, 31))
    msr = old & ~cleared
    if old & (1 << (31 - 15)):
        msr |= 1
    saved = (1 << 31) | 0x07C00000 | 0x0000FFFF
    state[SRR0] = address & MASK32
    state[SRR1] = old & saved
    state[EXCEPTION] = (state[EXCEPTION] | NIMBUS_PPC_EXC_FP_UNAVAILABLE) & MASK32
    state[MSR] = msr & MASK32
    vector = 0x800 + (0xFFF00000 if msr & (1 << (31 - 25)) else 0)
    state[PC] = vector & MASK32


def _model_one(state, ins):
    n, w = ins.name, ins.word
    if n in {"crand", "crandc", "creqv", "crnand", "crnor", "cror", "crorc", "crxor"}:
        left = (state[CR] >> (31 - ins.a)) & 1
        right = (state[CR] >> (31 - ins.b)) & 1
        if n == "crand": result = left & right
        elif n == "crandc": result = left & (right ^ 1)
        elif n == "cror": result = left | right
        elif n == "crorc": result = left | (right ^ 1)
        elif n == "crxor": result = left ^ right
        elif n == "creqv": result = left ^ right ^ 1
        elif n == "crnand": result = (left & right) ^ 1
        else: result = (left | right) ^ 1
        mask = 1 << (31 - ins.d)
        state[CR] = (state[CR] & ~mask) | ((result & 1) * mask)
    elif n == "mfcr":
        state[ins.d] = state[CR]
    elif n == "mtcrf":
        crm = (w >> 12) & 255
        source = state[ins.d]
        for field in range(8):
            if crm & (0x80 >> field):
                _write_cr_field(state, field, source >> (28 - 4 * field))
    elif n == "mcrf":
        _write_cr_field(state, ins.crd, _read_cr_field(state, ins.crs))
    elif n == "mcrxr":
        _write_cr_field(state, ins.crd, state[XER] >> 28)
        state[XER] &= 0x1FFFFFFF
    elif n in ("mfmsr", "mtmsr"):
        if n == "mfmsr": state[ins.d] = state[MSR]
        else: state[MSR] = state[ins.d] & MASK32
    elif n in ("mfspr", "mtspr"):
        spr_fields = {1: XER, 8: LR, 9: CTR, 26: SRR0, 27: SRR1, 282: EAR, 920: HID2}
        spr = ins.spr
        target = GQR + spr - 912 if 912 <= spr <= 919 else spr_fields[spr]
        if n == "mfspr": state[ins.d] = state[target]
        else: state[target] = state[ins.d] & MASK32
    elif n in ("mfsr", "mtsr", "mfsrin", "mtsrin"):
        selector = (state[ins.b] >> 28) & 15 if n.endswith("in") else ins.a & 15
        if n.startswith("mf"): state[ins.d] = state[SR + selector]
        else: state[SR + selector] = state[ins.d] & MASK32
    elif n in ("mtfsb0", "mtfsb1"):
        if ins.d not in (1, 2):
            mask = 1 << (31 - ins.d)
            state[FPSCR] = ((state[FPSCR] & ~mask) if n == "mtfsb0"
                            else (state[FPSCR] | mask)) & MASK32
    elif n == "mffs":
        state[FPR + ins.d] = 0xFFF8000000000000 | state[FPSCR]
    elif n == "mcrfs":
        source_shift = 28 - 4 * ins.crs
        _write_cr_field(state, ins.crd, (state[FPSCR] >> source_shift) & 15)
        state[FPSCR] &= ~(0x83F80700 & (15 << source_shift))
        state[FPSCR] = _fpscr_summarise(state[FPSCR])
    elif n == "mtfsfi":
        shift = 28 - 4 * ins.crd
        immediate = (w >> 12) & 15
        state[FPSCR] = _fpscr_summarise((state[FPSCR] & ~(15 << shift)) | (immediate << shift))
    elif n == "mtfsf":
        fm = (w >> 17) & 255
        source = state[FPR + ins.b] & MASK32
        value = state[FPSCR]
        for field in range(8):
            if fm & (1 << (7 - field)):
                shift = 28 - 4 * field
                value = (value & ~(15 << shift)) | (source & (15 << shift))
        state[FPSCR] = _fpscr_summarise(value)
    elif n in ("fmr", "fneg", "fabs", "fnabs"):
        bits = state[FPR + ins.b]
        if n == "fneg": bits ^= 1 << 63
        elif n == "fabs": bits &= ~(1 << 63)
        elif n == "fnabs": bits |= 1 << 63
        state[FPR + ins.d] = bits & MASK64
    elif n == "fsel":
        selector_bits = state[FPR + ins.a]
        selector = _f64(selector_bits)
        use_c = selector == 0.0 or selector > 0.0
        state[FPR + ins.d] = state[FPR + (ins.c if use_c else ins.b)]
    elif n in ("ps_mr", "ps_neg", "ps_abs", "ps_nabs"):
        values = [state[FPR + ins.b], state[PS1 + ins.b]]
        if n != "ps_mr":
            for lane, bits64 in enumerate(values):
                bits32 = _f32_bits_from_f64(bits64)
                if n == "ps_neg": bits32 ^= 1 << 31
                elif n == "ps_abs": bits32 &= ~(1 << 31)
                else: bits32 |= 1 << 31
                values[lane] = _float32_as_f64_bits(bits32)
        state[FPR + ins.d], state[PS1 + ins.d] = values
    elif n == "ps_sel":
        for lane, base in enumerate((FPR, PS1)):
            use_c = _f32_ge_zero(state[base + ins.a])
            state[base + ins.d] = state[base + (ins.c if use_c else ins.b)]
    elif n.startswith("ps_merge"):
        first, second = int(n[-2]), int(n[-1])
        value0 = state[(FPR if first == 0 else PS1) + ins.a]
        value1 = state[(FPR if second == 0 else PS1) + ins.b]
        state[FPR + ins.d] = value0
        state[PS1 + ins.d] = value1
    else:
        raise ValueError(f"reference has no state model for {n}")
    if ins.spec.floating:
        _fp_record(state, ins)


def _model(vector, initial):
    state = initial[:]
    stopped = False
    for ins in vector.instructions:
        if ins.spec.floating and not (state[MSR] & MSR_FP):
            _raise_fp_unavailable(state, ins.address)
            stopped = True
            break
        _model_one(state, ins)
    if not stopped:
        state[PC] = state[LR] & 0xFFFFFFFC
    return state


def _random_state(rng):
    state = [0] * STATE_SIZE
    for reg in range(32): state[reg] = rng.getrandbits(32)
    state[CR] = rng.getrandbits(32)
    state[XER] = rng.getrandbits(32)
    state[FPSCR] = rng.getrandbits(32)
    state[MSR] = rng.getrandbits(32)
    for i in range(16): state[SR + i] = rng.getrandbits(32)
    for i in range(8): state[GQR + i] = rng.getrandbits(32)
    state[HID2] = rng.getrandbits(32)
    state[LR] = rng.getrandbits(32)
    state[CTR] = rng.getrandbits(32)
    state[SRR0] = rng.getrandbits(32)
    state[SRR1] = rng.getrandbits(32)
    for i in range(64):
        state[FPR + i] = rng.getrandbits(64)
    state[EXCEPTION] = rng.getrandbits(32)
    state[PROGRAM_EXCEPTION] = rng.getrandbits(32)
    return state


RAW_F64 = (
    0x0000000000000000, 0x8000000000000000,
    0x3FF0000000000000, 0xBFF0000000000000,
    0x7FF8000000001234, 0xFFF8000000005678,
    0x7FF0000000000001, 0xFFF0000000004321,
    0x7FF0000000000000, 0xFFF0000000000000,
    0x0000000000000001, 0x8000000000000001,
)
RAW_F32 = (0, 0x80000000, 0x3F800000, 0xBF800000, 0x00000001, 0x80000001,
           0x40000000, 0xC0000000)


def _case_count(vector, configured):
    if vector.name in ("mtcrf", "mtfsf", "mtfsfi", "mcrfs"):
        return max(3, configured // 4)
    if vector.name == "mcrxr":
        return 16
    if vector.name in ("mfsrin", "mtsrin"):
        return 16
    return configured


def _inputs_for(vector, rng, configured):
    ins = vector.instructions[0]
    for case in range(_case_count(vector, configured)):
        state = _random_state(rng)
        if any(op.spec.floating for op in vector.instructions):
            state[MSR] |= MSR_FP
        if vector.name.startswith("cr_logic"):
            d, a, b = ins.d, ins.a, ins.b
            for bit, value in ((a, case & 1), (b, (case >> 1) & 1), (d, (case >> 2) & 1)):
                mask = 1 << (31 - bit)
                state[CR] = (state[CR] & ~mask) | (value * mask)
        elif vector.name == "mtcrf":
            state[ins.d] = (0, MASK32, 0xA55A3CC3, rng.getrandbits(32))[case % 4]
        elif vector.name in ("mfsrin", "mtsrin"):
            state[ins.b] = ((case & 15) << 28) | (rng.getrandbits(28))
        elif vector.name == "mcrf":
            shift = 28 - 4 * ins.crs
            state[CR] = (state[CR] & ~(15 << shift)) | ((case & 15) << shift)
        elif vector.name == "mcrxr":
            state[XER] = ((state[XER] & 0x0FFFFFFF) | (case << 28)) & MASK32
        elif vector.name.startswith("scalar_fp"):
            state[FPR + ins.b] = RAW_F64[case % len(RAW_F64)]
            state[FPR + ins.d] = RAW_F64[(case + 3) % len(RAW_F64)]
        elif vector.name == "fsel":
            selectors = (0, 1 << 63, 0x3FF0000000000000, 0xBFF0000000000000,
                         0x7FF8000000001234, 0x7FF0000000000001)
            state[FPR + ins.a] = selectors[case % len(selectors)]
            state[FPR + ins.b] = RAW_F64[(case + 4) % len(RAW_F64)]
            state[FPR + ins.c] = RAW_F64[(case + 7) % len(RAW_F64)]
        elif vector.name.startswith("paired"):
            for reg in {ins.a, ins.b, ins.c, ins.d}:
                if reg < 32:
                    state[FPR + reg] = _float32_as_f64_bits(RAW_F32[(case + reg) % len(RAW_F32)])
                    state[PS1 + reg] = _float32_as_f64_bits(RAW_F32[(case + reg + 3) % len(RAW_F32)])
            if ins.name == "ps_sel":
                selectors = (0, 1 << 63, 0x3FF0000000000000, 0xBFF0000000000000,
                             0x7FF8000000000001, 0x8000000000000001)
                state[FPR + ins.a] = selectors[case % len(selectors)]
                state[PS1 + ins.a] = selectors[(case + 2) % len(selectors)]
        elif vector.name == "mtfsb":
            state[FPSCR] = (rng.getrandbits(32) & ~((1 << (31 - ins.d)) if ins.d not in (1, 2) else 0))
            if case & 1: state[FPSCR] |= FPSCR_VX | FPSCR_FEX
        elif vector.name == "mtfsfi":
            state[FPSCR] = rng.getrandbits(32)
        elif vector.name == "mtfsf":
            state[FPSCR] = rng.getrandbits(32)
            state[FPR + ins.b] = ((rng.getrandbits(32) << 32) |
                                  (0xA5C33C5A if case & 1 else rng.getrandbits(32)))
        elif vector.name == "mcrfs":
            state[FPSCR] = rng.getrandbits(32)
        elif vector.name == "mtmsr_fp_sequence":
            state[MSR] |= MSR_FP
            state[ins.d] = 0 if case & 1 else MSR_FP
            state[EXCEPTION] = NIMBUS_PPC_EXC_FP_UNAVAILABLE if case & 2 else 0
        yield state


def _generate_vectors(out, seed, candidate_pass=None, effects=None):
    vectors=[];ranges=[];next_address=0x80010000

    def add(name, words):
        nonlocal next_address
        start=next_address
        instructions=tuple(decode(word,start+4*i) for i,word in enumerate(words))
        function_words=tuple(words)+(0x4E800020,)
        end=start+4*len(function_words)
        function_range=FunctionRange(start,end)
        image=Image((Section(0,start,struct.pack('>'+str(len(function_words))+'I',*function_words),True),),start)
        function=build(image,function_range)
        if candidate_pass:
            verify(function,effects)
            function=apply_candidate(candidate_pass,function,effects)
        text,_=emit(function,f'state-golden-{seed}')
        (out/'funcs'/(function_range.symbol+'.c')).write_text(text,encoding='utf-8')
        vectors.append(Vector(start,name,instructions,function_words));ranges.append(function_range)
        next_address=end+4

    # Every CR bit position, logical operation and source/destination alias shape.
    alias_shapes=((0,0,0),(0,0,1),(0,1,0),(0,1,1),(0,31,31),(0,31,0),(0,0,31),(0,31,1))
    logic_names=('crand','crandc','creqv','crnand','crnor','cror','crorc','crxor')
    for name in logic_names:
        for bit in range(32):
            for _,left_delta,right_delta in alias_shapes:
                add('cr_logic_'+name,(_cr_logic_word(name,bit,(bit+left_delta)&31,
                                                     (bit+right_delta)&31),))

    for crm in range(256):
        add('mtcrf',((31<<26)|(7<<21)|(crm<<12)|(144<<1),))
    for destination in range(8):
        for source in range(8):
            add('mcrf',((19<<26)|(destination<<23)|(source<<18),))
        add('mcrxr',((31<<26)|(destination<<23)|(512<<1),))
    for reg in (0,1,7,15,31):
        add('mfcr',(_word('mfcr',d=reg),))

    for name in ('mfmsr','mtmsr'):
        for reg in (0,1,7,31): add(name,(_word(name,d=reg),))
    inline_sprs=(1,8,9,26,27,282,*range(912,920),920)
    for spr in inline_sprs:
        for name in ('mfspr','mtspr'):
            for reg in (0,1,7,31):add(name,(_spr_word(name,reg,spr),))
    for selector in range(16):
        for name in ('mfsr','mtsr'):
            add(name,(_mfsr_word(name,3,selector),))
    for name in ('mfsrin','mtsrin'):
        add(name,(_mfsr_word(name,3,4),))

    for name in ('mtfsb0','mtfsb1'):
        for bit in range(32):
            for rc in (0,1):add('mtfsb',(_word(name,d=bit,rc=rc),))
    for destination in range(8):
        for source in range(8):
            add('mcrfs',((63<<26)|(destination<<23)|(source<<18)|(64<<1),))
        for immediate in range(16):
            for rc in (0,1):
                word=(63<<26)|(destination<<23)|(immediate<<12)|(134<<1)|rc
                add('mtfsfi',(word,))
    for fm in range(256):
        for rc in (0,1):
            word=(63<<26)|(fm<<17)|(3<<11)|(711<<1)|rc
            add('mtfsf',(word,))
    for reg in (0,1,15,31):
        for rc in (0,1):add('mffs',(_word('mffs',d=reg,rc=rc),))

    for name in ('fmr','fneg','fabs','fnabs'):
        for destination,source in ((0,0),(1,0),(0,1),(31,31),(31,0),(0,31)):
            for rc in (0,1):
                add('scalar_fp_'+name,(_word(name,d=destination,b=source,rc=rc),))
    for destination,source_a,source_b,source_c in (
        (0,0,1,2),(1,0,0,1),(0,1,0,0),(31,31,0,1),(1,2,1,0)):
        for rc in (0,1):
            add('fsel',(_word('fsel',d=destination,a=source_a,b=source_b,c=source_c,rc=rc),))

    for name in ('ps_mr','ps_neg','ps_abs','ps_nabs'):
        for destination,source in ((0,0),(1,0),(0,1),(31,31),(31,0),(0,31)):
            for rc in (0,1):
                add('paired_'+name,(_word(name,d=destination,b=source,rc=rc),))
    for name in ('ps_merge00','ps_merge01','ps_merge10','ps_merge11'):
        for destination,left,right in ((0,0,1),(1,0,1),(0,1,0),(31,31,31),(0,0,0)):
            for rc in (0,1):
                add('paired_'+name,(_word(name,d=destination,a=left,b=right,rc=rc),))
    for destination,left,right,select in ((0,0,1,2),(1,0,1,2),(0,1,0,1),(31,31,0,1)):
        for rc in (0,1):
            add('paired_ps_sel',(_word('ps_sel',d=destination,a=left,b=right,c=select,rc=rc),))

    # FPU unavailable vectors verify the exact faulting instruction address and
    # mtmsr's direct state write without interrupt reevaluation.
    add('mtmsr_fp_sequence',(_word('mtmsr',d=4),_word('fmr',d=3,b=2)))

    return vectors,ranges


def _reference(vector, state):
    result=state[:]
    for ins in vector.instructions:
        if ins.spec.floating and not (result[MSR]&MSR_FP):
            _raise_fp_unavailable(result,ins.address)
            return result
        _model_one(result,ins)
    result[PC]=result[LR]&0xFFFFFFFC
    return result


def _oracle_c(vectors):
    source = r'''#include "generated.h"
#include <assert.h>
unsigned char sagas_gp_buf[NIMBUS_GP_CAP+8]; unsigned sagas_gp_n;
int sagas_gp_direct; unsigned char *sagas_vmem; char sagas_fm_dep; int sagas_fp_fast;
'''
    source += ''.join(f'#include "funcs/func_{v.start:08X}.c"\n' for v in vectors)
    source += r'''
static NimbusFunction functions[] = {
'''
    return source


def _write_harness(out, vectors):
    source=_oracle_c(vectors)+','.join(f'func_{v.start:08X}' for v in vectors)+r'''
};
static const u32 starts[] = {
'''+','.join(f'0x{v.start:08X}u' for v in vectors)+r'''\
};
void nimbus_state_vector(u32 index, u64 *state) {
    NimbusCPU cpu={0};
    for (u32 i=0;i<32;++i) cpu.gpr[i]=(u32)state[i];
    cpu.cr=(u32)state[32]; cpu.xer=(u32)state[33]; cpu.fpscr=(u32)state[34]; cpu.msr=(u32)state[35];
    for (u32 i=0;i<16;++i) cpu.sr[i]=(u32)state[36+i];
    for (u32 i=0;i<8;++i) cpu.gqr[i]=(u32)state[52+i];
    cpu.hid2=(u32)state[60];cpu.lr=(u32)state[61];cpu.ctr=(u32)state[62];cpu.ear=(u32)state[63];
    cpu.srr0=(u32)state[64];cpu.srr1=(u32)state[65];
    for (u32 i=0;i<32;++i) memcpy(&cpu.fpr[i],&state[66+i],8);
    for (u32 i=0;i<32;++i) memcpy(&cpu.ps1[i],&state[98+i],8);
    cpu.exception=(u32)state[131];cpu.program_exception=(u32)state[132];
    cpu.pc=starts[index];cpu.downcount=100000;
    functions[index](&cpu);
    for (u32 i=0;i<32;++i) state[i]=cpu.gpr[i];
    state[32]=cpu.cr;state[33]=cpu.xer;state[34]=cpu.fpscr;state[35]=cpu.msr;
    for (u32 i=0;i<16;++i) state[36+i]=cpu.sr[i];
    for (u32 i=0;i<8;++i) state[52+i]=cpu.gqr[i];
    state[60]=cpu.hid2;state[61]=cpu.lr;state[62]=cpu.ctr;state[63]=cpu.ear;
    state[64]=cpu.srr0;state[65]=cpu.srr1;
    for (u32 i=0;i<32;++i) memcpy(&state[66+i],&cpu.fpr[i],8);
    for (u32 i=0;i<32;++i) memcpy(&state[98+i],&cpu.ps1[i],8);
    state[130]=cpu.pc;state[131]=cpu.exception;state[132]=cpu.program_exception;
}
'''
    (out/'state.c').write_text(source,encoding='utf-8')


def _compare(library, vectors, cases, seed):
    run=library.nimbus_state_vector
    run.argtypes=[ctypes.c_uint32,ctypes.POINTER(ctypes.c_uint64)];run.restype=None
    rng=random.Random(seed);checks=0
    for index,vector in enumerate(vectors):
        for case_index,initial in enumerate(_inputs_for(vector,rng,cases)):
            want=_reference(vector,initial)
            state=(ctypes.c_uint64*STATE_SIZE)(*initial)
            run(index,state)
            actual=list(state)
            if actual!=want:
                different=[i for i,(x,y) in enumerate(zip(actual,want)) if x!=y]
                raise AssertionError({"function":vector.name,"start":f"0x{vector.start:08X}",
                                      "words":[f"0x{x:08X}" for x in vector.words],
                                      "checks":checks,"case":case_index,
                                      "different_state_indexes":different,
                                      "actual":[actual[i] for i in different],
                                      "expected":[want[i] for i in different]})
            checks+=1
    return checks


def _source_identity():
    root = Path(__file__).resolve().parents[1]
    runtime = SOURCE_ROOT / 'runtime/nimbus-cpu-r2'
    paths = {
        'oracle': Path(__file__).resolve(),
        'decode': root / 'frontend/decode.py',
        'ir_build': root / 'ir/build.py',
        'c_printer': root / 'backend/cprint.py',
        'header_emitter': root / 'backend/header.py',
        'runtime_cpu_header': runtime / 'include/nimbus_cpu.h',
        'runtime_cpu_source': runtime / 'src/nimbus_cpu.c',
    }
    return {
        name: {
            'path': str(path),
            'sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
        }
        for name, path in paths.items()
    }


def _write_evidence(out, report):
    path = out / 'state-evidence.json'
    path.write_text(json.dumps(report, sort_keys=True, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(report, sort_keys=True), flush=True)


def main(argv=None):
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out',required=True)
    parser.add_argument('--cases',type=int,default=12)
    parser.add_argument('--seed',type=lambda text: int(text, 0),default=0x750C0DE)
    parser.add_argument('--candidate-pass',choices=CANDIDATE_NAMES)
    args=parser.parse_args(argv)
    if args.cases<1:parser.error('--cases must be positive')
    out=Path(args.out).resolve()
    vectors=[];checks=0
    try:
        (out/'funcs').mkdir(parents=True,exist_ok=True)
        effects=runtime_table() if args.candidate_pass else None
        vectors,ranges=_generate_vectors(out,args.seed,args.candidate_pass,effects)
        (out/'generated.h').write_text(header(ranges,ranges[0].start,f'state-golden-{args.seed:08X}'),
                                       encoding='utf-8')
        _write_harness(out,vectors)
        runtime=SOURCE_ROOT/'runtime/nimbus-cpu-r2'
        library_path=out/'state.so'
        subprocess.run(['clang-20','-std=c11','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared',
                        '-DNIMBUS_NO_FASTMEM','-ffp-contract=off','-fno-fast-math','-fno-strict-aliasing','-DNIMBUS_NO_LEGACY_NAMES',
                        '-I'+str(runtime/'include'),str(out/'state.c'),str(runtime/'src/nimbus_cpu.c'),
                        '-o',str(library_path),'-lm'],check=True)
        library=ctypes.CDLL(str(library_path))
        checks=_compare(library,vectors,args.cases,args.seed)
    except Exception as exc:
        detail=exc.args[0] if isinstance(exc,AssertionError) and exc.args else str(exc)
        if isinstance(detail,dict):
            checks=detail.get('checks',checks)
        report={
            'status':'failed','seed':args.seed,'vectors':len(vectors),'checks':checks,
            'failure':detail,'source_identity':_source_identity(),
        }
        if args.candidate_pass:report['candidate_pass']=args.candidate_pass
        _write_evidence(out,report)
        raise SystemExit(1) from None
    report={
        'status':'ok','seed':args.seed,'vectors':len(vectors),'checks':checks,
        'source_identity':_source_identity(),
    }
    if args.candidate_pass:report['candidate_pass']=args.candidate_pass
    _write_evidence(out,report)


if __name__=='__main__':main()
