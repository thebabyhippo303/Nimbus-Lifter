# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""P10 guarded lfs/stfs conversion forwarding, default-off.

Retain every memory call, FP check, guest-state write and observation point.
Adjacent lfs/stfs pairs capture the word and its exact widened bits. A store
uses that word only if its current immutable FPR operand has those same bits;
otherwise it executes the original conversion. Function temporaries start
invalid on every invocation, including entry directly at the store.

The round-trip identity covers every U32 encoding. Because it is injective,
equal widened bits imply the saved word is exactly the original store result,
even after callback mutation, internal resume, aliasing or intervening entry.
No RAM precondition is needed: no accessor is replaced, moved or bypassed.
This does not fuse memory operations or hoist FP checks.
"""
from dataclasses import replace

from ..ir.effects import runtime_table
from ..ir.ops import Expr, Value, Type, Node, expr, const
from ..ir.verify import verify


def _immutable(value):
    return isinstance(value, Value) or (isinstance(value, Expr) and value.op == 'constant')


def _loaded_bits(value, loads):
    if isinstance(value, Value):
        return loads.get(value)
    if (isinstance(value, Expr) and value.op == 'helper' and
            value.type == Type.F64 and len(value.args) == 2 and
            value.args[0] == 'nimbus_f64_from_f32_bits'):
        bits = value.args[1]
        if _immutable(bits) and bits.type == Type.U32:
            return bits
    return None


def rewrite_expression(value, loads):
    if not isinstance(value, Expr):
        return value
    if (value.op == 'helper' and value.type == Type.U32 and len(value.args) == 2 and
            value.args[0] == 'nimbus_f32_bits_from_f64'):
        bits = _loaded_bits(value.args[1], loads)
        if bits is not None:
            return bits
    return replace(value, args=tuple(rewrite_expression(arg, loads) for arg in value.args))


def cprun(function, effects=None):
    effects = runtime_table() if effects is None else effects
    verify(function, effects)

    def lower(nodes, loads):
        result = []
        for node in nodes:
            if node.op == 'if':
                condition, yes, no = node.args
                args = (rewrite_expression(condition, loads),
                        tuple(lower(yes, dict(loads))), tuple(lower(no, dict(loads))))
            else:
                args = tuple(tuple(rewrite_expression(item, loads) for item in arg)
                             if isinstance(arg, tuple) else rewrite_expression(arg, loads)
                             for arg in node.args)
            changed = replace(node, args=args, producer='cprun' if args != node.args else node.producer)
            result.append(changed)
            if node.result is not None:
                # allocate/assign results are mutable, and may be assigned in
                # branches: only let definitions enter the provenance table.
                loads.pop(node.result, None)
                if node.op == 'let':
                    bits = _loaded_bits(args[0], loads)
                    if bits is not None:
                        loads[node.result] = bits
            if node.op in ('assign', 'if'):
                loads.clear()
        return result

    result = replace(function, instructions=[replace(row, nodes=lower(row.nodes, {}))
                                              for row in function.instructions])
    result = _pairs(result)
    verify(result, effects)
    return result


def _pairs(function):
    from .f32bits import load_bits, store_bits
    rows = list(function.instructions)
    types = list(function.temp_types)
    for index in range(len(rows) - 1):
        first, second = rows[index:index + 2]
        if (not first.instruction.name.startswith('lfs') or
                not second.instruction.name.startswith('stfs') or
                first.instruction.d != second.instruction.d or
                second.instruction.address != first.instruction.address + 4):
            continue
        if any(node.producer == 'cprun' for node in first.nodes + second.nodes):
            continue
        register = f'fpr[{first.instruction.d}]'
        reads = [node for node in first.nodes if node.op == 'call' and
                 node.args[0] == 'nimbus_mem_read32' and node.result is not None]
        if len(reads) != 1:
            continue
        word = reads[0].result
        if word.type != Type.U32:
            continue
        load_forms = (expr('helper', 'nimbus_f64_from_f32_bits', word, type=Type.F64), load_bits(word))
        conversions = [node for node in first.nodes if node.op == 'let' and node.args[0] in load_forms]
        if len(conversions) != 1:
            continue
        wide = conversions[0].result
        if wide is None or wide.type != Type.F64:
            continue
        if not any(node.op in ('write', 'local_write') and node.args == (register, wide) for node in first.nodes):
            continue
        operands = [node.result for node in second.nodes if node.op == 'let' and
                    node.args[0] in (expr('state', register, type=Type.F64), expr('local', register, type=Type.F64))]
        if len(operands) != 1 or operands[0] is None:
            continue
        operand = operands[0]
        store_forms = (expr('helper', 'nimbus_f32_bits_from_f64', operand), store_bits(operand))
        stores = [(n, node) for n, node in enumerate(second.nodes) if node.op == 'call' and
                  node.args[0] == 'nimbus_mem_write32' and len(node.args[1]) == 2 and
                  node.args[1][1] in store_forms]
        if len(stores) != 1:
            continue
        valid, saved_word, saved_wide = range(len(types), len(types) + 3)
        types.extend((Type.BOOL, Type.U32, Type.U64))
        capture = [Node('temp_write', (saved_word, word), producer='cprun'),
                   Node('temp_write', (saved_wide, expr('helper', 'nimbus_f64_bits', wide, type=Type.U64)), producer='cprun'),
                   Node('temp_write', (valid, const(True, Type.BOOL)), producer='cprun')]
        rows[index] = replace(first, nodes=first.nodes + capture)
        at, store = stores[0]
        guard = expr('&&', expr('temp', valid, type=Type.BOOL),
                     expr('==', expr('helper', 'nimbus_f64_bits', operand, type=Type.U64),
                          expr('temp', saved_wide, type=Type.U64), type=Type.BOOL), type=Type.BOOL)
        address, fallback = store.args[1]
        forwarded = expr('select', guard, expr('temp', saved_word), fallback)
        replacement = replace(store, args=(store.args[0], (address, forwarded)), producer='cprun')
        rows[index + 1] = replace(second, nodes=second.nodes[:at] + [replacement,
            Node('temp_write', (valid, const(False, Type.BOOL)), producer='cprun')] + second.nodes[at + 1:])
    return replace(function, instructions=rows, temp_types=tuple(types))
