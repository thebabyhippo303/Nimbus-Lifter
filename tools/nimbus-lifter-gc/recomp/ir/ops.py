# Copyright (c) 2026 The Nimbus Project. All rights reserved.
from dataclasses import dataclass, field
from enum import Enum


class Type(Enum):
    U32="u32"
    U64="u64"
    I32="s32"
    I64="s64"
    F64="f64"
    F32="f32"
    BOOL="bool"


@dataclass(frozen=True)
class Expr:
    op: str
    args: tuple
    type: Type = Type.U32


@dataclass(frozen=True)
class Value:
    number: int
    type: Type


@dataclass(frozen=True)
class MemoryAccess:
    width: int
    direction: str
    address_class: str = 'unknown'
    # Accessors return unsigned bits; sign extension is a separate value operation.
    signed: bool = False


@dataclass(frozen=True)
class Node:
    op: str
    args: tuple
    result: Value | None = None
    memory: MemoryAccess | None = None
    # The IR pass that last produced this operation, independent of C spelling.
    producer: str = "raw"


@dataclass
class InstructionIR:
    instruction: object
    nodes: list[Node] = field(default_factory=list)
    cost: int = 0
    materialize_pc: bool = True
    block: int | None = None
    producer: str = "raw"


@dataclass
class Function:
    range: object
    instructions: list[InstructionIR]
    return_points: tuple[int,...]
    loops: frozenset[int]
    budget: int = 256
    cycle_regions: tuple[tuple[int,int],...] = ()
    # Mutable GPR locals live for one C invocation, across all instruction labels.
    promoted_slots: tuple[str,...] = ()
    # Only these locals can diverge from CPU state through a local_write.
    written_slots: tuple[str,...] = ()
    # Attribution for local initialization and implicit printer exit transfers.
    promotion_producer: str = "promote"
    # P5: keep cpu->downcount in an s64 local for one C invocation (C4 rule).
    dc_local: bool = False
    # Full P3: locals start in MEM; each external/resume entry loads its live set.
    entry_reload: dict[int,tuple[str,...]] | None = None
    # Full P3 places DIRTY spills on explicit IR edges/observation points.
    explicit_state_flushes: bool = False
    # Share external-entry loads once per invocation rather than per pc case.
    entry_load_all: bool = False
    # Internal function-lifetime temporaries; zero initialized at every invocation.
    temp_types: tuple[Type, ...] = ()


def const(value, type=Type.U32): return Expr("constant",(value,),type)
def expr(op,*args,type=Type.U32): return Expr(op,tuple(args),type)


class Builder:
    def __init__(self, nodes=None):
        self.nodes = [] if nodes is None else nodes
        self.counter = 0

    def let(self, value):
        result = Value(self.counter,value.type)
        self.counter += 1
        self.nodes.append(Node("let",(value,),result))
        return result

    def read(self, slot, type=Type.U32): return self.let(expr("state",slot,type=type))
    def write(self, slot, value): self.nodes.append(Node("write",(slot,value)))
    def call(self, name, *args, type=None):
        result = None
        if type:
            result=Value(self.counter,type); self.counter+=1
        memory=None
        if name.startswith(('nimbus_mem_read','nimbus_mem_write',
                            'nimbus_ppc_mem_read','nimbus_ppc_mem_write')):
            import re
            match=re.search(r'mem_(read|write)(8|16|32|64)',name)
            if match:memory=MemoryAccess(int(match[2]),match[1])
        self.nodes.append(Node("call",(name,tuple(args)),result,memory))
        return result
    def allocate(self, type):
        result=Value(self.counter,type); self.counter+=1
        self.nodes.append(Node("allocate",(),result))
        return result
    def condition(self, condition, then, otherwise=()):
        self.nodes.append(Node("if",(condition,tuple(then),tuple(otherwise))))
    def stop(self): self.nodes.append(Node("return",()))
    def jump(self, address): self.nodes.append(Node("jump",(address,)))
