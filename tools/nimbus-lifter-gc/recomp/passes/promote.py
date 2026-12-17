# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Conservative, opt-in promotion of statically addressed GPRs to mutable locals.

Locals are initialized at every C invocation. A may-dirty analysis limits
observer flushes to locally writable slots that may differ from CPU state;
printer exits still flush every writable slot. Read-only slots reload after
external writes.
Runtime-owned summaries govern call barriers. Dynamic GPR arrays synchronize
around each access. An address escaping into the GPR array declines promotion,
since pointer arithmetic can alias registers beyond an argument's first slot.
The analysis starts clean at every instruction because the dispatcher can enter
at any guest word. It unions internal edges conservatively, without lazy loads.
"""
from collections import deque
from dataclasses import replace
import re

from ..ir.effects import runtime_table
from ..ir.ops import Expr, Node, Type, Value
from ..ir.verify import verify


def _slot(name):
    if not isinstance(name,str):return None
    match=re.fullmatch(r'gpr\[(0|[1-9][0-9]*)\]',name)
    return name if match and int(match[1])<32 else None


FIELD_ORDER=tuple(f'cr:{i}' for i in range(8))+('xer:so','xer:ov','xer:ca','xer:count')


def _field_slot(name):
    return name if name in FIELD_ORDER else None


def _walk(value):
    yield value
    if isinstance(value,Expr):
        for argument in value.args:yield from _walk(argument)
    elif isinstance(value,Node):
        for argument in value.args:yield from _walk(argument)
    elif isinstance(value,(tuple,list)):
        for item in value:yield from _walk(item)


def _gpr_reference(value):
    return any(isinstance(item,Expr) and item.op in ('state','array_state') and
               isinstance(item.args[0],str) and item.args[0].startswith('gpr') for item in _walk(value))


def _aliased(value):
    for item in _walk(value):
        if not isinstance(item,Expr):continue
        if item.op=='array_state' and item.args[0]=='gpr':return True
        if item.op=='state' and isinstance(item.args[0],str) and item.args[0].startswith('gpr') and _slot(item.args[0]) is None:return True
    return False


def promote(function,effects=None,*,fields=False,producer='promote'):
    effects=runtime_table() if effects is None else effects
    verify(function,effects)
    if function.promoted_slots:raise ValueError('function is already promoted')
    is_slot=_field_slot if fields else _slot
    all_nodes=[item for row in function.instructions for item in _walk(row.nodes)]
    # Effect completeness is checked even when no register is eligible.
    for item in all_nodes:
        if isinstance(item,Node) and item.op=='call':effects.lookup(item.args[0])
    if not fields and any(isinstance(item,Expr) and item.op=='address' and _gpr_reference(item.args[0]) for item in all_nodes):
        return function
    touched=set()
    for item in all_nodes:
        if isinstance(item,Expr) and item.op=='state' and is_slot(item.args[0]):touched.add(item.args[0])
        if (isinstance(item,Node) and item.op=='write' and is_slot(item.args[0]) and
                (fields or not _aliased(item.args))):touched.add(item.args[0])
    slots=(tuple(name for name in FIELD_ORDER if name in touched) if fields
           else tuple(sorted(touched,key=lambda name:int(name[4:-1]))))
    if not slots:return function
    local_destinations={item.args[0] for item in all_nodes if isinstance(item,Node) and
                        item.op=='write' and is_slot(item.args[0]) and (fields or not _aliased(item.args))}
    written=tuple(slot for slot in slots if slot in local_destinations)
    bits={slot:1<<index for index,slot in enumerate(slots)}
    all_bits=(1<<len(slots))-1
    rows=function.instructions
    row_index={row.instruction.address:index for index,row in enumerate(rows)}
    if any(address not in row_index for address in function.return_points):
        raise ValueError('resume target outside function')

    def affected(field_names, candidates=slots):
        if fields:
            if '*' in field_names:return candidates
            return tuple(slot for slot in candidates
                         if slot in field_names or slot.split(':')[0] in field_names)
        if '*' in field_names or 'gpr' in field_names:return candidates
        if any(field.startswith('gpr') and _slot(field) is None for field in field_names):return candidates
        return tuple(slot for slot in candidates if slot in field_names)

    def mask(fields):
        return sum(bits[slot] for slot in affected(fields))

    def names(value):
        return tuple(slot for slot in slots if value & bits[slot])

    def whole_groups(value):
        # Whole 'cr'/'xer' reads observe every split field of their group.
        return frozenset(item.args[0] for item in _walk(value)
                         if isinstance(item,Expr) and item.op=='state' and item.args[0] in ('cr','xer'))

    def capture(value):
        return _aliased(value) or (fields and bool(whole_groups(value)))

    def aliased(node):
        if fields:return False
        return (_aliased(node.args) or node.op=='array_write' and node.args[0]=='gpr'
                or node.op=='write' and node.args[0].startswith('gpr') and _slot(node.args[0]) is None)

    def barriers(node, dirty):
        before=after=0
        if node.op=='call':
            effect=effects.lookup(node.args[0])
            after=all_bits if effect.may_dispatch else mask(effect.writes)
            # writes is a MAY-write set. A helper can leave a destination
            # untouched; commit a dirty local before the unconditional reload
            # so the reload cannot replace it with an older NimbusCPU value.
            before=(dirty if effect.may_raise or effect.may_dispatch
                    else dirty & (mask(effect.reads)|after))
        if aliased(node) or node.op=='observe_indirect':
            before,after=dirty,all_bits
        if fields:
            # A whole read must see packed state; a whole write replaces it.
            before |= dirty & mask(whole_groups(node.args))
            if node.op=='write' and node.args[0] in ('cr','xer'):
                after |= mask(frozenset((node.args[0],)))
        return before,after

    def local_write(node):
        return node.op=='write' and node.args[0] in touched and not aliased(node)

    # Transfer a MAY-DIRTY set through original nodes. None means every path
    # terminates. Each conditional merges only its surviving fallthrough paths;
    # jumps and resumes instead contribute edges to instruction entries.
    def flow(nodes, dirty, edges):
        for node in nodes:
            if dirty is None:break
            if node.op=='if':
                branch_in=0 if capture(node.args[0]) else dirty
                left=flow(node.args[1],branch_in,edges)
                right=flow(node.args[2],branch_in,edges)
                dirty=((left or 0)|(right or 0)) if left is not None or right is not None else None
                continue
            before,after=barriers(node,dirty)
            dirty &= ~before
            if local_write(node):dirty |= bits[node.args[0]]
            dirty &= ~after
            if node.op=='jump':
                edges.append((row_index[node.args[0]],dirty))
                return None
            if node.op=='resume':
                edges.extend((row_index[address],dirty) for address in function.return_points)
                return None
            if node.op=='return':return None
        return dirty

    # An external pc-switch entry may start at *every* row with freshly loaded
    # locals, so every incoming state starts at zero. Internal edges only add
    # possible dirty bits; the finite union worklist converges even on loops.
    incoming=[0]*len(rows)
    pending=deque(range(len(rows)))
    queued=set(pending)
    while pending:
        index=pending.popleft();queued.remove(index)
        edges=[]
        fallthrough=flow(rows[index].nodes,incoming[index],edges)
        if fallthrough is not None and index+1<len(rows):
            edges.append((index+1,fallthrough))
        for target,dirty in edges:
            combined=incoming[target]|dirty
            if combined!=incoming[target]:
                incoming[target]=combined
                if target not in queued:pending.append(target);queued.add(target)

    def rewrite(value):
        if isinstance(value,Expr):
            if value.op=='state' and value.args[0] in touched:
                if value.type!=Type.U32:raise ValueError('promoted state read must have U32 type')
                return Expr('local',value.args,Type.U32)
            return replace(value,args=tuple(rewrite(arg) for arg in value.args))
        if isinstance(value,tuple):return tuple(rewrite(item) for item in value)
        return value

    def transfer(operation,selected):return Node(operation,(selected,),producer=producer)

    instructions=[]
    allowed={'let','allocate','write','array_write','call','if','return','jump','resume','observe_indirect'}
    for index,row in enumerate(rows):
        counter=max((item.number for item in _walk(row.nodes) if isinstance(item,Value)),default=-1)+1
        # Results do not appear among Node.args, and must participate too.
        counter=max(counter,max((item.result.number+1 for item in _walk(row.nodes)
                                 if isinstance(item,Node) and item.result is not None),default=0))
        def lower(nodes,dirty):
            nonlocal counter
            output=[]
            for node in nodes:
                if dirty is None:break
                if node.op not in allowed:raise ValueError(f'unsupported operation for promotion: {node.op}')
                if node.op=='if':
                    condition=rewrite(node.args[0])
                    if capture(node.args[0]):
                        # Evaluate and capture the condition before reloading;
                        # branch-local writes must survive the selected branch.
                        selected=names(dirty)
                        if selected:output.append(transfer('state_flush',selected))
                        result=Value(counter,condition.type);counter+=1
                        output.append(Node('let',(condition,),result,producer=producer))
                        output.append(transfer('state_reload',slots))
                        condition=result
                        dirty=0
                    left,left_out=lower(node.args[1],dirty)
                    right,right_out=lower(node.args[2],dirty)
                    args=(condition,tuple(left),tuple(right))
                    output.append(replace(node,args=args,producer=producer if args!=node.args else node.producer))
                    dirty=((left_out or 0)|(right_out or 0)) if left_out is not None or right_out is not None else None
                    continue
                before,after=barriers(node,dirty)
                if before:output.append(transfer('state_flush',names(before)))
                dirty &= ~before
                args=rewrite(node.args)
                # An aliased RHS can read the CPU array directly. Commit its
                # destination to CPU state before the following reload, rather
                # than overwriting a newly assigned local with stale CPU data.
                if local_write(node):
                    value=args[1]
                    if value.type!=Type.U32:value=Expr('cast',(value,),Type.U32)
                    transformed=replace(node,op='local_write',args=(args[0],value),producer=producer)
                    dirty |= bits[node.args[0]]
                else:transformed=replace(node,args=args,producer=producer if args!=node.args else node.producer)
                output.append(transformed)
                if after:output.append(transfer('state_reload',names(after)))
                dirty &= ~after
                if node.op in ('jump','resume','return'):dirty=None
            return output,dirty
        lowered,_=lower(row.nodes,incoming[index])
        instructions.append(replace(row,nodes=lowered))
    result=replace(function,instructions=instructions,promoted_slots=slots,written_slots=written,
                   promotion_producer=producer)
    verify(result,effects)
    return result
