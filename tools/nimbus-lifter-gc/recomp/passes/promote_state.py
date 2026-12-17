# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Full P3 register promotion with MEM/CLEAN/DIRTY edge reconciliation.

Participating GPR/FPR/PS/CR/XER/LR/CTR slots are typed locals. Runtime effects
invalidate may-written slots to MEM, rather than eagerly reloading them.
Backward liveness chooses the valid locals at each IR point. An incoming MEM
edge loads a live slot; a DIRTY edge stores a slot that becomes dead. Live joins
are DIRTY if any incoming edge is DIRTY (storing an unchanged CLEAN value is
safe). Calls and exits store the dirty state they observe. Unknown calls fail.

External pc entries share loads at C-function entry to avoid multiplying loads
across the large pc switch. Resume entries reload their live sets after a flush.
Packed CR reads are assembled from split fields; XER retains its reserved bits.
Escaped register addresses decline the pass, since they can outlive a barrier.
"""
from collections import deque
from dataclasses import dataclass, replace

from ..ir.effects import runtime_table
from ..ir.ops import Expr, Node, Type, const, expr
from ..ir.slots import REGISTER_SET, REGISTER_SLOTS, group, slot_type
from ..ir.verify import verify
from .promote import _walk

PRODUCER = 'promote-state'
ARRAYS = frozenset(('gpr', 'fpr', 'ps1'))
FIELDS = {f'cr:{i}': (28 - 4 * i, 15) for i in range(8)} | {
    'xer:so': (31, 1), 'xer:ov': (30, 1), 'xer:ca': (29, 1), 'xer:count': (0, 127)}


def _packed(value):
    if isinstance(value, Expr):
        if value.op == 'state' and value.args[0] in ('cr', 'xer'):
            name = value.args[0]
            result = const(0) if name == 'cr' else expr('&', value, const(0x1FFFFF80))
            for slot, (shift, _) in FIELDS.items():
                if group(slot) == name:
                    result = expr('|', result, expr('<<', expr('state', slot), const(shift)))
            return result
        return replace(value, args=tuple(_packed(arg) for arg in value.args))
    if isinstance(value, Node):
        return replace(value, args=tuple(_packed(arg) for arg in value.args))
    if isinstance(value, (tuple, list)):
        return tuple(_packed(arg) for arg in value)
    return value


@dataclass
class Point:
    node: Node | None
    successors: list
    reads: int = 0
    writes: int = 0
    observes: int = 0
    invalidates: int = 0


def promote_state(function, effects=None):
    effects = runtime_table() if effects is None else effects
    verify(function, effects)
    if function.promoted_slots or function.dc_local:
        raise ValueError('full state promotion requires unpromoted IR')
    original = [item for row in function.instructions for item in _walk(row.nodes)]
    for item in original:
        if isinstance(item, Node) and item.op == 'call':
            effects.lookup(item.args[0])
        if isinstance(item, Expr) and item.op == 'address':
            if any(isinstance(v, Expr) and v.op in ('state', 'array_state') and
                   group(v.args[0]) in ARRAYS | {'cr', 'xer', 'lr', 'ctr'}
                   for v in _walk(item.args)):
                return function
    rows = [replace(row, nodes=list(_packed(row.nodes))) for row in function.instructions]
    items = [item for row in rows for item in _walk(row.nodes)]
    touched = {item.args[0] for item in items if isinstance(item, Expr) and
               item.op == 'state' and item.args[0] in REGISTER_SET}
    written = {item.args[0] for item in items if isinstance(item, Node) and
               item.op == 'write' and item.args[0] in REGISTER_SET}
    touched |= written
    slots = tuple(slot for slot in REGISTER_SLOTS if slot in touched)
    if not slots:
        return function
    bits = {slot: 1 << i for i, slot in enumerate(slots)}
    all_bits = (1 << len(slots)) - 1

    def selected(mask):
        return tuple(slot for slot in slots if bits[slot] & mask)

    def affected(fields):
        if '*' in fields:
            return all_bits
        mask = 0
        for field in fields:
            if field in bits:
                mask |= bits[field]
            elif field in REGISTER_SET:
                continue
            else:
                mask |= sum(bits[slot] for slot in slots if group(slot) == group(field))
        return mask

    points = [Point(None, [], observes=all_bits)]  # implicit function-end exit
    locations = {}

    def sequence(nodes, following, prefix):
        for index in range(len(nodes) - 1, -1, -1):
            node = nodes[index]; key = prefix + (index,)
            if node.op == 'if':
                successors = [sequence(node.args[1], following, key + (0,)),
                              sequence(node.args[2], following, key + (1,))]
            elif node.op == 'jump':
                successors = [('address', node.args[0])]
            elif node.op in ('return', 'resume'):
                successors = []
            else:
                successors = [following]
            locations[key] = len(points)
            points.append(Point(node, successors))
            following = len(points) - 1
        return following

    entries = {}; following = 0
    for index in range(len(rows) - 1, -1, -1):
        following = sequence(rows[index].nodes, following, (index,))
        entries[rows[index].instruction.address] = following
    for point in points:
        point.successors = [entries[s[1]] if isinstance(s, tuple) else s for s in point.successors]
        node = point.node
        if node is None:
            continue
        arguments = (node.args[0],) if node.op == 'if' else node.args
        point.reads = sum(bits[slot] for slot in {
            v.args[0] for v in _walk(arguments) if isinstance(v, Expr) and
            v.op == 'state' and v.args[0] in bits})
        dynamic_groups = {group(v.args[0]) for v in _walk(arguments)
                          if isinstance(v, Expr) and
                          (v.op == 'array_state' and v.args[0] in ARRAYS or
                           v.op == 'state' and group(v.args[0]) in ARRAYS and v.args[0] not in REGISTER_SET)}
        point.observes |= affected(dynamic_groups)
        if node.op == 'write':
            destination = node.args[0]
            if destination in bits:
                point.writes = bits[destination]
            elif destination in ('cr', 'xer') or group(destination) in ARRAYS:
                point.invalidates = affected((group(destination),))
                if destination not in ('cr', 'xer'):
                    point.observes |= point.invalidates
        elif node.op == 'array_write' and node.args[0] in ARRAYS:
            point.invalidates = affected((node.args[0],))
            point.observes |= point.invalidates
        elif node.op == 'call':
            effect = effects.lookup(node.args[0])
            point.invalidates = all_bits if effect.may_dispatch else affected(effect.writes)
            point.observes = (all_bits if effect.may_raise or effect.may_dispatch
                              else affected(effect.reads) | point.invalidates) | point.observes
        elif node.op in ('observe_indirect', 'resume'):
            point.observes = point.invalidates = all_bits
        elif node.op == 'return':
            point.observes = all_bits
        elif node.op not in ('if', 'let', 'allocate', 'jump', 'array_write', 'temp_write'):
            raise ValueError('unsupported full-promotion node: ' + node.op)

    predecessors = [[] for _ in points]
    for index, point in enumerate(points):
        for target in point.successors:
            predecessors[target].append(index)
    live = [0] * len(points)
    pending = deque(range(len(points))); queued = set(pending)
    while pending:
        index = pending.popleft(); queued.remove(index)
        point = points[index]; outgoing = 0
        for target in point.successors:
            outgoing |= live[target]
        value = point.reads | (outgoing & ~(point.writes | point.invalidates))
        if value != live[index]:
            live[index] = value
            for source in predecessors[index]:
                if source not in queued:
                    pending.append(source); queued.add(source)
    dirty = [0] * len(points)
    pending = deque(range(len(points))); queued = set(pending)
    while pending:
        index = pending.popleft(); queued.remove(index)
        point = points[index]
        outgoing = (dirty[index] & ~(point.observes | point.invalidates)) | point.writes
        for target in point.successors:
            value = dirty[target] | (outgoing & live[target])
            if value != dirty[target]:
                dirty[target] = value
                if target not in queued:
                    pending.append(target); queued.add(target)

    def transfer(operation, mask):
        return [Node(operation, (selected(mask),), producer=PRODUCER)] if mask else []

    def edge(index, target):
        point = points[index]
        valid = (live[index] & ~point.invalidates) | point.writes
        newer = (dirty[index] & ~(point.observes | point.invalidates)) | point.writes
        return (transfer('state_flush', newer & ~live[target]) +
                transfer('state_reload', live[target] & ~valid))

    def rewrite(value):
        if isinstance(value, Expr):
            if value.op == 'state' and value.args[0] in bits:
                if value.type != slot_type(value.args[0]):
                    raise ValueError('promoted read type differs from guest slot')
                return replace(value, op='local')
            return replace(value, args=tuple(rewrite(arg) for arg in value.args))
        if isinstance(value, (tuple, list)):
            return tuple(rewrite(arg) for arg in value)
        return value

    def lower(nodes, prefix):
        output = []
        for offset, node in enumerate(nodes):
            key = prefix + (offset,); index = locations[key]; point = points[index]
            output.extend(transfer('state_flush', dirty[index] & point.observes))
            if node.op == 'if':
                branches = [tuple(edge(index, point.successors[arm]) + lower(node.args[arm + 1], key + (arm,)))
                            for arm in (0, 1)]
                output.append(replace(node, args=(rewrite(node.args[0]), *branches), producer=PRODUCER))
                continue
            args = rewrite(node.args)
            if node.op == 'write' and node.args[0] in bits:
                expected = slot_type(node.args[0]); value = args[1]
                if value.type != expected:
                    value = expr('cast', value, type=expected)
                transformed = replace(node, op='local_write', args=(args[0], value), producer=PRODUCER)
            else:
                transformed = replace(node, args=args, producer=PRODUCER if args != node.args else node.producer)
            if node.op == 'jump':
                output.extend(edge(index, point.successors[0]))
                output.append(transformed)
            else:
                output.append(transformed)
                if point.successors:
                    output.extend(edge(index, point.successors[0]))
        return output

    result = replace(function,
                     instructions=[replace(row, nodes=lower(row.nodes, (i,))) for i, row in enumerate(rows)],
                     promoted_slots=slots, written_slots=tuple(slot for slot in slots if slot in written),
                     promotion_producer=PRODUCER, entry_reload={address: selected(live[index])
                                                               for address, index in entries.items()},
                     explicit_state_flushes=True, entry_load_all=True)
    verify(result, effects)
    return result
