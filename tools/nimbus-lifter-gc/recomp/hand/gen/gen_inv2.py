# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Portable Matrix__Invert specialization over the owned typed IR.

Play-mode, NI, nearest-rounding arithmetic becomes value operations before
register promotion. Finite binary32 operands permit a value-only single FMA;
ties and range-boundary cases retain the original runtime call. Division and
comparison retain their status effects. The transaction preserves original
memory order and provides pristine fallback. This is the scalar foundation for
F5 vector variants, not a claim that SIMD or C9 has passed.
"""
from dataclasses import replace

from recomp.ir.ops import Expr, Node, Type, Value, const, expr
from recomp.ir.effects import runtime_table
from recomp.ir.verify import verify
from recomp.passes.fpfast import fpfast
from recomp.passes.promote import _walk
from .gen_br import generate as transaction_generate

VERSION = 1
HELPERS = r'''
#ifndef NIMBUS_HAND_INV2_VALUES_V1
#define NIMBUS_HAND_INV2_VALUES_V1
extern int sagas_fp_fast;
static inline bool nimbus_hand_inv2_mode(const NimbusCPU *cpu) {
    return sagas_fp_fast != 0 && (cpu->fpscr & 7u) == 4u && fegetround() == FE_TONEAREST;
}
static inline bool nimbus_hand_inv2_binary32(f64 value) {
    const u64 magnitude = nimbus_f64_bits(value) & 0x7fffffffffffffffull;
    return magnitude == 0 || (magnitude >= 0x3810000000000000ull &&
           magnitude <= 0x47efffffe0000000ull && !(magnitude & 0x1fffffffull));
}
static inline bool nimbus_hand_inv2_fma(f64 a, f64 c, f64 b, bool subtract, bool negative, f64 *out) {
    if (!nimbus_hand_inv2_binary32(a) || !nimbus_hand_inv2_binary32(c) || !nimbus_hand_inv2_binary32(b)) return false;
    /* These operands already have at most24 significant bits, so Gekko's
     * multiplier25 operation is the identity. Their product cannot overflow or
     * underflow binary64. A rejected result leaves out and guest state alone. */
    const f64 value = __builtin_fma(a, c, subtract ? -b : b);
    const u64 bits = nimbus_f64_bits(value);
    const u64 magnitude = bits & 0x7fffffffffffffffull;
    if ((bits & 0x1fffffffull) == 0x10000000ull ||
            (magnitude && (magnitude < 0x3810000000000000ull || magnitude > 0x47efffffe0000000ull))) return false;
    const f64 rounded = (f64)(f32)value;
    *out = negative ? nimbus_f64_from_bits(nimbus_f64_bits(rounded) ^ 0x8000000000000000ull) : rounded;
    return true;
}
#endif
'''


def value_fma(function, effects):
    temporaries = list(function.temp_types)
    instructions = []
    for row in function.instructions:
        values = [item.number for item in _walk(row.nodes) if isinstance(item, Value)]
        values += [item.result.number for item in _walk(row.nodes) if isinstance(item, Node) and item.result is not None]
        counter = max(values, default=-1) + 1
        def rewrite(value, replacements):
            if isinstance(value, Value): return replacements.get(value, value)
            if isinstance(value, Expr):
                if value.op == 'helper' and value.args[0] == 'nimbus_recomp_fast_fp':
                    return const(True, Type.BOOL)
                return replace(value, args=tuple(rewrite(arg, replacements) for arg in value.args))
            if isinstance(value, tuple): return tuple(rewrite(arg, replacements) for arg in value)
            return value
        def lower(nodes, replacements):
            nonlocal counter
            output = []
            for node in nodes:
                if node.op == 'if':
                    output.append(replace(node, args=(rewrite(node.args[0], replacements),
                        tuple(lower(node.args[1], dict(replacements))), tuple(lower(node.args[2], dict(replacements))))))
                    continue
                node = replace(node, args=rewrite(node.args, replacements))
                if node.op != 'call' or node.args[0] != 'nimbus_ppc_fma':
                    output.append(node); continue
                args = node.args[1]
                if len(args) != 7 or args[3] != const(True) or node.result is None:
                    output.append(node); continue
                slot = len(temporaries); temporaries.append(Type.BOOL)
                accepted = Value(counter, Type.BOOL); counter += 1
                fast = expr('helper', 'nimbus_hand_inv2_fma', args[0], args[1], args[2], args[4], args[5], args[6], type=Type.BOOL)
                output.append(Node('let', (fast,), accepted, producer='hand-inv2'))
                output.append(Node('if', (accepted,
                    (Node('temp_write', (slot, const(True, Type.BOOL)), producer='hand-inv2'),),
                    (node, Node('temp_write', (slot, node.result), producer='hand-inv2'))), producer='hand-inv2'))
                replacements[node.result] = expr('temp', slot, type=Type.BOOL)
            return output
        instructions.append(replace(row, nodes=lower(row.nodes, {})))
    result = replace(function, instructions=instructions, temp_types=tuple(temporaries))
    verify(result, effects)
    return result


def generate(function, option_hash, effects=None, *, version=1):
    if version != VERSION or function.range.start != 0x801AB608:
        raise ValueError('gen_inv2 is bound to Matrix__Invert and generator version1')
    effects = runtime_table() if effects is None else effects
    if any(row.instruction.name in ('mtfsb0', 'mtfsb1', 'mtfsf', 'mtfsfi', 'mcrfs') for row in function.instructions):
        raise ValueError('Matrix specialization requires invariant FPSCR NI/RN controls')
    lowered = value_fma(fpfast(function, effects), effects)
    return transaction_generate(lowered, option_hash, effects, version=2,
                                entry_guard='nimbus_hand_inv2_mode', prefix_source=HELPERS)
