# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""P5 candidate: downcount in an s64 local under the C4 rule.

Directive transform P5 (cg dcmerge.py + dcreg.py): per-block
`cpu->downcount -= N` memory RMWs become charges on one local per C
invocation. The printer initializes it at entry (every dispatcher entry
re-enters the C function, so all guest entries see a fresh copy), charges
it per block, tests it at budget checks, and flushes it at every exit.
This pass rewrites IR reads of `downcount` (loop-budget tests) to the
local. Runtime effect entries determine synchronization: observers and
exception/dispatch calls see exact state; possible writers are flushed
and reloaded because a may-write helper can leave the value unchanged.
The indirect-call test hook also synchronizes. Helpers without these
effects need no barrier. Unknown calls have no effect entry and fail here.

Budget (P6) stays data: Function.budget / --budget / per-game policy.
This candidate changes no budget value. It is default-off and unqualified.
It may follow one state-promotion candidate: enable with --candidate-pass dcpromote.
Exactness gate is E1 against the raw step; speed gate is the C9 A/B.
"""
from dataclasses import replace

from ..ir.effects import runtime_table
from ..ir.ops import Expr, Node, Type
from ..ir.verify import verify

PRODUCER = 'dcpromote'


def _rewrite(value):
    if isinstance(value, Expr):
        if value.op == 'state' and value.args[0] == 'downcount':
            return Expr('local', value.args, Type.I64)
        return replace(value, args=tuple(_rewrite(arg) for arg in value.args))
    if isinstance(value, tuple):
        return tuple(_rewrite(item) for item in value)
    return value


def dcpromote(function, effects=None):
    """Keep downcount in a local, honoring runtime observation effects."""
    effects = runtime_table() if effects is None else effects
    verify(function, effects)
    if function.dc_local:
        raise ValueError('downcount is already promoted')

    def transfer(operation):
        return Node(operation, (('downcount',),), producer=PRODUCER)

    def lower(nodes):
        output = []
        for node in nodes:
            if node.op == 'if':
                args = (_rewrite(node.args[0]), tuple(lower(node.args[1])),
                        tuple(lower(node.args[2])))
                output.append(replace(node, args=args,
                                      producer=PRODUCER if args != node.args else node.producer))
                continue
            args = _rewrite(node.args)
            flush = reload = node.op == 'observe_indirect'
            if node.op == 'call':
                effect = effects.lookup(node.args[0])
                reload = (effect.may_dispatch or '*' in effect.writes or
                          'downcount' in effect.writes)
                flush = (reload or effect.observes_downcount or effect.may_raise)
            if flush:
                output.append(transfer('state_flush'))
            output.append(replace(node, args=args,
                                  producer=PRODUCER if args != node.args else node.producer))
            # An explicit IR assignment replaces the cached value too.
            if reload or node.op == 'write' and node.args[0] == 'downcount':
                output.append(transfer('state_reload'))
        return output

    result = replace(function,
                     instructions=[replace(row, nodes=lower(row.nodes))
                                   for row in function.instructions],
                     dc_local=True,
                     promotion_producer=function.promotion_producer if function.promoted_slots else PRODUCER)
    verify(result, effects)
    return result
