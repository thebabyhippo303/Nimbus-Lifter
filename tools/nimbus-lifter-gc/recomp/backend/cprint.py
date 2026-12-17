# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Print generic typed IR. Opcode selection belongs exclusively to the lifter."""
from ..ir.ops import Expr,Value,Type
from ..ir.slots import slot_type
from .. import VERSION
from ..profile import node_class

FIELDS={"xer:so":("xer",31,1),"xer:ov":("xer",30,1),"xer:ca":("xer",29,1),
        "xer:count":("xer",0,127)} | {f"cr:{i}":("cr",28-4*i,15) for i in range(8)}


def state(slot):
    if slot in FIELDS:
        field,shift,mask=FIELDS[slot]
        return f"((cpu->{field} >> {shift}) & {mask}u)"
    return f"cpu->{slot}"


def local(slot):return 'n_'+slot.replace('[','_').replace(']','').replace(':','_')


def expression(value):
    if isinstance(value,Value):return f"v{value.number}"
    if not isinstance(value,Expr):raise TypeError(f"not an IR expression: {value!r}")
    op,a=value.op,value.args
    if op=="constant":
        v=a[0]
        if value.type==Type.BOOL:return "true" if v else "false"
        if value.type in (Type.F32,Type.F64):return repr(float(v))
        if value.type==Type.U32:return f"0x{int(v)&0xFFFFFFFF:X}u"
        if value.type==Type.U64:return f"0x{int(v)&0xFFFFFFFFFFFFFFFF:X}ull"
        return f"({int(v)}{'ll' if value.type==Type.I64 else ''})"
    if op=="temp":return f"n_temp_{a[0]}"
    if op=="state":return state(a[0])
    if op=="local":return local(a[0])
    if op=="array_state":return f"cpu->{a[0]}[{expression(a[1])}]"
    if op=="helper":return f"{a[0]}({', '.join(expression(x) for x in a[1:])})"
    if op=="cast":return f"(({value.type.value})({expression(a[0])}))"
    if op=="select":return f"({expression(a[0])} ? {expression(a[1])} : {expression(a[2])})"
    if op=="address":return f"&{expression(a[0])}"
    if op in ("!","~"):return f"({op}{expression(a[0])})"
    if op not in ("+","-","*","/","%","<<",">>","&","|","^","==","!=","<",">","<=",">=","&&","||"):
        raise ValueError(f"unknown IR expression {op}")
    return f"({expression(a[0])} {op} {expression(a[1])})"


class Printer:
    def __init__(self,promoted_slots=(),written_slots=(),promotion_producer="promote",dc_local=False,explicit_state_flushes=False):
        self.lines=[];self.indent=0;self.mapping=[];self.metadata={}
        self.promoted_slots=promoted_slots;self.written_slots=written_slots
        self.promotion_producer=promotion_producer;self.dc_local=dc_local
        self.explicit_state_flushes=explicit_state_flushes
    @property
    def dc(self):return 'n_downcount' if self.dc_local else 'cpu->downcount'
    def line(self,text="",**metadata):
        self.lines.append("    "*self.indent+text)
        current={**self.metadata,**metadata}
        number=len(self.lines)
        if self.mapping and {k:v for k,v in self.mapping[-1].items() if k not in ('line','line_end')}==current:
            self.mapping[-1]['line_end']=number
        else:self.mapping.append({**current,'line':number,'line_end':number})
    def write(self,slot,value):
        value=expression(value)
        if slot in FIELDS:
            field,shift,mask=FIELDS[slot]
            self.line(f"cpu->{field} = (cpu->{field} & 0x{~(mask<<shift)&0xFFFFFFFF:08X}u) | (((u32)({value}) & {mask}u) << {shift});")
        else:self.line(f"cpu->{slot} = {value};")
    def transfer(self,operation,slots):
        for slot in slots:
            if operation=='state_flush' and slot in FIELDS:
                # A split field has no lvalue; flushing is the field write.
                field,shift,mask=FIELDS[slot]
                self.line(f"cpu->{field} = (cpu->{field} & 0x{~(mask<<shift)&0xFFFFFFFF:08X}u) | (((u32)({local(slot)}) & {mask}u) << {shift});",
                          ir_op=operation,op_class='state',producer=self.promotion_producer,memory=None)
                continue
            target,value=(state(slot),local(slot)) if operation=='state_flush' else (local(slot),state(slot))
            self.line(f'{target} = {value};',ir_op=operation,op_class='state',
                      producer='dcpromote' if slot=='downcount' else self.promotion_producer,memory=None)
    def return_(self):
        if not self.explicit_state_flushes:self.transfer('state_flush',self.written_slots)
        # C4: downcount is exact at every function exit.
        if self.dc_local:self.transfer('state_flush',('downcount',))
        self.line('return;')
    def default_return(self):
        if (not self.written_slots or self.explicit_state_flushes) and not self.dc_local:self.line('default: return;');return
        self.line('default:');self.indent+=1;self.return_();self.indent-=1
    def nodes(self,nodes):
        previous=self.metadata.copy()
        for node in nodes:
            memory=None if node.memory is None else {
                'width':node.memory.width,'direction':node.memory.direction,
                'address_class':node.memory.address_class,'signed':node.memory.signed}
            self.metadata={**previous,'ir_op':node.op,'op_class':node_class(node),'producer':node.producer,'memory':memory}
            op,a=node.op,node.args
            if op=="let":self.line(f"const {node.result.type.value} {expression(node.result)} = {expression(a[0])};")
            elif op=="allocate":self.line(f"{node.result.type.value} {expression(node.result)};")
            elif op=="temp_write":self.line(f"n_temp_{a[0]} = {expression(a[1])};")
            elif op=="write":self.write(*a)
            elif op=="local_write":
                # Split-field locals keep the field width, as a state write would.
                if a[0] in FIELDS:self.line(f'{local(a[0])} = ((u32)({expression(a[1])}) & {FIELDS[a[0]][2]}u);')
                else:self.line(f'{local(a[0])} = {expression(a[1])};')
            elif op in ('state_flush','state_reload'):self.transfer(op,a[0])
            elif op=="array_write":self.line(f"cpu->{a[0]}[{expression(a[1])}] = {expression(a[2])};")
            elif op=="call":
                name,args=a
                values=[] if name=="nimbus_ppc_memory_fence" else ["cpu"]
                values.extend(expression(x) for x in args)
                prefix=f"const {node.result.type.value} {expression(node.result)} = " if node.result else ""
                self.line(f"{prefix}{name}({', '.join(values)});")
            elif op=="if":
                self.line(f"if ({expression(a[0])}) {{");self.indent+=1;self.nodes(a[1]);self.indent-=1
                if a[2]:
                    self.line("} else {");self.indent+=1;self.nodes(a[2]);self.indent-=1
                self.line("}")
            elif op=="return":self.return_()
            elif op=="jump":self.line(f"goto n_{a[0]:08X};")
            elif op=="resume":self.line("goto n_resume;")
            elif op=="observe_indirect":
                self.line(f"if ((u32)({expression(a[0])} - 0x{a[2]:08X}u) > 0x{a[3]-a[2]:X}u) NIMBUS_TEST_INDIRECT({expression(a[0])}, {expression(a[1])});")
            else:raise ValueError(f"unknown IR node {op}")
        self.metadata=previous


def emit(function, option_hash, symbol=None, *, printer_factory=Printer, include_header=True, linkage=''):
    if linkage not in ('', 'static'):raise ValueError('unsupported function linkage')
    p=printer_factory(function.promoted_slots,function.written_slots,function.promotion_producer,function.dc_local,function.explicit_state_flushes);r=function.range;symbol=symbol or r.symbol
    base={'source':f'funcs/{r.symbol}.c','function':r.symbol,'symbol':symbol,
          'address':None,'block':None,'block_cost':0,'opcode':None,
          'ir_op':'bookkeeping','op_class':'bookkeeping','producer':'raw','memory':None}
    p.metadata=base.copy()
    p.line(f"/* Nimbus {VERSION}; options {option_hash}. Independently emitted from guest instructions. */")
    if include_header:p.line('#include "../generated.h"')
    p.line(f"{linkage+' ' if linkage else ''}void {symbol}(NimbusCPU *cpu) {{");p.indent=1
    for index,type in enumerate(function.temp_types):
        p.line(f"{type.value} n_temp_{index} = 0;",ir_op="temp_init",op_class="value",producer="cprun")
    for slot in function.promoted_slots:
        initial=f' = {state(slot)}' if function.entry_reload is None or function.entry_load_all else ''
        p.line(f'{slot_type(slot).value} {local(slot)}{initial};',ir_op='local_init',op_class='state',producer=p.promotion_producer)
    if function.dc_local:
        p.line('s64 n_downcount = cpu->downcount;',ir_op='local_init',op_class='downcount',producer='dcpromote')
    for head,_ in function.cycle_regions:p.line(f"bool n_cycle_{head:08X} = false;")
    p.line("switch (cpu->pc) {");p.indent+=1
    for row in function.instructions:
        address=row.instruction.address
        if function.entry_reload is None or function.entry_load_all:
            p.line(f"case 0x{address:08X}u: goto n_{address:08X};",address=f'{address:08X}',
                   block=f'{row.block or r.start:08X}',opcode=row.instruction.name,ir_op='entry',op_class='dispatch')
        else:
            p.line(f'case 0x{address:08X}u:',address=f'{address:08X}',ir_op='entry',op_class='dispatch')
            p.indent+=1;p.transfer('state_reload',function.entry_reload[address])
            p.line(f'goto n_{address:08X};');p.indent-=1
    p.default_return();p.indent-=1;p.line("}")
    for row in function.instructions:
        i=row.instruction
        p.metadata={**base,'address':f'{i.address:08X}','block':f'{row.block or r.start:08X}',
                    'block_cost':row.cost,'opcode':i.name,'producer':row.producer}
        p.line(f"n_{i.address:08X}: {{")
        p.indent+=1
        p.line(f"/* @nimbus pc={i.address:08X} word={i.word:08X} op={i.name} */")
        region=next(((head,last) for head,last in function.cycle_regions if head<=i.address<=last),None)
        if region and i.address==region[0]:p.line(f"n_cycle_{region[0]:08X} = true;",ir_op='cycle_region',op_class='downcount')
        if row.materialize_pc:p.line(f"cpu->pc = 0x{i.address:08X}u;",ir_op='materialize_pc',op_class='branch')
        if row.cost:
            guard=f"if (!n_cycle_{region[0]:08X}) " if region and i.address!=region[0] else ""
            p.line(f"{guard}{p.dc} -= {row.cost};",ir_op='charge_cycles',op_class='downcount',producer='dcpromote' if p.dc_local else 'raw')
        p.nodes(row.nodes)
        if region and i.address==region[1]:
            p.line(f"if (n_cycle_{region[0]:08X}) cpu->pc = 0x{(i.address+4)&0xFFFFFFFF:08X}u;",ir_op='materialize_pc',op_class='branch')
            p.line(f"n_cycle_{region[0]:08X} = false;",ir_op='cycle_region',op_class='downcount')
        p.indent-=1;p.line("}")
    p.metadata=base.copy()
    p.line(f"cpu->pc = 0x{r.end&0xFFFFFFFF:08X}u;",ir_op='materialize_pc',op_class='branch')
    if not p.explicit_state_flushes:p.transfer('state_flush',p.written_slots)
    if p.dc_local:p.transfer('state_flush',('downcount',))
    p.line("return;",ir_op='return',op_class='branch')
    if function.return_points and any(row.instruction.name=="bclr" for row in function.instructions):
        p.metadata={**base,'ir_op':'resume','op_class':'dispatch'}
        p.line("n_resume:")
        if p.written_slots or p.dc_local:
            p.line(f"if ({p.dc} <= -{function.budget}) {{",ir_op='budget_check',op_class='downcount')
            p.indent+=1;p.return_();p.indent-=1;p.line('}')
        else:p.line(f"if ({p.dc} <= -{function.budget}) return;",ir_op='budget_check',op_class='downcount')
        p.line("switch (cpu->pc) {");p.indent+=1
        for address in function.return_points:
            if function.entry_reload is None:p.line(f"case 0x{address:08X}u: goto n_{address:08X};")
            else:
                p.line(f'case 0x{address:08X}u:');p.indent+=1
                p.transfer('state_reload',function.entry_reload[address])
                p.line(f'goto n_{address:08X};');p.indent-=1
        p.default_return();p.indent-=1;p.line("}")
    p.indent=0;p.line("}")
    return "\n".join(p.lines)+"\n",p.mapping
