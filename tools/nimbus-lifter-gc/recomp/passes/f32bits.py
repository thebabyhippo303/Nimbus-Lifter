# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""P9 exact load/store conversion selection, expressed as typed value IR.

Normal single loads and signed zero are assembled as double bit fields; all
other encodings retain the runtime conversion. Stores use one exponent-window
test for the subnormal-single case. These are bit moves, never host rounding.
No guest state, memory operation, FP check, or runtime effect is removed.
"""
from dataclasses import replace

from ..ir.effects import runtime_table
from ..ir.ops import Expr, Node, Type, const, expr
from ..ir.verify import verify

U32, U64, F64, BOOL = Type.U32, Type.U64, Type.F64, Type.BOOL


def cast(value, type):
    return expr('cast', value, type=type)


def load_bits(bits):
    magnitude = expr('&', bits, const(0x7FFFFFFF))
    exponent = expr('>>', magnitude, const(23))
    normal = expr('<', expr('-', exponent, const(1)), const(254), type=BOOL)
    zero = expr('==', magnitude, const(0), type=BOOL)
    sign = expr('<<', cast(expr('&', bits, const(0x80000000)), U64), const(32), type=U64)
    widened = expr('+', expr('<<', cast(magnitude, U64), const(29), type=U64),
                   const(896 << 52, U64), type=U64)
    payload = expr('select', zero, const(0, U64), widened, type=U64)
    fast = expr('helper', 'nimbus_f64_from_bits', expr('|', sign, payload, type=U64), type=F64)
    fallback = expr('helper', 'nimbus_f64_from_f32_bits', bits, type=F64)
    return expr('select', expr('||', normal, zero, type=BOOL), fast, fallback, type=F64)


def store_bits(value):
    bits = expr('helper', 'nimbus_f64_bits', value, type=U64)
    upper = cast(expr('>>', bits, const(32), type=U64), U32)
    exponent = expr('&', cast(expr('>>', bits, const(52), type=U64), U32), const(2047))
    subnormal = expr('<=', expr('-', exponent, const(874)), const(22), type=BOOL)
    significand = expr('|', const(0x80000000),
                       expr('&', cast(expr('>>', bits, const(21), type=U64), U32), const(0x7FFFFFFF)))
    shifted = expr('>>', significand, expr('-', const(905), exponent))
    narrow = expr('|', expr('&', upper, const(0x80000000)), shifted)
    direct = expr('|', expr('&', upper, const(0xC0000000)),
                  expr('&', cast(expr('>>', bits, const(29), type=U64), U32), const(0x3FFFFFFF)))
    return expr('select', subnormal, narrow, direct)


def rewrite_expression(value):
    if not isinstance(value, Expr):
        return value
    value = replace(value, args=tuple(rewrite_expression(arg) for arg in value.args))
    if value.op == 'helper' and value.args[0] == 'nimbus_f64_from_f32_bits':
        return load_bits(value.args[1])
    if value.op == 'helper' and value.args[0] == 'nimbus_f32_bits_from_f64':
        return store_bits(value.args[1])
    return value


def f32bits(function, effects=None):
    effects = runtime_table() if effects is None else effects
    verify(function, effects)
    def lower(value):
        if isinstance(value, Expr):
            return rewrite_expression(value)
        if isinstance(value, Node):
            arguments = tuple(lower(arg) for arg in value.args)
            return replace(value, args=arguments,
                           producer='f32bits' if arguments != value.args else value.producer)
        if isinstance(value, (tuple, list)):
            return tuple(lower(arg) for arg in value)
        return value
    result = replace(function, instructions=[replace(row, nodes=list(lower(row.nodes)))
                                              for row in function.instructions])
    verify(result, effects)
    return result
