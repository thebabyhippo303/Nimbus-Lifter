# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""P9 value-based single arithmetic, guarded by the existing FP-mode ABI.

Finite play-mode add/subtract and non-denormal-multiplier multiply use the
runtime's own rounding/value helpers. Exact mode and rejected cases retain the
original call. Operands pass through a portable volatile value barrier so C
constant folding cannot assume round-to-nearest for signed-zero arithmetic.
Run before state promotion, which can then cache the explicit lane writes.
"""
from dataclasses import replace

from ..ir.effects import runtime_table
from ..ir.ops import Expr, Node, Type, Value, const, expr
from ..ir.verify import verify
from .promote import _walk

OPERATIONS = {'nimbus_ppc_fadds': '+', 'nimbus_ppc_fsubs': '-', 'nimbus_ppc_fmuls': '*'}


def fpfast(function, effects=None):
    effects = runtime_table() if effects is None else effects
    verify(function, effects)
    if function.promoted_slots or function.dc_local:
        raise ValueError('fpfast value lowering must precede state/downcount promotion')
    instructions = []
    for row in function.instructions:
        items = list(_walk(row.nodes))
        numbers = [item.number for item in items if isinstance(item, Value)]
        numbers += [item.result.number for item in items if isinstance(item, Node) and item.result is not None]
        counter = max(numbers, default=-1) + 1
        def let(value, output):
            nonlocal counter
            result = Value(counter, value.type); counter += 1
            output.append(Node('let', (value,), result, producer='fpfast'))
            return result
        def lower(nodes):
            output = []
            for node in nodes:
                if node.op == 'if':
                    args = (node.args[0], tuple(lower(node.args[1])), tuple(lower(node.args[2])))
                    output.append(replace(node, args=args, producer='fpfast' if args != node.args else node.producer))
                    continue
                if node.op != 'call' or node.args[0] not in OPERATIONS or node.result is not None:
                    output.append(node); continue
                name, arguments = node.args
                if (len(arguments) != 3 or any(not isinstance(arg, Expr) or arg.op != 'constant' or
                                               not 0 <= arg.args[0] < 32 for arg in arguments)):
                    output.append(node); continue
                d, a, b = (arg.args[0] for arg in arguments)
                body = []
                left = let(expr('helper', 'nimbus_recomp_fp_operand',
                                expr('state', f'fpr[{a}]', type=Type.F64), type=Type.F64), body)
                right = let(expr('helper', 'nimbus_recomp_fp_operand',
                                 expr('state', f'fpr[{b}]', type=Type.F64), type=Type.F64), body)
                arithmetic = []
                multiplier_ok = None
                if name == 'nimbus_ppc_fmuls':
                    bits = let(expr('helper', 'nimbus_f64_bits', right, type=Type.U64), body)
                    exponent = expr('&', bits, const(0x7FF0000000000000, Type.U64), type=Type.U64)
                    fraction = expr('&', bits, const(0x000FFFFFFFFFFFFF, Type.U64), type=Type.U64)
                    multiplier_ok = expr('||', expr('!=', exponent, const(0, Type.U64), type=Type.BOOL),
                                         expr('==', fraction, const(0, Type.U64), type=Type.BOOL), type=Type.BOOL)
                    right = expr('helper', 'nimbus_multiplier25', bits, type=Type.F64)
                value = let(expr(OPERATIONS[name], left, right, type=Type.F64), arithmetic)
                finite = expr('!=', expr('&', expr('helper', 'nimbus_f64_bits', value, type=Type.U64),
                                        const(0x7FF0000000000000, Type.U64), type=Type.U64),
                              const(0x7FF0000000000000, Type.U64), type=Type.BOOL)
                accepted = []
                rounded = let(expr('cast', expr('helper', 'nimbus_round_single', expr('state', 'fpscr'),
                                                value, type=Type.F32), type=Type.F64), accepted)
                accepted += [Node('write', (f'fpr[{d}]', rounded), producer='fpfast'),
                             Node('write', (f'ps1[{d}]', rounded), producer='fpfast')]
                arithmetic.append(Node('if', (finite, tuple(accepted), (node,)), producer='fpfast'))
                if multiplier_ok is not None:
                    body.append(Node('if', (multiplier_ok, tuple(arithmetic), (node,)), producer='fpfast'))
                else:
                    body.extend(arithmetic)
                output.append(Node('if', (expr('helper', 'nimbus_recomp_fast_fp', type=Type.BOOL),
                                          tuple(body), (node,)), producer='fpfast'))
            return output
        instructions.append(replace(row, nodes=lower(row.nodes)))
    result = replace(function, instructions=instructions)
    verify(result, effects)
    return result
