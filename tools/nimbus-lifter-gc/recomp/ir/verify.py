# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Reject dangling SSA uses, invalid jumps and unknown runtime effects."""
import re
from .ops import Expr,Value,Type
from .slots import REGISTER_SET, slot_type


def verify(function, effects=None):
    if function.promotion_producer not in ("promote", "promote-selective", "promote-state", "cr", "dcpromote"):
        raise ValueError("invalid promotion producer")
    if not isinstance(function.temp_types, tuple) or any(not isinstance(t, Type) for t in function.temp_types):
        raise ValueError("invalid function temporary types")
    def temporary(index, type):
        if (not isinstance(index, int) or isinstance(index, bool) or not 0 <= index < len(function.temp_types)
                or function.temp_types[index] != type):
            raise ValueError("invalid function temporary or type")
    slots=function.promoted_slots
    if not isinstance(slots,tuple) or len(set(slots))!=len(slots):raise ValueError('invalid promoted slots')
    for slot in slots:
        if not isinstance(slot,str):raise ValueError('promotion supports canonical GPR slots only')
        if slot not in REGISTER_SET:
            raise ValueError('promotion supports canonical GPR slots only')
    written=function.written_slots
    if not isinstance(written,tuple) or len(set(written))!=len(written) or any(slot not in slots for slot in written):
        raise ValueError('invalid written promoted slots')
    addresses={r.instruction.address for r in function.instructions}
    if not addresses or len(addresses)!=len(function.instructions):raise ValueError("invalid instruction addresses")
    if function.entry_reload is not None:
        if set(function.entry_reload) != addresses or not function.explicit_state_flushes:
            raise ValueError('invalid promoted entry reload map')
        for selected in function.entry_reload.values():
            if (not isinstance(selected, tuple) or len(set(selected)) != len(selected) or
                    any(slot not in slots for slot in selected)):
                raise ValueError('invalid promoted entry slots')
    elif function.explicit_state_flushes:
        raise ValueError('explicit spills require promoted entry reloads')
    if function.entry_load_all and function.entry_reload is None:
        raise ValueError('shared entry loads require a promoted entry map')
    def expression(value,available):
        if isinstance(value,Value):
            if value not in available:raise ValueError(f"SSA use without definition: {value}")
        elif isinstance(value,Expr):
            if value.op=='temp':
                if len(value.args)!=1:raise ValueError('invalid temporary read')
                temporary(value.args[0], value.type)
            if value.op=='local':
                if len(value.args)!=1:raise ValueError('unknown promoted local')
                if value.args[0]=='downcount':
                    if not function.dc_local:raise ValueError('unknown promoted local')
                    if value.type!=Type.I64:raise ValueError('downcount local type must be I64')
                elif value.args[0] not in slots:raise ValueError('unknown promoted local')
                elif value.type!=slot_type(value.args[0]):
                    raise ValueError('promoted local type must be '+slot_type(value.args[0]).name)
            for arg in value.args:
                if isinstance(arg,(Expr,Value)):expression(arg,available)
    def nodes(rows,available):
        for node in rows:
            if node.op=='temp_write':
                if len(node.args)!=2 or not isinstance(node.args[1], (Expr, Value)) or node.result is not None:
                    raise ValueError('invalid temporary write')
                temporary(node.args[0], node.args[1].type)
            if node.op=='local_write':
                if len(node.args)!=2 or node.args[0] not in slots:raise ValueError('unknown promoted local write')
                if not isinstance(node.args[1],(Expr,Value)) or node.args[1].type!=slot_type(node.args[0]):
                    raise ValueError('promoted local write type must be '+slot_type(node.args[0]).name)
                if node.args[0] not in written:raise ValueError('local write is missing from written promoted slots')
                if node.result is not None:raise ValueError('local write cannot define an SSA value')
            if node.op in ('state_flush','state_reload'):
                if len(node.args)!=1 or not isinstance(node.args[0],tuple):raise ValueError('invalid state transfer')
                allowed=set(slots)|({'downcount'} if function.dc_local else set())
                if len(set(node.args[0]))!=len(node.args[0]) or any(slot not in allowed for slot in node.args[0]):
                    raise ValueError('unknown local in state transfer')
                if node.result is not None:raise ValueError('state transfer cannot define an SSA value')
            if node.op=="if":
                expression(node.args[0],available)
                nodes(node.args[1],set(available));nodes(node.args[2],set(available))
            else:
                for arg in node.args:
                    if isinstance(arg,(Expr,Value)):expression(arg,available)
                    elif isinstance(arg,tuple):
                        for item in arg:
                            if isinstance(item,(Expr,Value)):expression(item,available)
                if node.op=="call" and effects is not None:effects.lookup(node.args[0])
                if node.op=='call' and node.args[0].startswith(('nimbus_mem_read','nimbus_mem_write')):
                    if node.memory is None:raise ValueError('memory call has no access description')
                    if node.memory.width not in (8,16,32,64):raise ValueError('invalid memory width')
                    if node.memory.direction not in ('read','write'):raise ValueError('invalid memory direction')
                if node.op=="jump" and node.args[0] not in addresses:raise ValueError("jump outside function")
            if node.result:
                if node.result in available:raise ValueError("duplicate SSA definition")
                available.add(node.result)
    for row in function.instructions:nodes(row.nodes,set())
