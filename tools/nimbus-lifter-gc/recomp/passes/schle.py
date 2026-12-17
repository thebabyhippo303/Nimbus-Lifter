# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Default-off P11 lowering for the owner-qualified host-n5 tri-state ABI.

Only canonical two-word sc;blr functions qualify. The wrapper returns zero for
an absent hook. Zero retains the original exception path; one continues at the
next instruction; all other values leave immediately with the host's CPU state.
"""
from dataclasses import dataclass, replace

from ..ir.ops import Node, Value, Type, const, expr
from ..ir.verify import verify


@dataclass(frozen=True)
class Site:
    function: str
    address: int
    resume: int
    sc_charge: int
    return_charge: int


@dataclass(frozen=True)
class HookPolicy:
    requested: bool = False
    registry_qualified: bool = False
    symbol: str = 'sagas_sc_hle'
    abi: str = 'host-n5-tristate-v1'


class ScHleBlocked(ValueError):
    pass


def sites(function):
    """Recognize decoded canonical sc followed immediately by unlinked blr."""
    result = []
    if len(function.instructions) != 2:
        return ()
    for first, second in zip(function.instructions, function.instructions[1:]):
        ins, ret = first.instruction, second.instruction
        if (ins.name != 'sc' or ins.word != 0x44000002 or
                ret.name != 'bclr' or ret.word != 0x4E800020 or
                ret.address != ins.address + 4):
            continue
        expected = Node('call', ('nimbus_ppc_system_call_exception', (const(ins.address),)))
        if not any(node.op == expected.op and node.args == expected.args for node in first.nodes):
            continue
        if not first.nodes or first.nodes[-1].op != 'return':
            continue
        result.append(Site(function.range.symbol, ins.address, ret.address,
                           first.cost, second.cost))
    return tuple(result)


def schle(function, effects=None, *, policy=None):
    """Lower only after explicit registry and ABI qualification; disabled is identity."""
    verify(function, effects)
    policy = HookPolicy() if policy is None else policy
    if not isinstance(policy, HookPolicy):
        raise TypeError('SC HLE requires an explicit HookPolicy')
    selected = sites(function)
    if not policy.requested or not selected:
        return function
    if not policy.registry_qualified:
        raise ScHleBlocked('P11 requires a qualified H6 hook entry; default remains off')
    if policy.symbol != 'sagas_sc_hle' or policy.abi != 'host-n5-tristate-v1':
        raise ScHleBlocked('No owner-qualified SC completion ABI is implemented')
    if (function.promoted_slots or function.dc_local or function.cycle_regions or
            function.explicit_state_flushes):
        raise ScHleBlocked('P11 must precede state/downcount/cycle promotion')
    rows = list(function.instructions)
    first = rows[0]
    # This instruction has its own SSA scope; retain every original fallback node.
    def values(nodes):
        for node in nodes:
            if node.result is not None:
                yield node.result.number
            if node.op == 'if':
                yield from values(node.args[1]); yield from values(node.args[2])
    result = Value(max(values(first.nodes), default=-1) + 1, Type.I32)
    call = Node('call', ('nimbus_sc_hle_try', (const(selected[0].address),)),
                result, producer='schle')
    fallback = Node('if', (expr('==', result, const(0, Type.I32), type=Type.BOOL),
                          tuple(first.nodes), ()), producer='schle')
    leave = Node('if', (expr('!=', result, const(1, Type.I32), type=Type.BOOL),
                       (Node('return', (), producer='schle'),), ()), producer='schle')
    rows[0] = replace(first, nodes=[call, fallback, leave], producer='schle')
    transformed = replace(function, instructions=rows)
    verify(transformed, effects)
    return transformed
