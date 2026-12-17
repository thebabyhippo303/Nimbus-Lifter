# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Remaining P9 finite scalar/ordered-compare paths, default-off.

No FPCC liveness elimination: all architectural writes remain observable.
Exact mode and rejected values retain the original runtime operation. Finite
single results use the runtime's existing status/rounding tail, including NI,
RN, FI/FR/XX and FPRF. Double subtraction preserves FI/FR and PS1. All operand
classification is bitwise, so rejected NaNs reach the original op unmodified.
"""
from dataclasses import replace
from ..ir.effects import runtime_table
from ..ir.ops import Expr, Node, Type, Value, const, expr
from ..ir.verify import verify
from .promote import _walk

OPERATIONS = frozenset(('nimbus_ppc_fdivs', 'nimbus_ppc_frsp', 'nimbus_ppc_fsub', 'nimbus_ppc_fcmp'))
F64, U64, BOOL = Type.F64, Type.U64, Type.BOOL


def _bits(value): return expr('helper', 'nimbus_f64_bits', value, type=U64)
def _exponent(value): return expr('&', _bits(value), const(0x7ff0000000000000, U64), type=U64)
def _finite(value): return expr('!=', _exponent(value), const(0x7ff0000000000000, U64), type=BOOL)
def _both(a, b): return expr('&&', a, b, type=BOOL)
def _not_nan(value):
    return expr('||', _finite(value), expr('==', expr('&', _bits(value), const(0xfffffffffffff, U64), type=U64), const(0, U64), type=BOOL), type=BOOL)


def fpinline(function, effects=None):
    effects = runtime_table() if effects is None else effects
    verify(function, effects)
    if function.promoted_slots or function.dc_local:
        raise ValueError('fpinline value lowering must precede state/downcount promotion')
    rows = []
    for row in function.instructions:
        items = list(_walk(row.nodes))
        numbers = [item.number for item in items if isinstance(item, Value)]
        numbers += [item.result.number for item in items if isinstance(item, Node) and item.result is not None]
        counter = max(numbers, default=-1) + 1
        def let(value, body):
            nonlocal counter
            result = Value(counter, value.type); counter += 1
            body.append(Node('let', (value,), result, producer='fpinline'))
            return result
        def write(slot, value): return Node('write', (slot, value), producer='fpinline')
        def guarded(condition, body, original):
            return Node('if', (condition, tuple(body), (original,)), producer='fpinline')
        def register(arg, limit=32):
            return isinstance(arg, Expr) and arg.op == 'constant' and 0 <= arg.args[0] < limit
        def lower(nodes):
            output = []
            for node in nodes:
                if node.op == 'if':
                    output.append(replace(node, args=(node.args[0], tuple(lower(node.args[1])), tuple(lower(node.args[2])))))
                    continue
                if node.op != 'call' or node.args[0] not in OPERATIONS or node.result is not None:
                    output.append(node); continue
                name, args = node.args
                body = []
                if name == 'nimbus_ppc_fcmp':
                    if len(args) != 4 or not register(args[0], 8):
                        output.append(node); continue
                    field, left, right, ordered = args
                    if any(not isinstance(v, (Value, Expr)) or v.type != F64 for v in (left, right)):
                        output.append(node); continue
                    left = let(expr('helper', 'nimbus_recomp_fp_operand', left, type=F64), body)
                    right = let(expr('helper', 'nimbus_recomp_fp_operand', right, type=F64), body)
                    accepted = []
                    relation = let(expr('select', expr('<', left, right, type=BOOL), const(8),
                                        expr('select', expr('>', left, right, type=BOOL), const(4), const(2))), accepted)
                    accepted += [write(f'cr:{field.args[0]}', relation),
                                 write('fpscr', expr('|', expr('&', expr('state', 'fpscr'), const(0xffff0fff)), expr('<<', relation, const(12))))]
                    body.append(guarded(_both(_not_nan(left), _not_nan(right)), accepted, node))
                else:
                    count = 2 if name == 'nimbus_ppc_frsp' else 3
                    if len(args) != count or not all(register(arg) for arg in args):
                        output.append(node); continue
                    destination = args[0].args[0]
                    operands = [let(expr('helper', 'nimbus_recomp_fp_operand',
                                         expr('state', f'fpr[{arg.args[0]}]', type=F64), type=F64), body) for arg in args[1:]]
                    finite_inputs = _finite(operands[0])
                    if count == 3: finite_inputs = _both(finite_inputs, _finite(operands[1]))
                    compute = []
                    value = operands[0] if count == 2 else let(expr('/' if name.endswith('fdivs') else '-', *operands, type=F64), compute)
                    accepted = []
                    if name != 'nimbus_ppc_fsub':
                        accepted.append(Node('call', ('nimbus_ppc_single_result_', (args[0], value)), producer='fpinline'))
                        condition = _finite(value)
                    else:
                        normal_or_zero = expr('||', expr('!=', _exponent(value), const(0, U64), type=BOOL),
                                              expr('==', expr('&', _bits(value), const(0xfffffffffffff, U64), type=U64), const(0, U64), type=BOOL), type=BOOL)
                        ni_off = expr('==', expr('&', expr('state', 'fpscr'), const(4)), const(0), type=BOOL)
                        condition = _both(_finite(value), expr('||', normal_or_zero, ni_off, type=BOOL))
                        accepted += [write(f'fpr[{destination}]', value),
                                     write('fpscr', expr('helper', 'nimbus_fpscr_with_fprf', expr('state', 'fpscr'),
                                                         expr('helper', 'nimbus_ppc_classify_f64_', value)))]
                    compute.append(guarded(condition, accepted, node))
                    body.append(guarded(finite_inputs, compute, node))
                output.append(guarded(expr('helper', 'nimbus_recomp_fast_fp', type=BOOL), body, node))
            return output
        rows.append(replace(row, nodes=lower(row.nodes)))
    result = replace(function, instructions=rows)
    verify(result, effects)
    return result
