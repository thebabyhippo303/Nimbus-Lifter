# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""PSMTXInvXpose: owned IR plus the runtime's value-based paired helpers.

GQR0 float transfers lower to modeled scalar memory operations under the
unchanged HID2/GQR guard. Paired arithmetic uses nimbus_fp_inline.h, the same
value rules the runtime owns; scalar estimate/compare status calls remain.
"""
from dataclasses import replace

from recomp.ir.effects import runtime_table
from recomp.ir.ops import Expr, Node, Type, Value, MemoryAccess, const, expr
from recomp.ir.verify import verify
from recomp.passes.promote import _walk
from .gen_br import generate as transaction_generate

VERSION = 1
HELPERS = r'''
#ifndef NIMBUS_HAND_PSMTX_VALUES_V1
#define NIMBUS_HAND_PSMTX_VALUES_V1
static inline bool nimbus_hand_psmtx_mode(const NimbusCPU *cpu) {
    const u32 required = NIMBUS_PPC_HID2_PSE | NIMBUS_PPC_HID2_LSQE;
    return (cpu->hid2 & required) == required && cpu->gqr[0] == 0;
}
#define NH_PS_BINARY(name) \
static inline __attribute__((unused)) u32 nimbus_hand_ps_##name(f64 a0,f64 a1,f64 b0,f64 b1,f64 *d0,f64 *d1) { \
    u32 cls; nimbus_fp_ps_##name(a0,a1,b0,b1,d0,d1,&cls); return cls; \
}
NH_PS_BINARY(add)
NH_PS_BINARY(sub)
NH_PS_BINARY(mul)
#undef NH_PS_BINARY
static inline __attribute__((unused)) u32 nimbus_hand_ps_muls0(f64 a0,f64 a1,f64 c0,f64 *d0,f64 *d1) {
    u32 cls; nimbus_fp_ps_muls0(a0,a1,c0,d0,d1,&cls); return cls;
}
static inline __attribute__((unused)) u32 nimbus_hand_ps_madd(u32 fpscr,f64 a0,f64 a1,f64 c0,f64 c1,f64 b0,f64 b1,
                                                           bool subtract,bool negative,f64 *d0,f64 *d1) {
    u32 cls; nimbus_fp_ps_madd(fpscr,a0,a1,c0,c1,b0,b1,subtract,negative,d0,d1,&cls); return cls;
}
#endif
'''


def lower_pairs(function, effects):
    instructions = []
    for row in function.instructions:
        items = list(_walk(row.nodes))
        numbers = [item.number for item in items if isinstance(item, Value)]
        numbers += [item.result.number for item in items if isinstance(item, Node) and item.result is not None]
        counter = max(numbers, default=-1) + 1
        def local(output, value=None, type=Type.F64):
            nonlocal counter
            result = Value(counter, value.type if value is not None else type); counter += 1
            output.append(Node('let' if value is not None else 'allocate', (value,) if value is not None else (),
                               result, producer='hand-psmtx'))
            return result
        def fp(register, lane=0):
            return expr('state', f'{"ps1" if lane else "fpr"}[{register}]', type=Type.F64)
        def index(argument):
            if not isinstance(argument, Expr) or argument.op != 'constant' or not 0 <= argument.args[0] < 32:
                raise ValueError('paired helper register must be a decoded constant')
            return argument.args[0]
        def lower(nodes):
            nonlocal counter
            output = []
            for node in nodes:
                if node.op == 'if':
                    output.append(replace(node, args=(node.args[0], tuple(lower(node.args[1])), tuple(lower(node.args[2])))))
                    continue
                if node.op != 'call' or node.result is not None:
                    output.append(node); continue
                name, args = node.args
                if name in ('nimbus_ppc_psq_load_inline', 'nimbus_ppc_psq_store_inline'):
                    if len(args) != 6 or args[3] != const(0) or args[4] != const(False):
                        raise ValueError('PSMTX transfer requires non-indexed GQR0 float form')
                    register = index(args[0]); address = args[1]; single = index(args[2])
                    if single not in (0, 1): raise ValueError('invalid PSQ W bit')
                    if name.endswith('load_inline'):
                        lanes = []
                        for lane in range(1 if single else 2):
                            result = Value(counter, Type.U32); counter += 1
                            ea = address if lane == 0 else expr('+', address, const(4))
                            output.append(Node('call', ('nimbus_mem_read32', (ea,)), result,
                                               MemoryAccess(32, 'read'), 'hand-psmtx'))
                            lanes.append(local(output, expr('helper', 'nimbus_psq_f32', result, type=Type.F64)))
                        output += [Node('write', (f'fpr[{register}]', lanes[0]), producer='hand-psmtx'),
                                   Node('write', (f'ps1[{register}]', const(1.0, Type.F64) if single else lanes[1]), producer='hand-psmtx')]
                    else:
                        for lane in range(1 if single else 2):
                            ea = address if lane == 0 else expr('+', address, const(4))
                            bits = expr('helper', 'nimbus_psq_store_f32', fp(register, lane))
                            output.append(Node('call', ('nimbus_mem_write32', (ea, bits)),
                                               memory=MemoryAccess(32, 'write'), producer='hand-psmtx'))
                    continue
                binary = {'nimbus_ppc_ps_add_op': 'add', 'nimbus_ppc_ps_sub_op': 'sub', 'nimbus_ppc_ps_mul_op': 'mul'}
                if name not in (*binary, 'nimbus_ppc_ps_muls0', 'nimbus_ppc_ps_madd_op'):
                    output.append(node); continue
                d, a, c = (index(value) for value in args[:3])
                d0, d1 = local(output), local(output)
                pointers = (expr('address', d0), expr('address', d1))
                if name in binary:
                    call = expr('helper', 'nimbus_hand_ps_' + binary[name], fp(a), fp(a, 1), fp(c), fp(c, 1), *pointers)
                elif name == 'nimbus_ppc_ps_muls0':
                    call = expr('helper', 'nimbus_hand_ps_muls0', fp(a), fp(a, 1), fp(c), *pointers)
                else:
                    b = index(args[3])
                    call = expr('helper', 'nimbus_hand_ps_madd', expr('state', 'fpscr'), fp(a), fp(a, 1), fp(c), fp(c, 1),
                                fp(b), fp(b, 1), args[4], args[5], *pointers)
                cls = local(output, call)
                output += [Node('write', (f'fpr[{d}]', d0), producer='hand-psmtx'),
                           Node('write', (f'ps1[{d}]', d1), producer='hand-psmtx'),
                           Node('write', ('fpscr', expr('helper', 'nimbus_fp_set_fprf', expr('state', 'fpscr'), cls)), producer='hand-psmtx')]
            return output
        instructions.append(replace(row, nodes=lower(row.nodes)))
    result = replace(function, instructions=instructions)
    verify(result, effects)
    return result


def generate(function, option_hash, effects=None, *, version=1):
    if version != VERSION or function.range.start != 0x802D0320:
        raise ValueError('psmtx generator is bound to PSMTXInvXpose version1')
    effects = runtime_table() if effects is None else effects
    for row in function.instructions:
        for node in _walk(row.nodes):
            if isinstance(node, Node) and node.op in ('write', 'array_write') and (
                    node.args[0] == 'hid2' or str(node.args[0]).startswith('gqr')):
                raise ValueError('PSMTX requires invariant HID2/GQR controls')
    return transaction_generate(lower_pairs(function, effects), option_hash, effects, version=2,
                                entry_guard='nimbus_hand_psmtx_mode', prefix_source=HELPERS)
