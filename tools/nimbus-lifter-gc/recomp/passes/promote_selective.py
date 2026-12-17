# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Opt-in unqualified GPR subset selected by static CPU-state-access counts.

This model does not predict dynamic execution cost, physical register pressure,
spills, compiler optimization, machine-code size or speed. It preserves the
existing conservative pass's all-entry initialization and effect/alias barriers.
select() exposes every eligible slot's cost and decision; promote_selective()
provides the ordinary candidate-pass interface. No game default enables it.
"""
from dataclasses import replace
from collections import Counter

from ..ir.ops import Expr, Node
from ..ir.verify import verify
from .promote import promote
from ..ir.effects import runtime_table


MODEL = "static-cpu-state-accesses-v1"
PRODUCER = "promote-selective"


def walk(value):
    yield value
    if isinstance(value, (Expr, Node)):
        for item in value.args: yield from walk(item)
    elif isinstance(value, (tuple, list)):
        for item in value: yield from walk(item)


def implicit_exit_sites(function):
    # Mirrors the OWN printer's current structural exit policy, not CFG visit
    # frequencies: each IR return, entry default, and end fallthrough flush.
    returns = sum(isinstance(item, Node) and item.op == 'return'
                  for row in function.instructions for item in walk(row.nodes))
    resume = bool(function.return_points and
                  any(row.instruction.name == 'bclr' for row in function.instructions))
    # Resume adds its budget-stop return and resume-switch default return.
    return returns + 2 + 2 * int(resume)


def select(function, effects=None):
    """Return verified subset IR and a complete per-slot static decision ledger.

    Start from the existing conservative pass's proof/barriers. Each slot is
    independent: pruning unselected locals restores state reads/writes and
    removes only that slot's synchronization transfers. No new alias proof,
    lazy initialization, entry removal, dirty tracking or printer is introduced.
    """
    effects = runtime_table() if effects is None else effects
    verify(function, effects)
    if function.promoted_slots:
        raise ValueError('subset selection requires original unpromoted IR')
    full = promote(function, effects)
    slots = full.promoted_slots
    raw_reads, raw_writes = Counter(), Counter()
    residual_reads, residual_writes = Counter(), Counter()
    flush_counts, reload_counts = Counter(), Counter()
    # Fixed-count walks keep ledger construction O(IR nodes + transfer slots),
    # rather than rescanning both functions for every eligible register.
    for row in function.instructions:
        for item in walk(row.nodes):
            if isinstance(item, Expr) and item.op == 'state': raw_reads[item.args[0]] += 1
            elif isinstance(item, Node) and item.op == 'write': raw_writes[item.args[0]] += 1
    for row in full.instructions:
        for item in walk(row.nodes):
            if isinstance(item, Expr) and item.op == 'state': residual_reads[item.args[0]] += 1
            elif isinstance(item, Node):
                if item.op == 'write': residual_writes[item.args[0]] += 1
                elif item.op == 'state_flush': flush_counts.update(item.args[0])
                elif item.op == 'state_reload': reload_counts.update(item.args[0])
    exits = implicit_exit_sites(full)
    decisions = []
    chosen = []
    for slot in slots:
        reads, writes = raw_reads[slot], raw_writes[slot]
        flushes, reloads = flush_counts[slot], reload_counts[slot]
        remaining_reads, remaining_writes = residual_reads[slot], residual_writes[slot]
        exit_flushes = exits if slot in full.written_slots else 0
        raw_cost = reads + writes
        candidate_cost = 1 + flushes + reloads + exit_flushes + remaining_reads + remaining_writes
        selected = candidate_cost < raw_cost
        if selected: chosen.append(slot)
        decisions.append({'slot': slot, 'raw_reads': reads, 'raw_writes': writes,
            'entry_loads': 1, 'explicit_flushes': flushes, 'explicit_reloads': reloads,
            'residual_state_reads': remaining_reads, 'residual_state_writes': remaining_writes,
            'implicit_exit_flushes': exit_flushes, 'raw_state_accesses': raw_cost,
            'promoted_state_accesses': candidate_cost, 'static_saving': raw_cost - candidate_cost,
            'selected': selected})
    ledger = {'schema': 1, 'model': MODEL, 'basis': 'unweighted static CPU-state-access count',
        'candidate_pass': PRODUCER,
        'qualified': False, 'activation': False, 'speed_prediction': False,
        'implicit_exit_sites': exits, 'all_promoted_slots': list(slots),
        'selected_slots': chosen, 'decisions': decisions,
        'limitations': ['No CFG frequency, compiler alias analysis, register pressure, spills, instruction cost or speed prediction.',
                       'Static source exit sites include unreachable/default/fallthrough exits; compiler may remove or merge them.',
                       'All-entry initialized locals and existing conservative alias/helper barriers remain.']}
    if not chosen:
        # Preserve exact original IR/text if there is no strict static saving.
        return function, ledger
    selected = frozenset(chosen)
    def rewrite(value):
        if isinstance(value, Expr):
            operation = 'state' if value.op == 'local' and value.args[0] not in selected else value.op
            return replace(value, op=operation, args=tuple(rewrite(item) for item in value.args))
        if isinstance(value, Node):
            if value.op in ('state_flush', 'state_reload'):
                keep = tuple(slot for slot in value.args[0] if slot in selected)
                return replace(value, args=(keep,), producer=PRODUCER) if keep else None
            operation = 'write' if value.op == 'local_write' and value.args[0] not in selected else value.op
            return replace(value, op=operation, args=tuple(rewrite(item) for item in value.args),
                           producer=PRODUCER if value.producer == 'promote' else value.producer)
        if isinstance(value, (tuple, list)):
            # None can occur only for eliminated state-transfer Nodes.
            items = [rewrite(item) for item in value]
            return tuple(item for item in items if item is not None)
        return value
    result = replace(full,
        instructions=[replace(row, nodes=list(rewrite(row.nodes))) for row in full.instructions],
        promoted_slots=tuple(chosen), promotion_producer=PRODUCER,
        written_slots=tuple(slot for slot in full.written_slots if slot in selected))
    verify(result, effects)
    return result, ledger


def promote_selective(function, effects=None):
    """Apply the experimental candidate; use select() for its static ledger."""
    return select(function, effects)[0]
