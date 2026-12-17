# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compatibility CFG policy transcribed from the behavioural CF cards."""


def analyse(instructions):
    if not instructions:
        raise ValueError("empty function")
    start, end = instructions[0].address, instructions[-1].address + 4
    leaders = {start}
    returns, loops, transparent = set(),set(),set()
    for i, ins in enumerate(instructions):
        if ins.end_block and ins.address+4 < end:
            leaders.add(ins.address+4)
        if ins.link and ins.address+4 < end:
            returns.add(ins.address+4)
        if ins.name not in ("b","bc") or not start <= ins.target < end:
            continue
        leaders.add(ins.target)
        if ins.link or ins.target > ins.address:
            continue
        body=instructions[(ins.target-start)//4:i+1]
        if any(x.name=="mftb" or x.name=="mfspr" and x.spr in (268,269) for x in body):
            continue
        loops.add(ins.address)
        transparent.update(x.address for x in body if x.spec.transparent)
    costs={}
    leader=start
    for ins in instructions:
        if ins.address in leaders:
            leader=ins.address
            costs[leader]=0
        costs[leader]+=ins.cost
    return costs,tuple(sorted(returns)),frozenset(loops),frozenset(transparent)


def cycle_regions(instructions,loops):
    """EM-44 straight-loop charging, independent of the C printer's layout.

    A helper-shaped loop charges its head block on each iteration, including
    when other branches make an interior instruction a CFG leader. Direct
    entries into that interior retain ordinary block charging until a backedge
    enters the head. The raw oracle exposes this distinction in downcount.
    """
    regions=[];start=instructions[0].address
    for index,ins in enumerate(instructions):
        if ins.address not in loops or ins.target==ins.address:continue
        body=instructions[(ins.target-start)//4:index+1]
        if all(x.spec.outlinable for x in body) and not any(x.end_block for x in body[:-1]):
            regions.append((ins.target,ins.address))
    return tuple(regions)
