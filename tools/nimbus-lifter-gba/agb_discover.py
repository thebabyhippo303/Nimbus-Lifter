#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Static ARMv4T ROM discovery. Emit recompiler coverage records and an audit.

Requires capstone 5. Seed reset, explicit --entry, trace entry addresses (not
trace opcodes), and aligned ROM pointer tables. Follow direct control flow and
literal-loaded BX/PC targets. Pointer scans are candidates, never completeness
proof. Unresolved indirect exits remain explicit in the JSON audit.
RAM code remains trace/manifest evidence: this tool never invents RAM bytes.
"""
import argparse, collections, json, struct, hashlib
from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM, CS_MODE_THUMB, CS_MODE_LITTLE_ENDIAN
from capstone.arm import ARM_OP_IMM, ARM_OP_REG, ARM_OP_MEM, ARM_REG_PC
BASE=0x08000000
RULE_KINDS={'callbacks','leaf-callbacks','tables','pointers','leaf-pointers','switches','lr-returns'}

def discover(rom, seeds=(), pointer_scan=True, limit=2000000, mappings=(), code_ranges=(), tagged=(), emittable=None, state=None):
    decoders=[Cs(CS_ARCH_ARM,CS_MODE_ARM|CS_MODE_LITTLE_ENDIAN),Cs(CS_ARCH_ARM,CS_MODE_THUMB|CS_MODE_LITTLE_ENDIAN)]
    for d in decoders:d.detail=True
    queue=collections.deque(); records={}; provenance=collections.defaultdict(set); unresolved={}; literals=set();excluded_edges=[];excluded_pointer_targets=[]
    # Flows that only a rule seed reaches (tagged) record an instruction only when the emitter takes it (emittable), so a wrong candidate
    # cannot fail a build; untagged flows are as before. A flow reached from both is an untagged flow.
    rule_only=set(); nonrule=set(); rule_stops=[]; current_rule=[False]
    # state (the rule-seed loop): a dict that keeps this walk; a later call with the same dict continues it from the new tagged seeds
    # only, instead of walking the whole ROM again. Without state: as before.
    resume=state is not None and 'records' in state
    if resume:
        records,provenance,unresolved,literals=state['records'],state['provenance'],state['unresolved'],state['literals']
        excluded_edges,excluded_pointer_targets,rule_only,nonrule,rule_stops=state['excluded_edges'],state['excluded_pointer_targets'],state['rule_only'],state['nonrule'],state['rule_stops']
    def canonical(at):
        if 0x08000000<=at<0x0e000000:return BASE+(at&0x1ffffff)
        return at
    def read_image(at,size):
        at=canonical(at)
        for base,data in reversed(mappings):
            if base<=at and at+size<=base+len(data):return data[at-base:at-base+size]
        if BASE<=at and at+size<=BASE+len(rom):return rom[at-BASE:at-BASE+size]
        return None
    def executable(at,size):
        at=canonical(at)
        if code_ranges:
            if any(lo<=at and at+size<=hi for lo,hi in code_ranges):return True
            return any(base<=at and at+size<=base+len(data) for base,data in mappings)
        return read_image(at,size) is not None
    def seed(at,t,reason):
        at=canonical(at)&~(1 if t else 3)
        if read_image(at,2 if t else 4) is not None and executable(at,2 if t else 4):
            key=(at,t);provenance[key].add(reason)
            rule=reason.startswith(('literal-callback:','leaf-callback:','callback-table:','rom-pointer:','rom-leaf-pointer:','switch:','lr-return:')) or (reason.startswith('edge:') and current_rule[0])
            if rule:
                if key not in nonrule:rule_only.add(key)
            else:nonrule.add(key);rule_only.discard(key)
            if key not in records:queue.append(key)
        elif reason.startswith('edge:') or reason=='explicit/trace':excluded_edges.append({'address':'%08x'%at,'thumb':t,'reason':reason})
    if not resume:
        seed(BASE,0,'reset')
        for at,t in seeds:seed(at,t,'explicit/trace')
    for at,t,reason in tagged:seed(at,t,reason)
    if pointer_scan and not resume:
        # A single pointer may be data. Require two consecutive code-shaped
        # pointers and retain the table location in the audit for review.
        run=[]
        for off in range(0,len(rom)-3,4):
            value=struct.unpack_from('<I',rom,off)[0];target=canonical(value&~1)
            if read_image(target,2 if value&1 else 4) is not None and ((value&1) or not(value&3)):
                run.append((off,value))
            else:
                if len(run)>=2:
                    for pos,v in run:
                        if executable(v&~1,2 if v&1 else 4):seed(v&~1,v&1,'pointer-table:%08x'%(BASE+pos))
                        else:excluded_pointer_targets.append({'table_word':'%08x'%(BASE+pos),'value':'%08x'%v})
                run=[]
        if len(run)>=2:
            for pos,v in run:
                if executable(v&~1,2 if v&1 else 4):seed(v&~1,v&1,'pointer-table:%08x'%(BASE+pos))
                else:excluded_pointer_targets.append({'table_word':'%08x'%(BASE+pos),'value':'%08x'%v})
    while queue:
        at,t=queue.popleft(); constants={}; current_rule[0]=(at,t) in rule_only and emittable is not None
        while (at,t) not in records:
            code=read_image(at,4) or read_image(at,2 if t else 4)
            if code is None or not executable(at,2 if t else 4):break
            ins=next(decoders[t].disasm(code,at,count=1),None)
            if not ins or not executable(at,ins.size):break
            # GBA has ARMv4T only: reject ARMv5+ Capstone acceptance.
            if ins.mnemonic.split('.')[0] in ('blx','clz','bkpt','pld') or ins.mnemonic.startswith(('v','q')):break
            # ARMv4T Thumb has one 4-byte form, the BL pair (0xF000-0xF7FF then 0xF800-0xFFFF); Capstone decodes Thumb-2 too. A trace seeds each
            # BL half (ARMv4T runs them as two instructions), and a lone LOW half (0xF800-0xFFFF) read as the start of a Thumb-2 instruction swallowed
            # the next instruction and walked on into literal data (2.4 REIGAN: BZME01 0x080720f6 'fefe bd10' -> 'cbnz' at 0x080720fc). The low half
            # alone is in the trace's records, so the walk stops there. (A high half followed by a non-low half is left as before: changing it moved
            # 150 AZLE01 records, a separate question.)
            if t and ins.size==4 and int.from_bytes(code[0:2],'little')>=0xf800:break
            if len(records)>=limit:raise RuntimeError('instruction limit reached; audit incomplete')
            opcode=int.from_bytes(code[:2 if t else 4],'little')
            if current_rule[0] and (not emittable(at,t,opcode) or (t and ins.size==4 and not emittable(at+2,t,int.from_bytes(code[2:4],'little')))):rule_stops.append({'address':'%08x'%at,'thumb':t,'opcode':'%0*x'%(4 if t else 8,opcode)});break
            records[(at,t)]=opcode
            if t and ins.size==4:
                records[(at+2,t)]=int.from_bytes(code[2:4],'little')
            ops=ins.operands;m=ins.mnemonic;following=at+ins.size
            target=None;indirect=False;stop=False
            # Direct B/BL include conditional suffixes; Capstone's jump groups
            # cover BX, while calls are classified separately.
            is_call=ins.group(2);is_jump=ins.group(1)
            if (is_call or is_jump) and ops:
                if ops[0].type==ARM_OP_IMM:target=(ops[0].imm,t)
                elif ops[0].type==ARM_OP_REG:
                    v=(at+(4 if t else 8)) if ops[0].reg==ARM_REG_PC else constants.get(ops[0].reg)
                    if v is not None:target=(v&~1,v&1)
                    else:indirect=True
                stop=not is_call and (m in ('b','bx') or m.startswith('bx'))
            # Literal pools feed constant-register branch veneers and tables.
            if m.startswith('ldr') and len(ops)>1 and ops[0].type==ARM_OP_REG and ops[1].type==ARM_OP_MEM:
                mem=ops[1].mem
                if m=='ldr' and mem.base==ARM_REG_PC and not mem.index:
                    loc=((at+(4 if t else 8))&~3)+mem.disp; literal=read_image(loc,4)
                    if literal is not None:
                        value=struct.unpack('<I',literal)[0];literals.add(loc)
                        constants[ops[0].reg]=value
                        if ops[0].reg==ARM_REG_PC:target=(value&~3,0);stop=True
                    else:
                        constants.pop(ops[0].reg,None)
                        if ops[0].reg==ARM_REG_PC:indirect=True;stop=True
                else:
                    constants.pop(ops[0].reg,None)
                    if ops[0].reg==ARM_REG_PC:indirect=True;stop=True
            elif m.startswith('mov') and len(ops)>1 and ops[0].type==ARM_OP_REG:
                if ops[1].type==ARM_OP_IMM:constants[ops[0].reg]=ops[1].imm
                elif ops[1].type==ARM_OP_REG and ops[1].reg in constants:constants[ops[0].reg]=constants[ops[1].reg]
                else:constants.pop(ops[0].reg,None)
                if ops[0].reg==ARM_REG_PC:
                    v=constants.get(ARM_REG_PC)
                    if v is not None:target=(v,t)
                    else:indirect=True
                    stop=True
            else:
                try:
                    _,written=ins.regs_access()
                    for reg in written:constants.pop(reg,None)
                    if ARM_REG_PC in written and not(is_jump or is_call):indirect=True;stop=True
                except Exception:pass
            if target:seed(*target,'edge:%08x'%at)
            if indirect:unresolved[(at,t)]=m+' '+ins.op_str
            if m.startswith('pop') and 'pc' in ins.op_str:stop=True
            if m.startswith('swi') or m.startswith('svc'):constants.clear()
            if stop:break
            if is_call:constants.clear()
            at=following
    if state is not None:state.update(records=records,provenance=provenance,unresolved=unresolved,literals=literals,excluded_edges=excluded_edges,
        excluded_pointer_targets=excluded_pointer_targets,rule_only=rule_only,nonrule=nonrule,rule_stops=rule_stops)
    return records,{'instructions':len(records),'executable_ranges':[['%08x'%lo,'%08x'%hi] for lo,hi in code_ranges],'excluded_edges':excluded_edges,'excluded_pointer_targets':excluded_pointer_targets,'unresolved_indirect':[{'address':'%08x'%a,'thumb':t,'instruction':s} for (a,t),s in sorted(unresolved.items())],
        'seeds':[{'address':'%08x'%a,'thumb':t,'reasons':sorted(r)} for (a,t),r in sorted(provenance.items())],
        'literal_words':['%08x'%a for a in sorted(literals)],'complete':False,**({'rule_seed_stops':rule_stops} if emittable is not None else {}),
        'qualification':'Candidate static discovery; indirect targets and code/data ambiguity require game-profile review and reference validation.'}


def lz77(rom,at):
    """The BIOS LZ77 stream (type 0x10) at ROM offset at, unpacked; None if it is not one. The decoder of
    tools/workspaces/laptop/nimbus-gba/tools/rom_assets.py, taking the ROM as an argument."""
    if at+4>len(rom) or rom[at]!=0x10:return None
    n=rom[at+1]|rom[at+2]<<8|rom[at+3]<<16;out=bytearray();ip=at+4
    try:
        while len(out)<n:
            fl=rom[ip];ip+=1
            for b in range(8):
                if len(out)>=n:break
                if fl&(0x80>>b):
                    b0,b1=rom[ip],rom[ip+1];ip+=2;ln=(b0>>4)+3;d=(((b0&15)<<8)|b1)+1
                    if d>len(out):return None
                    for _ in range(ln):
                        if len(out)<n:out.append(out[-d])
                else:out.append(rom[ip]);ip+=1
    except IndexError:return None
    return bytes(out)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('rom');p.add_argument('output');p.add_argument('--audit',required=True);p.add_argument('--profile',help='fingerprinted candidate executable/copy manifest');p.add_argument('--entry',action='append',default=[],help='hex address; bit0 selects Thumb');p.add_argument('--trace');p.add_argument('--no-pointer-scan',action='store_true');p.add_argument('--candidate-sweep',action='store_true',help='overapproximate both ISAs in explicitly bounded text/copy slices; illegal bytes remain trap candidates');p.add_argument('--code-range',action='append',default=[],help='reviewed candidate executable hex LO:HI; literal data remains readable');p.add_argument('--ram-copy',action='append',default=[],help='hex ROM-address:RAM-address:length:thumb(0/1), one immutable copied code variant (the source may lie in an --lz77 image)');p.add_argument('--lz77',action='append',default=[],help='hex ROM-address:RAM-address: the BIOS LZ77 stream at ROM-address, unpacked, is the bytes of RAM from RAM-address (a source for --ram-copy)');p.add_argument('--ram-seed-check',action='store_true',help='seed a copy variant only with trace entries whose recorded opcode equals the copy bytes there (keeps another program run at the same RAM addresses out)');p.add_argument('--rule-seeds',default='',help='comma list of rule kinds seeded to a fixed point: callbacks, tables, switches, lr-returns (see the code comment); each seed in the audit (rule_seeds)');p.add_argument('--literal-entries',action='store_true',help='also seed every odd ROM address that a pc-relative literal of discovered code holds when its halfword is a Thumb push with lr (b5xx): stored callbacks; repeated to a fixed point, each seed in the audit');a=p.parse_args()
    rom=open(a.rom,'rb').read();profile=None
    if a.profile:
        profile=json.load(open(a.profile));number=lambda value:value if isinstance(value,int) else int(value,0)
        if profile.get('schema')!=1:p.error('unsupported candidate profile schema')
        if profile.get('rom_sha256')!=hashlib.sha256(rom).hexdigest():p.error('candidate profile ROM fingerprint mismatch')
        a.entry.extend('%x'%number(value) for value in profile.get('entries',[]))
        a.code_range.extend('%x:%x'%(number(item['start']),number(item['end'])) for item in profile.get('code_ranges',[]))
        a.ram_copy.extend('%x:%x:%x:%x'%(number(item['source']),number(item['destination']),number(item['length']),int(item['thumb'])) for item in profile.get('ram_code_copies',[]))
    seeds=[(int(v,16)&~1,int(v,16)&1) for v in a.entry];trace_ops=collections.defaultdict(set)
    if a.trace:
        for line in open(a.trace):
            s=line.split()
            if s and not s[0].startswith('#'):seeds.append((int(s[0],16),int(s[1])));trace_ops[(int(s[0],16),int(s[1]))].add(int(s[2],16)) if len(s)>2 else None
    ranges=[tuple(int(v,16) for v in item.split(':')) for item in a.code_range]
    if any(len(pair)!=2 or pair[0]>=pair[1] for pair in ranges):p.error('invalid executable range')
    walk={} if (a.rule_seeds or a.literal_entries) else None   # the rule-seed loop continues this walk (no re-walk per round)
    records,audit=discover(rom,seeds,not a.no_pointer_scan,code_ranges=ranges,state=walk)
    kinds=set(k for k in a.rule_seeds.split(',') if k) if a.rule_seeds else set()
    if a.literal_entries:kinds.add('callbacks')
    if kinds-RULE_KINDS:p.error('unknown --rule-seeds kind: '+','.join(sorted(kinds-RULE_KINDS)))
    if kinds:
        # Rule seeds (2026-12-01, Marrow/OPUSB, B8KE01; owner gba #197: find all the functions the way TriBA did, not one relift per function).
        # Code no branch reaches, found by four rules, repeated with the discovery until no rule finds a new address:
        #  callbacks: a literal of discovered code that is an odd ROM address on a Thumb 'push {...,lr}' (b5xx): a function the code stores
        #             into an object (ldr r0,=0814a505; str r0,[r4,#0x130]).
        #  leaf-callbacks: the same literal when its target is not a push-lr but starts a leaf function: the halfword just before it is a
        #             Thumb return (bx rN, pop {..,pc}), or it is 4-aligned and a return precedes it within 36 bytes (the literal pool between).
        #             B8KE01 08029cb8 (ldr r1,..; ...; bx lr), stored from the literal at 08026b74.
        #  tables:    every entry of a run of >=3 consecutive ROM words that are odd ROM addresses, at least one on a Thumb push-lr: a table of
        #             Thumb function pointers reached by index (B8KE01 082eb7d0, the Library stop 0802fc64). Read from the ROM once.
        #  pointers:  every 4-aligned ROM word that is an odd ROM address on a Thumb push-lr, wherever it sits: function pointers in
        #             arrays of structs (B8KE01 0811938c, field +0x10 of 24-byte records at 08352090 and 083522e8). Read from the ROM once.
        #  leaf-pointers: the same ROM words when the target is a leaf start (the leaf-callbacks test: right after a return, or 4-aligned
        #             after a return and its literal pool): B8KE01 0811ba10 (adds r3,r0,#0; ...; bx lr) from the record word at 083520f0.
        #  switches:  an unresolved Thumb 'mov pc,rN' whose preceding instructions are the compiler's switch (cmp rK,#N ... ldr rX,=TABLE ...):
        #             the N+1 table words are the case targets (AZLE01's 65 switch tables). Without the cmp the table is not read (no guess).
        #  lr-returns: an ARM 'mov lr,pc' followed by an instruction that writes pc: the call returns 8 bytes after the mov (AZLE01's lr-call
        #             return sites).
        # A candidate is not proof. Flows only a rule seed reaches record an instruction only when the emitter takes it, so a wrong candidate
        # cannot fail a build; the native dispatch checks the bytes, so it cannot change a traced path.
        import importlib.util,pathlib   # the emitter beside this file (python -I does not put this folder on the path)
        spec=importlib.util.spec_from_file_location('agb_native_recomp',pathlib.Path(__file__).with_name('agb_native_recomp.py'))
        agb_native_recomp=importlib.util.module_from_spec(spec);spec.loader.exec_module(agb_native_recomp)
        def emittable(at,t,op):
            try:(agb_native_recomp.thumb if t else agb_native_recomp.arm)(at,op);return True
            except ValueError:return False
        rom_word=lambda at:struct.unpack_from('<I',rom,at-BASE)[0] if BASE<=at and at+4<=BASE+len(rom) else None
        in_rom=lambda v:0x08000000<=v<0x0e000000 and (v&0x1ffffff)<len(rom)
        push_lr=lambda at:(at&0x1ffffff)+2<=len(rom) and rom[(at&0x1ffffff)+1]==0xb5
        thumb_dec=Cs(CS_ARCH_ARM,CS_MODE_THUMB|CS_MODE_LITTLE_ENDIAN);arm_dec=Cs(CS_ARCH_ARM,CS_MODE_ARM|CS_MODE_LITTLE_ENDIAN);arm_dec.detail=True
        tagged=[];found={};switch_unbounded=set()
        def after_return(at):   # a leaf start: right after a Thumb return, or 4-aligned after a return and its literal pool (up to 64B, e.g. ASOE78 0804c9a0 at 38B)
            o=at-BASE
            for back in range(2,66,2):
                if o-back<0:return False
                h=struct.unpack_from('<H',rom,o-back)[0]
                if (h&0xff87)==0x4700 or h>>8==0xbd:return back==2 or not at&3
            return False
        def add(at,t,kind,source,rnd,new):
            at=BASE+(at&0x1ffffff) if 0x08000000<=at<0x0e000000 else at
            if (at,t) in records or (at,t) in found:return
            found[(at,t)]=(kind,source,rnd);new.append((at,t,'%s:%s'%({'callbacks':'literal-callback','leaf-callbacks':'leaf-callback','tables':'callback-table','pointers':'rom-pointer','leaf-pointers':'rom-leaf-pointer','switches':'switch','lr-returns':'lr-return'}[kind],source)))
        rnd=0
        while True:
            rnd+=1
            if rnd>4096:audit['rule_rounds_capped']=True;break   # never seen; said in the audit instead of a silent stop
            new=[]
            if 'callbacks' in kinds:
                for loc in (int(v,16) for v in audit['literal_words']):
                    value=rom_word(loc)
                    if value is None or not value&1 or not in_rom(value) or not push_lr(value&~1):continue
                    add(value&~1,1,'callbacks','%08x'%loc,rnd,new)
            if 'leaf-callbacks' in kinds:
                for loc in (int(v,16) for v in audit['literal_words']):
                    value=rom_word(loc)
                    if value is None or not value&1 or not in_rom(value) or push_lr(value&~1):continue
                    t0=BASE+((value&~1)&0x1ffffff)
                    if after_return(t0):add(t0,1,'leaf-callbacks','%08x'%loc,rnd,new)
            if 'tables' in kinds and rnd==1:
                run=[]
                for off in range(0,len(rom)-3,4):
                    v=struct.unpack_from('<I',rom,off)[0]
                    if v&1 and in_rom(v):run.append((off,v));continue
                    if len(run)>=3 and any(push_lr(x&~1) for _,x in run):
                        for _,x in run:add(x&~1,1,'tables','%08x'%(BASE+run[0][0]),rnd,new)
                    run=[]
            if 'pointers' in kinds and rnd==1:
                for off in range(0,len(rom)-3,4):
                    v=struct.unpack_from('<I',rom,off)[0]
                    if v&1 and in_rom(v) and push_lr(v&~1):add(v&~1,1,'pointers','%08x'%(BASE+off),rnd,new)
            if 'leaf-pointers' in kinds and rnd==1:
                for off in range(0,len(rom)-3,4):
                    v=struct.unpack_from('<I',rom,off)[0]
                    if v&1 and in_rom(v) and not push_lr(v&~1) and after_return(BASE+((v&~1)&0x1ffffff)):add(v&~1,1,'leaf-pointers','%08x'%(BASE+off),rnd,new)
            if 'switches' in kinds:
                for u in audit['unresolved_indirect']:
                    A=int(u['address'],16)
                    if not u['thumb'] or not u['instruction'].startswith('mov pc') or not(BASE<=A<BASE+len(rom)):continue
                    table=count=None
                    for back in range(2,22,2):
                        if struct.unpack_from('<H',rom,A-back-BASE)[0]>=0xf000:continue   # 4-byte Thumb BL default branch (B8KE01 08134eac, B3SE78 08026bae)
                        ins=next(thumb_dec.disasm(rom[A-back-BASE:A-back-BASE+2],A-back,count=1),None)
                        if not ins:break
                        if table is None and ins.mnemonic=='ldr' and '[pc, #' in ins.op_str:table=rom_word(((A-back+4)&~3)+int(ins.op_str.split('#')[1].rstrip(']'),0))
                        if count is None and ins.mnemonic=='cmp' and '#' in ins.op_str:count=int(ins.op_str.split('#')[1],0)+1
                    if table is None or count is None or not in_rom(table):switch_unbounded.add('%08x'%A);continue
                    for k in range(count):
                        v=rom_word(BASE+((table+4*k)&0x1ffffff))
                        if v is not None and not v&1 and in_rom(v):add(v,1,'switches','%08x'%A,rnd,new)
            if 'lr-returns' in kinds:
                for (at,t),op in list(records.items()):
                    if t or op!=0xe1a0e00f or not(BASE<=at<BASE+len(rom)) or (at+4,0) not in records:continue
                    nxt=next(arm_dec.disasm(struct.pack('<I',records[(at+4,0)]),at+4,count=1),None)
                    try:writes_pc=nxt is not None and (ARM_REG_PC in nxt.regs_access()[1] or nxt.mnemonic.startswith('bx'))
                    except Exception:writes_pc=False
                    if writes_pc:add(at+8,0,'lr-returns','%08x'%at,rnd,new)
            if not new:break
            tagged+=new
            records,audit=discover(rom,seeds,not a.no_pointer_scan,code_ranges=ranges,tagged=new,emittable=emittable,state=walk)
        audit['rule_seeds']=[{'address':'%08x'%at,'thumb':t,'kind':k,'source':src,'round':r} for (at,t),(k,src,r) in sorted(found.items())]
        audit['rule_seed_counts']={k:sum(1 for v in found.values() if v[0]==k) for k in sorted(kinds)}
        if 'switches' in kinds:audit['switch_sites_without_bound']=sorted(switch_unbounded)
        if 'callbacks' in kinds:audit['literal_callback_seeds']=[{'address':'%08x'%at,'literal':src,'round':r} for (at,t),(k,src,r) in sorted(found.items()) if k=='callbacks']
    if profile is not None:audit['candidate_profile']=profile
    merged={(at,t,op) for (at,t),op in records.items()};provenance={};audit['ram_variants']=[];copy_images=[]
    unpacked=[]   # (RAM base, bytes, ROM source) of each --lz77 stream
    for definition in a.lz77:
        source,destination=(int(v,16) for v in definition.split(':'))
        if source>>24 not in range(8,14) or destination>>24 not in (2,3):p.error('invalid LZ77 image: '+definition)
        data=lz77(rom,source&0x1ffffff)
        if data is None:p.error('no BIOS LZ77 stream at %08x'%source)
        unpacked.append((destination,data,source))
    if unpacked:audit['lz77_images']=[{'source':'%08x'%src,'destination':'%08x'%base,'length':len(data),'sha256':hashlib.sha256(data).hexdigest()} for base,data,src in unpacked]
    for definition in a.ram_copy:
        source,destination,length,thumb=(int(v,16) for v in definition.split(':'))
        source_offset=source&0x1ffffff
        if source>>24 in (2,3):
            hit=[data[source-base:source-base+length] for base,data,_ in unpacked if base<=source and source+length<=base+len(data)]
            if not hit or destination>>24 not in (2,3) or thumb not in (0,1) or not length:p.error('invalid RAM-to-RAM copy mapping (no --lz77 image holds its source): '+definition)
            bytes_=hit[-1]
        else:
            if source>>24 not in range(8,14) or destination>>24 not in (2,3) or thumb not in (0,1) or not length or source_offset+length>len(rom):p.error('invalid ROM-to-RAM copy mapping: '+definition)
            bytes_=rom[source_offset:source_offset+length]
        copy_images.append((destination,bytes_,source))
        copy_seeds=seeds
        if a.ram_seed_check:
            def same(at,t):
                ops=trace_ops.get((at,t))
                if not ops:return True   # an explicit entry or a ROM seed
                if not(destination<=at and at+(2 if t else 4)<=destination+length):return at>>24 not in (2,3)
                return int.from_bytes(bytes_[at-destination:at-destination+(2 if t else 4)],'little') in ops
            # Only what lands in this copy: trace entries inside it whose bytes match, explicit entries inside it, and the main pass's
            # edges from ROM code into it. ROM code is the main pass's; RAM code reached from here into ROM is still followed (ASOE78:
            # 99 copies made the old all-seeds pass about 99 whole-ROM discoveries).
            inside=lambda at,t:destination<=at and at+(2 if t else 4)<=destination+length
            copy_seeds=[(at,t) for at,t in seeds if inside(at,t) and same(at,t)]
            copy_seeds+=[(int(e['address'],16),e['thumb']) for e in audit['excluded_edges'] if e['reason'].startswith('edge:') and inside(int(e['address'],16),e['thumb'])]
        variant,report=discover(rom,copy_seeds+[(destination,thumb)],False,mappings=[(destination,bytes_)],code_ranges=ranges)
        for (at,t),op in variant.items():merged.add((at,t,op))
        audit['ram_variants'].append({'source':'%08x'%source,'destination':'%08x'%destination,'length':length,'thumb':thumb,'instructions':len(variant),'unresolved_indirect':report['unresolved_indirect'],'provenance':'explicit immutable ROM slice; copied-code variant candidate' if source>>24 not in (2,3) else 'slice of an unpacked --lz77 image; copied-code variant candidate'})
    audit['sweep_ranges']=[]
    if a.candidate_sweep:
        if not ranges:p.error('--candidate-sweep requires explicit executable ranges')
        images=[(BASE,rom,BASE)]+copy_images
        sweep_ranges=[(lo,hi,None) for lo,hi in ranges]+[(base,base+len(data),source) for base,data,source in copy_images]
        for index,(lo,hi,source) in enumerate(sweep_ranges):
            audit['sweep_ranges'].append({'begin':'%08x'%lo,'end':'%08x'%hi,'source':None if source is None else '%08x'%source,'provenance':'explicit candidate text/copy manifest; both ISAs, not accepted code'})
            for t,width in ((0,4),(1,2)):
                for at in range((lo+width-1)&~(width-1),hi-width+1,width):
                    choices=[]
                    if 8<=at>>24<14:
                        off=at&0x1ffffff
                        if off+width<=len(rom):choices=[rom[off:off+width]]
                    else:choices=[data[at-base:at-base+width] for base,data,_ in images if base<=at and at+width<=base+len(data)]
                    for raw in choices:
                        key=(at,t,int.from_bytes(raw,'little'));merged.add(key);provenance.setdefault(key,set()).add('candidate-sweep:%d'%index)
        audit['native_trap_review_required']=True
    audit['instruction_variants']=len(merged)
    with open(a.output,'w') as f:
        f.write('# static discovery candidates; count=0; see audit JSON\n')
        for at,t,op in sorted(merged):f.write('%08x %d %08x 0 1 %s\n'%(at,t,op,','.join(sorted(provenance.get((at,t,op),{'cfg'})))))
    with open(a.audit,'w') as f:json.dump(audit,f,indent=2);f.write('\n')
    print('%d static instruction variant candidates; %d ROM unresolved indirect exits'%(len(merged),len(audit['unresolved_indirect'])))
if __name__=='__main__':main()
