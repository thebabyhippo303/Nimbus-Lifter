#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Emit owned C semantics for accepted ARMv4T instruction records.
No emulator headers, handlers, decoder, or interpreter fallback are emitted.
Input records must be an accepted game profile, not unreviewed discovery guesses.
Unsupported opcodes fail the build with address/opcode diagnostics.
Timing/pipeline qualification is a separate mandatory release gate.
"""
import argparse, json, collections, hashlib, re, pathlib, os

def signed(v,b):return v-(1<<b) if v&(1<<(b-1)) else v

def thumb(at,op):
 r=lambda i:f'c->r[{i}]' if i!=15 else f'0x{at+4:08x}u'
 reg=lambda i:f'c->r[{i}]'
 out=[];w=out.append
 def alu(d,a,b,sub=False,carry=None,flags=True):
  w(f'a=nimbus_agb_op_add({a},{"~("+b+")" if sub else b},{carry if carry is not None else ("1" if sub else "0")});')
  if d is not None:w(f'{reg(d)}=a.value;')
  if flags:w('nimbus_agb_op_flags(c,a,1);')
 def memory(load,d,address,width=4,signed_load=False):
  w(f'address={address};')
  if load:
   w(f'if(!native_read(h,c,address,{width},{int(signed_load)},&value))return NIMBUS_AGB_EXIT_BUS_FAULT;')
   w(f'{reg(d)}=value;')
  else:w(f'if(!native_write(h,c,address,{width},{r(d)}))return NIMBUS_AGB_EXIT_BUS_FAULT;')
 if op<0x1800:
  kind=op>>11;imm=(op>>6)&31;s=(op>>3)&7;d=op&7
  w(f'a=nimbus_agb_op_shift({r(s)},{kind},{imm},(c->cpsr>>29)&1,1);{reg(d)}=a.value;nimbus_agb_op_flags(c,a,0);')
 elif op<0x2000:
  d=op&7;s=(op>>3)&7;b=str((op>>6)&7)+'u' if op&0x400 else r((op>>6)&7)
  alu(d,r(s),b,bool(op&0x200))
 elif op<0x4000:
  kind=(op>>11)&3;d=(op>>8)&7;imm=str(op&255)+'u'
  if kind==0:w(f'a.value={imm};a.carry=(c->cpsr>>29)&1;{reg(d)}=a.value;nimbus_agb_op_flags(c,a,0);')
  else:alu(None if kind==1 else d,r(d),imm,kind in (1,3))
 elif op<0x4400:
  kind=(op>>6)&15;s=(op>>3)&7;d=op&7
  if kind in (2,3,4,7):
   shift={2:0,3:1,4:2,7:3}[kind];w(f'a=nimbus_agb_op_shift({r(d)},{shift},{r(s)},(c->cpsr>>29)&1,0);{reg(d)}=a.value;nimbus_agb_op_flags(c,a,0);')
  elif kind in (5,6):alu(d,r(d),r(s),False if kind==5 else True,'(c->cpsr>>29)&1')
  elif kind in (9,10,11):alu(None if kind in (10,11) else d,'0u' if kind==9 else r(d),r(s),kind!=11)
  else:
   expression={0:f'{r(d)}&{r(s)}',1:f'{r(d)}^{r(s)}',8:f'{r(d)}&{r(s)}',12:f'{r(d)}|{r(s)}',13:f'{r(d)}*{r(s)}',14:f'{r(d)}&~{r(s)}',15:f'~{r(s)}'}[kind]
   w(f'a.value={expression};a.carry='+('0' if kind==13 else '(c->cpsr>>29)&1')+';nimbus_agb_op_flags(c,a,0);')
   if kind!=8:w(f'{reg(d)}=a.value;')
 elif op<0x4800:
  kind=(op>>8)&3;s=(op>>3)&15;d=(op&7)|((op>>4)&8)
  if kind==3:
   if op&0x80:raise ValueError('ARMv5 BLX not supported')
   w(f'value={r(s)};c->cpsr=(c->cpsr&~32u)|((value&1)<<5);c->r[15]=value&((value&1)?~1u:~3u);c->pipeline_valid=0;')
  elif kind==1:alu(None,r(d),r(s),True)
  else:
   w(f'value={r(d)}+{r(s)};' if kind==0 else f'value={r(s)};')
   w(f'{reg(d)}=value'+('&~1u;c->pipeline_valid=0;' if d==15 else ';'))
 elif op<0x5000:memory(True,(op>>8)&7,f'0x{((at+4)&~3)+((op&255)<<2):08x}u')
 elif op<0x6000:
  kind=(op>>9)&7;s=(op>>3)&7;offset=(op>>6)&7;d=op&7
  memory(kind>=3,d,f'{r(s)}+{r(offset)}',{0:4,1:2,2:1,3:1,4:4,5:2,6:1,7:2}[kind],kind in (3,7))
 elif op<0x8000:
  byte=bool(op&0x1000);load=bool(op&0x800);imm=(op>>6)&31
  memory(load,op&7,f'{r((op>>3)&7)}+{imm if byte else imm*4}u',1 if byte else 4)
 elif op<0x9000:memory(bool(op&0x800),op&7,f'{r((op>>3)&7)}+{((op>>6)&31)*2}u',2)
 elif op<0xa000:memory(bool(op&0x800),(op>>8)&7,f'c->r[13]+{(op&255)*4}u')
 elif op<0xb000:w(f'c->r[{(op>>8)&7}]='+('c->r[13]' if op&0x800 else f'0x{(at+4)&~3:08x}u')+f'+{(op&255)*4}u;')
 elif op&0xff00==0xb000:w(f'c->r[13]{"-" if op&0x80 else "+"}={(op&127)*4}u;')
 elif op&0xf600==0xb400:
  load=bool(op&0x800);registers=[i for i in range(8) if op&(1<<i)]
  if op&0x100:registers.append(15 if load else 14)
  if not registers:raise ValueError('empty stack register list')
  w('address=c->r[13];')
  if not load:w(f'address-={len(registers)*4}u;c->r[13]=address;')
  for index,i in enumerate(registers):
   if load:w(f'c->fetch_sequential=0;if(!h->read(h->user,c,address&~3u,4,{2 if index else 0},&value))return NIMBUS_AGB_EXIT_BUS_FAULT;'+f'c->r[{i}]=value'+('&~1u;c->pipeline_valid=0;' if i==15 else ';'))
   else:w(f'if(!native_write_phase(h,c,address,4,{2 if index else 0},c->r[{i}]))return NIMBUS_AGB_EXIT_BUS_FAULT;')
   w('address+=4;')
  if load:w('c->r[13]=address;')
 elif op<0xd000 and op>=0xc000:
  load=bool(op&0x800);base=(op>>8)&7;registers=[i for i in range(8) if op&(1<<i)]
  if not registers:raise ValueError('empty multiple register list')
  w(f'address={r(base)};')
  for index,i in enumerate(registers):
   if load:w(f'c->fetch_sequential=0;if(!h->read(h->user,c,address&~3u,4,{2 if index else 0},&value))return NIMBUS_AGB_EXIT_BUS_FAULT;'+f'c->r[{i}]=value;')
   else:
    stored=f'c->r[{i}]'+(f'+{len(registers)*4}u' if i==base and i!=registers[0] else '')
    w(f'if(!native_write_phase(h,c,address,4,{2 if index else 0},{stored}))return NIMBUS_AGB_EXIT_BUS_FAULT;')
   w('address+=4;')
  if not(load and base in registers):w(f'c->r[{base}]=address;')
 elif op&0xff00==0xdf00:w(f'if(!h->swi){{return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;}}exit=h->swi(h->user,c,{op&255});if(exit!=NIMBUS_AGB_EXIT_CONTINUE)return exit;')
 elif op&0xf000==0xd000:
  cond=(op>>8)&15
  if cond>=14:raise ValueError('undefined Thumb condition')
  w(f'if(nimbus_agb_op_condition(c->cpsr,{cond})){{c->r[15]=0x{(at+4+signed(op&255,8)*2)&0xffffffff:08x}u;c->pipeline_valid=0;}}')
 elif op&0xf800==0xe000:w(f'c->r[15]=0x{(at+4+signed(op&2047,11)*2)&0xffffffff:08x}u;c->pipeline_valid=0;')
 elif op&0xf800==0xf000:w(f'c->r[14]=0x{(at+4+signed(op&2047,11)*4096)&0xffffffff:08x}u;')
 elif op&0xf800==0xf800:w(f'value=c->r[14]+{(op&2047)*2}u;c->r[14]=0x{(at+2)|1:08x}u;c->r[15]=value&~1u;c->pipeline_valid=0;')
 else:raise ValueError('unsupported Thumb instruction')
 return out

def arm(at,op):
 cond=op>>28
 if cond==15:raise ValueError('ARMv4 reserved condition encoding')
 r=lambda i,extra=0:f'c->r[{i}]' if i!=15 else f'0x{at+8+extra:08x}u'
 out=[];w=out.append
 def result(d,flags,arithmetic=True):
  if d==15:
   if flags:w('if(!nimbus_agb_cpu_exception_return(c,a.value))return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;')
   else:w('c->r[15]=a.value&~3u;c->pipeline_valid=0;')
  else:
   w(f'c->r[{d}]=a.value;')
   if flags:w(f'nimbus_agb_op_flags(c,a,{1 if arithmetic else 0});')
 if op&0x0ffffff0==0x012fff10:
  w(f'value={r(op&15)};c->cpsr=(c->cpsr&~32u)|((value&1)<<5);c->r[15]=value&((value&1)?~1u:~3u);c->pipeline_valid=0;');return out
 if op&0x0e000000==0x0a000000:
  if op&0x01000000:w(f'c->r[14]=0x{at+4:08x}u;')
  w(f'c->r[15]=0x{(at+8+signed(op&0xffffff,24)*4)&0xffffffff:08x}u;c->pipeline_valid=0;');return out
 if op&0x0f000000==0x0f000000:return [f'if(!h->swi){{return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;}}exit=h->swi(h->user,c,{(op>>16)&255});if(exit!=NIMBUS_AGB_EXIT_CONTINUE)return exit;']
 if op&0x0fbf0fff==0x010f0000: # MRS
  d=(op>>12)&15
  if d==15:raise ValueError('MRS to PC')
  if op&0x400000:w(f'if(!nimbus_agb_cpu_spsr(c))return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;c->r[{d}]=*nimbus_agb_cpu_spsr(c);')
  else:w(f'c->r[{d}]=c->cpsr;')
  return out
 if op&0x0db0f000==0x0120f000: # MSR register or rotated immediate
  if op&0x2000000:
   imm=op&255;rot=((op>>8)&15)*2;v=((imm>>rot)|(imm<<(32-rot)))&0xffffffff if rot else imm;w(f'value=0x{v:08x}u;')
  else:w(f'value={r(op&15)};')
  mask=sum(0xff<<(i*8) for i in range(4) if op&(1<<(16+i)))
  if op&0x400000:w(f'if(!nimbus_agb_cpu_spsr(c))return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;*nimbus_agb_cpu_spsr(c)=(*nimbus_agb_cpu_spsr(c)&~0x{mask:08x}u)|(value&0x{mask:08x}u);')
  else:
   w(f'address=0x{mask:08x}u;if((c->cpsr&31)==NIMBUS_AGB_USR)address&=0xf0000000u;')
   w('if(!nimbus_agb_cpu_set_cpsr(c,(c->cpsr&~address)|(value&address)))return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;')
  return out
 if op&0x0fc000f0==0x00000090: # MUL/MLA
  d=(op>>16)&15;n=(op>>12)&15;s=(op>>8)&15;m=op&15
  if 15 in (d,s,m) or ((op&0x200000) and n==15):raise ValueError('multiply PC operand')
  w(f'a.value={r(m)}*{r(s)}'+(f'+{r(n)};' if op&0x200000 else ';')+'a.carry=(c->cpsr>>29)&1;')
  result(d,bool(op&0x100000),False);return out
 if op&0x0f8000f0==0x00800090: # long multiply
  hi=(op>>16)&15;lo=(op>>12)&15;rs=(op>>8)&15;rm=op&15
  if 15 in (hi,lo,rs,rm) or hi==lo:raise ValueError('invalid long multiply registers')
  if op&0x400000:w(f'wide=(uint64_t)native_signed32({r(rm)})*(uint64_t)native_signed32({r(rs)});')
  else:w(f'wide=(uint64_t){r(rm)}*{r(rs)};')
  if op&0x200000:w(f'wide+=((uint64_t){r(hi)}<<32)|{r(lo)};')
  w(f'c->r[{lo}]=(uint32_t)wide;c->r[{hi}]=(uint32_t)(wide>>32);')
  if op&0x100000:w('c->cpsr=(c->cpsr&0x3fffffffu)|((uint32_t)(wide>>32)&0x80000000u)|(!wide?0x40000000u:0);')
  return out
 if op&0x0e000000==0x08000000: # LDM/STM, all addressing modes
  load=bool(op&0x100000);rn=(op>>16)&15;regs=[i for i in range(16) if op&(1<<i)]
  if rn==15:raise ValueError('block transfer PC base')
  count=len(regs) if regs else 16
  if not regs:regs=[15]
  up=bool(op&0x800000);pre=bool(op&0x1000000);wb=bool(op&0x200000);user=bool(op&0x400000)
  w(f'base={r(rn)};offset=base'+('+' if up else '-')+f'{count*4}u;')
  delta=(4 if pre else 0) if up else (-count*4+(0 if pre else 4))
  w(f'address=base+0x{delta&0xffffffff:08x}u;')
  for index,i in enumerate(regs):
   if load:
    w(f'c->fetch_sequential=0;if(!h->read(h->user,c,address&~3u,4,{2 if index else 0},&value))return NIMBUS_AGB_EXIT_BUS_FAULT;')
    if i==15:w('target=value;')
    elif user and 15 not in regs:w(f'nimbus_agb_cpu_user_write(c,{i},value);')
    else:w(f'c->r[{i}]=value;')
   else:
    value=f'0x{at+12:08x}u' if i==15 else (f'nimbus_agb_cpu_user_read(c,{i})' if user else r(i))
    if wb and i==rn:value='base' if index==0 else 'offset'
    w(f'if(!native_write_phase(h,c,address,4,{2 if index else 0},{value}))return NIMBUS_AGB_EXIT_BUS_FAULT;')
   w('address+=4;')
  if wb and not(load and rn in regs):w(f'c->r[{rn}]=offset;')
  if load and 15 in regs:
   if user:w('if(!nimbus_agb_cpu_exception_return(c,target))return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;')
   else:w('c->r[15]=target&~3u;c->pipeline_valid=0;')
  return out
 if op&0x0fb00ff0==0x01000090: # SWP/SWPB
  rn=(op>>16)&15;d=(op>>12)&15;m=op&15;width=1 if op&0x400000 else 4
  if 15 in (rn,d,m):raise ValueError('SWP PC operand')
  w(f'address={r(rn)};target={r(m)};')
  w(f'if(!native_read_phase(h,c,address,{width},0,NIMBUS_AGB_ACCESS_LOCKED,&value))return NIMBUS_AGB_EXIT_BUS_FAULT;')
  w(f'if(!native_write_phase(h,c,address,{width},NIMBUS_AGB_ACCESS_LOCKED,target))return NIMBUS_AGB_EXIT_BUS_FAULT;c->r[{d}]=value;')
  return out
 if op&0x0e000090==0x00000090: # halfword/signed transfers
  load=bool(op&0x100000);rn=(op>>16)&15;d=(op>>12)&15;kind=(op>>5)&3
  if kind==0 or (not load and kind!=1):raise ValueError('undefined ARM extra transfer')
  width=1 if kind==2 else 2;sign=kind in (2,3)
  offset=str(((op>>4)&0xf0)|(op&15))+'u' if op&0x400000 else r(op&15)
  w(f'base={r(rn)};offset=base'+('+' if op&0x800000 else '-')+offset+';address='+('offset;' if op&0x1000000 else 'base;'))
  if load:
   if d==15:raise ValueError('halfword load to PC')
   w(f'if(!native_read(h,c,address,{width},{int(sign)},&value))return NIMBUS_AGB_EXIT_BUS_FAULT;c->r[{d}]=value;')
  else:w(f'if(!native_write(h,c,address,2,{r(d,4)}))return NIMBUS_AGB_EXIT_BUS_FAULT;')
  if (op&0x200000 or not op&0x1000000) and not(load and d==rn):w(f'c->r[{rn}]=offset;')
  return out
 if op&0x0c000000==0: # ordinary data processing, excluding special transfers
  if op&0x90==0x90 and not op&0x2000000:raise ValueError('unsupported ARM extra transfer/swap')
  kind=(op>>21)&15;rn=(op>>16)&15;d=(op>>12)&15;flags=bool(op&0x100000);pc_extra=4 if not(op&0x2000000) and op&16 else 0
  if kind in (8,9,10,11) and not flags:raise ValueError('undefined status/data processing encoding')
  if op&0x2000000:
   imm=op&255;rot=((op>>8)&15)*2;v=((imm>>rot)|(imm<<(32-rot)))&0xffffffff if rot else imm
   w(f'value=0x{v:08x}u;shcarry='+str(v>>31)+'u;' if rot else f'value=0x{v:08x}u;shcarry=(c->cpsr>>29)&1;')
  else:
   rm=op&15;shift=(op>>5)&3;byreg=bool(op&16)
   amount=r((op>>8)&15) if byreg else str((op>>7)&31)+'u'
   w(f'a=nimbus_agb_op_shift({r(rm,4 if byreg else 0)},{shift},{amount},(c->cpsr>>29)&1,{0 if byreg else 1});value=a.value;shcarry=a.carry;')
  arithmetic=kind in (2,3,4,5,6,7,10,11)
  if arithmetic:
   left,right=r(rn,pc_extra),'value';carry='0'
   if kind in (2,6,10):right='~value';carry='1' if kind!=6 else '(c->cpsr>>29)&1'
   elif kind in (3,7):left='value';right=f'~{r(rn,pc_extra)}';carry='1' if kind==3 else '(c->cpsr>>29)&1'
   elif kind==5:carry='(c->cpsr>>29)&1'
   w(f'a=nimbus_agb_op_add({left},{right},{carry});')
  else:
   expression={0:f'{r(rn,pc_extra)}&value',1:f'{r(rn,pc_extra)}^value',8:f'{r(rn,pc_extra)}&value',9:f'{r(rn,pc_extra)}^value',12:f'{r(rn,pc_extra)}|value',13:'value',14:f'{r(rn,pc_extra)}&~value',15:'~value'}[kind]
   w(f'a.value={expression};a.carry=shcarry;')
  if kind in (8,9,10,11):w(f'nimbus_agb_op_flags(c,a,{1 if arithmetic else 0});')
  else:result(d,flags,arithmetic)
  return out
 if op&0x0c000000==0x04000000:
  load=bool(op&0x100000);byte=bool(op&0x400000);rn=(op>>16)&15;d=(op>>12)&15
  if op&0x2000000:
   if op&16:raise ValueError('undefined single transfer register shift')
   w(f'a=nimbus_agb_op_shift({r(op&15)},{(op>>5)&3},{(op>>7)&31},(c->cpsr>>29)&1,1);value=a.value;')
  else:w(f'value={op&4095}u;')
  w(f'base={r(rn)};address=base'+('+' if op&0x800000 else '-')+'value;')
  pre=bool(op&0x1000000);writeback=bool(op&0x200000) or not pre
  w('offset=address;')
  if not pre:w('address=base;')
  if load:
   w(f'if(!native_read(h,c,address,{1 if byte else 4},0,&value))return NIMBUS_AGB_EXIT_BUS_FAULT;')
   if d==15:w('c->r[15]=value&~3u;c->pipeline_valid=0;')
   else:w(f'c->r[{d}]=value;')
  else:w(f'if(!native_write(h,c,address,{1 if byte else 4},{r(d,4)}))return NIMBUS_AGB_EXIT_BUS_FAULT;')
  if writeback and not(load and d==rn):w(f'c->r[{rn}]=offset;')
  return out
 raise ValueError('unsupported ARM instruction')

def internal_cycles(t,op):
 if t:
  if op&0xfc00==0x4000:
   kind=(op>>6)&15
   if kind in (2,3,4,7):return '1'
   if kind==13:return f'native_mul_cycles(c->r[{(op>>3)&7}],1)'
  if 0x4800<=op<0x5000:return '1'
  if 0x5000<=op<0x6000:return '1' if ((op>>9)&7)>=3 else '0'
  if 0x6000<=op<0xa000:return '1' if op&0x800 else '0'
  if op&0xf600==0xb400:return '1' if op&0x800 else '0'
  if op&0xf000==0xc000:return '1' if op&0x800 else '0'
  return '0'
 if op&0x0ffffff0==0x012fff10:return '0'
 if op&0x0fc000f0==0x00000090:return f'native_mul_cycles(c->r[{(op>>8)&15}],1)+{1 if op&0x200000 else 0}'
 if op&0x0f8000f0==0x00800090:return f'native_mul_cycles(c->r[{(op>>8)&15}],{1 if op&0x400000 else 0})+{2 if op&0x200000 else 1}'
 if op&0x0fb00ff0==0x01000090:return '1'
 if op&0x0e000000==0x08000000:return '1' if op&0x100000 else '0'
 if op&0x0c000000==0x04000000:return '1' if op&0x100000 else '0'
 if op&0x0e000090==0x00000090:return '1' if op&0x100000 else '0'
 if op&0x0c000000==0 and not(op&0x2000000) and op&16:return '1'
 return '0'

NATIVE_MEMORY_HELPERS=r'''
static inline int native_read_phase(const NimbusAgbCpuHost* h,NimbusAgbCpu* c,uint32_t address,unsigned width,int sign,unsigned flags,uint32_t* value) {
 c->fetch_sequential=0;unsigned actual=width;if(sign && width==2 && (address&1))actual=1;
 if(!h->read(h->user,c,address&~(actual-1u),actual,flags,value))return 0;
 if(sign){unsigned bits=actual*8;uint32_t mask=1u<<(bits-1);*value=(*value&mask)?(*value|(~0u<<bits)):*value;}
 else if(width==4 && (address&3)){unsigned n=(address&3)*8;*value=(*value>>n)|(*value<<(32-n));}
 else if(width==2 && (address&1))*value=(*value>>8)|(*value<<24);
 return 1;
}
static inline int native_read(const NimbusAgbCpuHost* h,NimbusAgbCpu* c,uint32_t address,unsigned width,int sign,uint32_t* value){return native_read_phase(h,c,address,width,sign,0,value);}
static inline int native_write_phase(const NimbusAgbCpuHost* h,NimbusAgbCpu* c,uint32_t address,unsigned width,unsigned flags,uint32_t value){c->fetch_sequential=0;return h->write(h->user,c,address&~(width-1u),width,flags,value);}
static inline int native_write(const NimbusAgbCpuHost* h,NimbusAgbCpu* c,uint32_t address,unsigned width,uint32_t value){return native_write_phase(h,c,address,width,0,value);}
'''

def generate(records,name='nimbus_agb_game_dispatch',pipeline=False,game_id='',rom_sha256='',trap_candidates=(),block_size=64):
 cases=[];unsupported=[];trap_candidates=set(trap_candidates)
 for (at,t,op) in sorted(set(records)):
  try:
   if t not in (0,1) or at<0 or at>0xffffffff or at&((2 if t else 4)-1) or op<0 or op>=(1<<(16 if t else 32)):raise ValueError('malformed instruction record')
   if at>>24 not in (2,3,8,9,10,11,12,13):raise ValueError('guest BIOS/device code is excluded from native game dispatch')
   body=thumb(at,op) if t else arm(at,op)
  except ValueError as e:
   trap=(at,t,op) in trap_candidates and str(e) not in ('malformed instruction record','guest BIOS/device code is excluded from native game dispatch')
   unsupported.append({'address':f'{at:08x}','thumb':t,'opcode':f'{op:08x}','reason':str(e),'native_trap':trap})
   if not trap:continue
   body=['return NIMBUS_AGB_EXIT_MISSING_TRANSLATION; /* explicit unclassified candidate trap; never interpret */']
  cases.append((at,t,op,body))
 if any(not item.get('native_trap') for item in unsupported):return None,unsupported
 lines=['// Generated native semantics. Timing/pipeline qualification required.','#define NIMBUS_AGB_GAME_MODULE 1','#include "nimbus_agb_program.h"','#include "nimbus_agb_cpu_ops.h"',NATIVE_MEMORY_HELPERS,'static inline unsigned native_mul_cycles(uint32_t v,int sign){for(unsigned n=1;n<4;n++){uint32_t top=v>>(n*8);if(!top || (sign && top==(0xffffffffu>>(n*8))))return n;}return 4;}', 'static inline int64_t native_signed32(uint32_t v){return (v&0x80000000u)?(int64_t)v-0x100000000ll:v;}']
 groups=collections.defaultdict(list)
 for at,t,op,body in cases:groups[(at,t)].append((op,body))
 for (at,t),variants in groups.items():
  if len(variants)>1 and at>>24 not in (2,3):return None,[{'address':f'{at:08x}','thumb':t,'reason':'conflicting opcodes in immutable code region'}]
 def emit_function(fn,items,private=False):
  nonlocal lines
  lines.extend([f'{"static " if private else ""}NimbusAgbExit {fn}(NimbusAgbCpu* c,const NimbusAgbCpuHost* h,{"uint64_t* shared_deadline" if private else "uint64_t deadline"}) {{',
   ('uint64_t deadline=*shared_deadline;' if private else ''),'unsigned internal=0;NimbusAgbExit exit=NIMBUS_AGB_EXIT_CONTINUE;uint32_t address=0,value=0,observed=0,shcarry=0,base=0,offset=0,target=0;uint64_t wide=0;NimbusAgbAluResult a={0};',
   '(void)native_read;(void)native_write;(void)native_write_phase;(void)native_read_phase;(void)internal;(void)native_mul_cycles;(void)native_signed32;(void)address;(void)value;(void)a;(void)shcarry;(void)base;(void)offset;(void)wide;(void)target;',
   'if(!c || !h || !h->read || !h->write || !h->idle)return NIMBUS_AGB_EXIT_BUS_FAULT;',
   'while(c->cycles<deadline) {if(c->halted)return NIMBUS_AGB_EXIT_HALT;'])
  if private:
   lo=(items[0][0][0]<<1)|items[0][0][1];hi=(items[-1][0][0]<<1)|items[-1][0][1]
   lines.extend(['uint64_t key=((uint64_t)c->r[15]<<1)|((c->cpsr>>5)&1);',f'if(key<0x{lo:x}ull || key>0x{hi:x}ull)return NIMBUS_AGB_EXIT_CONTINUE;','switch(key) {'])
  else:lines.append('switch(((uint64_t)c->r[15]<<1)|((c->cpsr>>5)&1)) {')
  for (at,t),variants in items:
   lines += [f'case 0x{(at<<1)|t:x}ull:']
   if pipeline:lines += ['if(c->pipeline_valid<2){if(!nimbus_agb_cpu_pipeline_refill(c,h))return NIMBUS_AGB_EXIT_BUS_FAULT;if(c->cycles>=deadline)return NIMBUS_AGB_EXIT_DEADLINE;}', 'observed=c->pipeline[0];']
   else:lines += [f'if(!h->read(h->user,c,0x{at:08x}u,{2 if t else 4},NIMBUS_AGB_ACCESS_FETCH,&observed))return NIMBUS_AGB_EXIT_BUS_FAULT;']
   for op,body in variants:
    lines += [f'if(observed==0x{op:x}u) {{',f'c->r[15]=0x{at+(2 if t else 4):08x}u;']
    if pipeline:lines += ['internal=0;']
    if not t and op>>28!=15:lines += [f'if(nimbus_agb_op_condition(c->cpsr,{op>>28})) {{']
    if pipeline:lines += [f'internal={internal_cycles(t,op)};']
    lines+=body
    if not t and op>>28!=15:lines+=['}']
    if pipeline:
     lines += ['if(internal)h->idle(h->user,c,internal);',f'if(!nimbus_agb_cpu_pipeline_advance(c,h,0x{at:08x}u,{2 if t else 4}))return NIMBUS_AGB_EXIT_BUS_FAULT;',f'if(c->r[15]!=0x{at+(2 if t else 4):08x}u || ((c->cpsr>>5)&1)!={t})c->pipeline_valid=0;', 'if(c->pipeline_valid<2 && h->control_target){exit=h->control_target(h->user,c);if(exit!=NIMBUS_AGB_EXIT_CONTINUE)return exit;}', 'if(c->pipeline_valid<2 && !nimbus_agb_cpu_pipeline_refill(c,h))return NIMBUS_AGB_EXIT_BUS_FAULT;']
    else:lines += ['h->idle(h->user,c,1);']
    lines += ['if(h->boundary){exit=h->boundary(h->user,c,&deadline);'+('*shared_deadline=deadline;' if private else '')+'if(exit!=NIMBUS_AGB_EXIT_CONTINUE)return exit;}break;','}']
   lines+=['return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;']
  lines.extend(['default:return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;','}}return NIMBUS_AGB_EXIT_DEADLINE;}'])
 items=list(groups.items())
 if block_size and len(items)>block_size:
  blocks=[]
  for index in range(0,len(items),block_size):
   chunk=items[index:index+block_size];fn=f'{name}_block_{index//block_size}'
   emit_function(fn,chunk,True);lo=(chunk[0][0][0]<<1)|chunk[0][0][1];hi=(chunk[-1][0][0]<<1)|chunk[-1][0][1];blocks.append((lo,hi,fn))
  lines.extend(['typedef NimbusAgbExit (*NativeBlockDispatch)(NimbusAgbCpu*,const NimbusAgbCpuHost*,uint64_t*);typedef struct NativeDispatchBlock {uint64_t lo,hi;NativeBlockDispatch dispatch;} NativeDispatchBlock;','static const NativeDispatchBlock native_blocks[]={'])
  lines.extend(f'{{0x{lo:x}ull,0x{hi:x}ull,{fn}}},' for lo,hi,fn in blocks)
  lines.extend(['};',f'NimbusAgbExit {name}(NimbusAgbCpu* c,const NimbusAgbCpuHost* h,uint64_t deadline) {{',
   'if(!c || !h || !h->read || !h->write || !h->idle)return NIMBUS_AGB_EXIT_BUS_FAULT;',
   'while(c->cycles<deadline){uint64_t key=((uint64_t)c->r[15]<<1)|((c->cpsr>>5)&1);',f'unsigned lo=0,hi={len(blocks)};',
   'while(lo<hi){unsigned mid=lo+(hi-lo)/2;if(native_blocks[mid].hi<key)lo=mid+1;else hi=mid;}',
   f'if(lo=={len(blocks)} || key<native_blocks[lo].lo)return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;',
   'NimbusAgbExit result=native_blocks[lo].dispatch(c,h,&deadline);if(result!=NIMBUS_AGB_EXIT_CONTINUE)return result;',
   '}return NIMBUS_AGB_EXIT_DEADLINE;}'])
 else:emit_function(name,items)
 ranges=[]
 for at,t in sorted(groups,key=lambda pair:(pair[1],pair[0])):
  width=2 if t else 4
  if ranges and ranges[-1][2]==t and ranges[-1][0]+ranges[-1][1]==at:ranges[-1][1]+=width
  else:ranges.append([at,width,t])
 ram=[(at,t,op) for at,t,op,_ in cases if at>>24 in (2,3)]
 lines += ['static const NimbusAgbCodeRange native_ranges[]={']
 lines += [f'{{0x{at:08x}u,{length}u,{t}}},' for at,length,t in ranges] or ['{0,0,0},']
 lines += ['};','static const NimbusAgbRamVariant native_ram_variants[]={']
 lines += [f'{{0x{at:08x}u,0x{op:08x}u,{2 if t else 4},{t}}},' for at,t,op in ram] or ['{0,0,0,0},']
 lines += ['};',f'static const NimbusAgbProgram native_program={{NIMBUS_AGB_PROGRAM_ABI,sizeof(NimbusAgbProgram),0,{int(pipeline)},'+json.dumps(game_id)+','+json.dumps(rom_sha256)+f',{name},native_ranges,{len(ranges)},native_ram_variants,{len(ram)},{len(cases)},{'NIMBUS_AGB_PHASE_MODEL_VERSION' if pipeline else '0'},NIMBUS_AGB_CPU_ABI,sizeof(NimbusAgbCpu),sizeof(NimbusAgbCpuHost)'+'};',
 'const NimbusAgbProgram* nimbus_agb_game_program(void){return &native_program;}']
 return re.sub(r'("(?:\\.|[^"\\])*")|;',lambda match:match.group(1) if match.group(1) else ';\n','\n'.join(lines)+'\n'),unsupported

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('accepted_records');p.add_argument('output');p.add_argument('--unsupported',required=True);p.add_argument('--pipeline-development',action='store_true');p.add_argument('--game-id',default='');p.add_argument('--block-size',type=int,default=64,help='maximum instruction entries per C optimization unit;0 disables splitting');p.add_argument('--native-trap-candidates',action='store_true',help='only candidate-sweep tagged records may emit explicit unsupported native traps; never a release qualification');p.add_argument('--rom',help='fingerprint original ROM for module compatibility');args=p.parse_args();records=[];trap_candidates=set()
 if args.block_size<0:p.error('--block-size must be nonnegative')
 for line in open(args.accepted_records):
  s=line.split()
  if s and not s[0].startswith('#'):
   record=(int(s[0],16),int(s[1]),int(s[2],16));records.append(record)
   if args.native_trap_candidates and len(s)>5 and s[5].startswith('candidate-sweep:'):trap_candidates.add(record)
 rom_sha256=hashlib.sha256(open(args.rom,'rb').read()).hexdigest() if args.rom else ''
 output,errors=generate(records,pipeline=args.pipeline_development,game_id=args.game_id,rom_sha256=rom_sha256,trap_candidates=trap_candidates,block_size=args.block_size)
 with open(args.unsupported,'w') as f:json.dump(errors,f,indent=2);f.write('\n')
 if output is None:
  pathlib.Path(args.output).unlink(missing_ok=True)
  pathlib.Path(args.output+'.qualification.json').unlink(missing_ok=True)
  p.exit(1,f'{len(errors)} unsupported instructions; no output emitted; see {args.unsupported}\n')
 temporary=args.output+'.tmp'
 with open(temporary,'w') as f:f.write(output)
 os.replace(temporary,args.output)
 with open(args.output+'.qualification.json','w') as f:json.dump({'native_semantics':True,'native_trap_candidates':sum(bool(item.get('native_trap')) for item in errors),'native_traps_proven_unreachable':False,'pipeline_development':args.pipeline_development,'phase_model_version':2 if args.pipeline_development else 0,'game_id':args.game_id,'rom_sha256':rom_sha256,'input_sha256':hashlib.sha256(open(args.accepted_records,'rb').read()).hexdigest(),'interpreter_fallback':False,'instruction_records':len(records),'dispatch_block_size':args.block_size,'opcode_differential_qualified':False,'timing_pipeline_qualified':False,'release_qualified':False,'limitations':['owned pipeline model remains externally phase-unqualified' if args.pipeline_development else 'fetch-current instruction scheduling is provisional','bus timing/prefetch/DMA hardware comparison still required','accepted input provenance must be reviewed separately','ARMv4 multiply destroyed carry policy requires hardware qualification']},f,indent=2);f.write('\n')
 print(f'{len(records)} candidate instruction variants emitted ({sum(bool(item.get("native_trap")) for item in errors)} explicit native traps; unqualified)' if args.native_trap_candidates else f'{len(records)} accepted instruction records emitted')
if __name__=='__main__':main()
