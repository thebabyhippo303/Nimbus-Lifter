# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Function-start evidence from executable structure; every text byte stays tiled.

The seed ordering comes from K3. No external signatures or generated C are read.
An uncertain boundary remains a dispatcher boundary, with arbitrary word entries.
"""
from bisect import bisect_right
from collections import Counter
from dataclasses import dataclass
import struct
from .decode import decode
from .ranges import FunctionRange,validate


@dataclass(frozen=True)
class Discovery:
    ranges: tuple
    evidence: dict

    def report(self,truth=()):
        starts={r.start for r in self.ranges};known={r.start for r in truth}
        report={'functions':len(starts),'text_bytes':sum(r.end-r.start for r in self.ranges),
                'seed_reasons':dict(Counter(reason for address in starts for reason in self.evidence[address]['reasons'])),
                'starts':{f'{a:08X}':self.evidence[a] for a in sorted(starts)}}
        if known:
            matches=starts&known
            report['truth']={'starts':len(known),'matches':len(matches),'precision':len(matches)/len(starts),
                             'recall':len(matches)/len(known),'extra':sorted(f'{a:08X}' for a in starts-known),
                             'missing':sorted(f'{a:08X}' for a in known-starts)}
        return report


def discover(image,threshold=40):
    if not 1<=threshold<=100:raise ValueError('discovery threshold must be 1..100')
    instructions={}
    for section in image.text:
        for index,(word,) in enumerate(struct.iter_unpack('>I',section.data)):
            address=section.address+4*index;instructions[address]=decode(word,address)
    if not instructions:raise ValueError('no executable sections')
    evidence={}
    def seed(address,score,reason,required=False):
        if address not in instructions:return
        ins=instructions[address]
        if not required and (ins.embedded or ins.name=='unknown'):return
        item=evidence.setdefault(address,{'score':0,'reasons':[]})
        item['score']=max(item['score'],score)
        if reason not in item['reasons']:item['reasons'].append(reason)
    def in_text(address):return address in instructions
    def starts_clean(address):
        if any(s.address==address for s in image.text):return True
        previous=instructions.get(address-4)
        # The architectural nop is used to align exception/return stubs too.
        # It is padding evidence only when the preceding boundary is clean.
        while previous is not None and previous.word==0x60000000:
            address-=4
            if any(s.address==address for s in image.text):return True
            previous=instructions.get(address-4)
        if previous is None:return True
        return (previous.word==0 or previous.embedded or previous.name in ('b','bclr','bcctr','rfi'))

    for section in image.text:seed(section.address,100,'section',True)
    seed(image.entry,100,'entry',True)
    for ins in instructions.values():
        if ins.name in ('b','bc') and ins.link:seed(ins.target,90,'linked_branch')
    strong=sorted(a for a,item in evidence.items() if item['score']>=90)

    # Small, bounded GPR constant facts find lis/addi, lis/ori and nearby
    # address construction without carrying values across control-flow edges.
    def gpr_writes(ins):
        family=ins.spec.family;name=ins.name;written=set()
        if family in ('immediate','arithmetic','multiply'):
            written.add(ins.d)
        elif family in ('logical_imm','logical','shift','rotate'):
            written.add(ins.a)
        elif family=='memory':
            if name=='lmw':written.update(range(ins.d,32))
            elif name.startswith('l'):written.add(ins.d)
        elif family=='memory_special':
            if name=='lwarx':written.add(ins.d)
            elif name=='lswi':written.update((ins.d+i)%32 for i in range(((ins.b or 32)+3)//4))
            elif name=='lswx':written.update(range(32))
        elif name in ('mfcr','mfmsr','mfspr','mftb','mfsr','mfsrin','eciwx'):
            written.add(ins.d)
        if family in ('memory','float_memory','quantized') and name.endswith(('u','ux')):
            written.add(ins.a)
        return written
    constants={};loaded_tables={};pending_tables=[];jump_table_words=set();jump_targets={}
    pointer_candidates=[]
    # A branch target may also be reached without executing its linear
    # predecessor, so predecessor facts are insufficient at that entry.
    fact_entries={section.address for section in image.text}|{image.entry}
    fact_entries.update(ins.target for ins in instructions.values() if ins.name in ('b','bc'))

    def read_jump_table(base, branch_address):
        if base is None:return ()
        # Tables live in initialized data, never infer them from arbitrary text.
        if not any(not section.executable and section.address<=base<section.end
                   for section in image.sections):return ()
        branch_section=next((section for section in image.text
                             if section.address<=branch_address<section.end),None)
        if branch_section is None:return ()
        # Function-pointer arrays and virtual-call tables can point elsewhere
        # in this text section. A local switch stays inside its enclosing
        # interval established by section/entry/direct-call evidence.
        pos=bisect_right(strong,branch_address)-1
        begin=max(branch_section.address,strong[pos] if pos>=0 else branch_section.address)
        end=min(branch_section.end,strong[pos+1] if pos+1<len(strong) else branch_section.end)
        values=[];locations=[]
        for index in range(256):
            at=base+4*index
            try:value=int.from_bytes(image.read(at,4),'big')
            except ValueError:break
            if value not in instructions or not begin<=value<end:
                break
            values.append(value);locations.append(at)
        if len(values)<2:return ()
        jump_table_words.update(locations)
        return tuple(dict.fromkeys(values))

    for address in sorted(instructions):
        ins=instructions[address]
        if address in fact_entries:
            constants.clear();loaded_tables.clear();pending_tables.clear()
        for register,(value,origin) in tuple(constants.items()):
            if address-origin>32:constants.pop(register,None)
        for register,(_,origin) in tuple(loaded_tables.items()):
            if address-origin>32:loaded_tables.pop(register,None)
        if ins.end_block or ins.embedded:
            constants.clear();loaded_tables.clear()
            if ins.name!='bcctr':pending_tables.clear()
        next_constant=None;next_table=None
        if ins.name in ('addi','addis') and (ins.a==0 or ins.a in constants):
            base=0 if ins.a==0 else constants[ins.a][0]
            immediate=ins.imm<<(16 if ins.name=='addis' else 0)
            next_constant=(ins.d,(base+immediate)&0xFFFFFFFF)
        elif ins.name in ('ori','oris') and ins.d in constants:
            immediate=ins.uimm<<(16 if ins.name=='oris' else 0)
            next_constant=(ins.a,constants[ins.d][0]|immediate)
        elif ins.name in ('lwzx','lwzux') and (ins.a in constants or ins.a==0 and ins.name=='lwzx'):
            base=0 if ins.a==0 and ins.name=='lwzx' else constants[ins.a][0]
            if ins.name!='lwzux' or ins.d!=ins.a:next_table=(ins.d,base)
        elif ins.name=='lwz' and (ins.a==0 or ins.a in constants):
            base=0 if ins.a==0 else constants[ins.a][0]
            next_table=(ins.d,(base+ins.imm)&0xFFFFFFFF)
        elif ins.name=='mtspr' and ins.spr==9:
            pending_tables[:]=[loaded_tables[ins.d]] if ins.d in loaded_tables else []
        elif ins.name=='bcctr':
            # bctrl invokes a callee; its function table is not a local CFG
            # switch and must remain available as data-pointer seed evidence.
            if not ins.link:
                for base,_ in pending_tables:
                    targets=read_jump_table(base,address)
                    if targets:jump_targets[address]=targets
            pending_tables.clear()
        # Read inputs before invalidating writes, including a source/destination
        # alias. Every GPR write invalidates both kinds of prior fact.
        for register in gpr_writes(ins):
            constants.pop(register,None);loaded_tables.pop(register,None)
        if next_constant is not None:
            register,value=next_constant;constants[register]=(value,address)
            if ins.name!='addis':pointer_candidates.append((value,address))
        if next_table is not None:
            register,base=next_table;loaded_tables[register]=(base,address)

    for target,address in pointer_candidates:
        if target not in jump_table_words and starts_clean(target):
            seed(target,60,'code_pointer')

    # A direct branch is a tail candidate only at a clean code entry. Branches
    # into ordinary blocks remain part of the caller's reachable CFG.
    for ins in instructions.values():
        if ins.name=='b' and not ins.link and in_text(ins.target) and starts_clean(ins.target):
            pos=bisect_right(strong,ins.address)-1
            begin=strong[max(pos,0)];end=strong[pos+1] if pos+1<len(strong) else 1<<32
            if not begin<=ins.target<end:seed(ins.target,70,'tail_branch')

    for section in image.sections:
        if section.executable:continue
        for offset in range((-section.address)&3,len(section.data)-3,4):
            table_address=section.address+offset
            if table_address not in jump_table_words:
                target=int.from_bytes(section.data[offset:offset+4],'big')
                if starts_clean(target):seed(target,50,'data_pointer')

    def reachable(start,limit):
        reached=set();todo=[start]
        while todo:
            address=todo.pop()
            if address in reached or not start<=address<limit or address not in instructions:continue
            reached.add(address);ins=instructions[address];next_address=address+4
            def add(target):
                if target is not None and start<=target<limit and target not in reached:todo.append(target)
            if ins.name=='b':
                if ins.link:add(next_address)
                elif ins.target in instructions:add(ins.target)
                continue
            if ins.name=='bc':
                if ins.link:
                    add(next_address)
                else:
                    bo=(ins.word>>21)&31
                    if ins.target in instructions:add(ins.target)
                    if (bo&0x14)!=0x14:add(next_address)
                continue
            if ins.name=='bclr':
                if ins.link or ((ins.word>>21)&0x14)!=0x14:add(next_address)
                continue
            if ins.name=='bcctr':
                if not ins.link:
                    for target in jump_targets.get(address,()):add(target)
                if ins.link or ((ins.word>>21)&0x14)!=0x14:add(next_address)
                continue
            if ins.name=='rfi':continue
            add(next_address)
        return reached

    # Find one boundary after a whole reachable region, rather than after every
    # return. Conditional arms, local branches and switch-table targets extend
    # the region before its next unreachable code is considered a new function.
    if threshold<=40:
        for section in image.text:
            starts=sorted(a for a,item in evidence.items()
                          if section.address<=a<section.end and item['score']>=threshold)
            index=0
            while index<len(starts):
                start=starts[index]
                limit=starts[index+1] if index+1<len(starts) else section.end
                reached=reachable(start,limit)
                if not reached:
                    index+=1;continue
                cursor=max(reached)+4
                while cursor<limit:
                    ins=instructions[cursor]
                    if ins.word in (0,0x60000000) or ins.embedded:cursor+=4;continue
                    break
                if cursor<limit and cursor not in evidence and cursor not in jump_table_words:
                    seed(cursor,40,'after_terminator')
                    starts.insert(index+1,cursor)
                    # Process the newly inferred entry up to the next known seed.
                    index+=1
                else:index+=1

    result=[]
    for section in image.text:
        starts=sorted(a for a,item in evidence.items() if section.address<=a<section.end and item['score']>=threshold)
        for index,start in enumerate(starts):
            result.append(FunctionRange(start,starts[index+1] if index+1<len(starts) else section.end,'','discovered'))
    return Discovery(validate(result,image),evidence)
