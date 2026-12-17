// Copyright (c) 2026 The Nimbus Project. All rights reserved.
#pragma once
#include "nimbus_agb_cpu.h"
/* Canonical owned ARMv4 arithmetic primitives. Generated constant-operand
 * code includes these definitions for specialization; public CPU exports use
 * the same definitions. No instruction decoding or guest opcode dispatch. */
static inline int nimbus_agb_op_condition(uint32_t f,unsigned cond) {
 unsigned n=f>>31,z=(f>>30)&1,c=(f>>29)&1,v=(f>>28)&1;
 switch(cond) {case 0:return z;case 1:return !z;case 2:return c;case 3:return !c;case 4:return n;case 5:return !n;case 6:return v;case 7:return !v;case 8:return c&&!z;case 9:return !c||z;case 10:return n==v;case 11:return n!=v;case 12:return !z&&n==v;case 13:return z||n!=v;case 14:return 1;default:return 0;}
}
static inline NimbusAgbAluResult nimbus_agb_op_add(uint32_t a,uint32_t b,unsigned carry) {
 uint64_t wide=(uint64_t)a+b+(carry&1);NimbusAgbAluResult r;
 r.value=(uint32_t)wide;r.carry=(uint8_t)(wide>>32);
 r.overflow=(uint8_t)(((~(a^b)&(a^r.value))>>31)&1);return r;
}
static inline NimbusAgbAluResult nimbus_agb_op_shift(uint32_t v,unsigned kind,unsigned amount,unsigned carry,int immediate) {
 NimbusAgbAluResult r={v,(uint8_t)(carry&1),0};kind&=3;
 if(!immediate)amount&=255;
 else if(!amount) {
  if(kind==1 || kind==2)amount=32;
  else if(kind==3) {r.value=(v>>1)|((carry&1)<<31);r.carry=v&1;return r;}
 }
 if(!amount)return r;
 if(kind==0) {
  r.carry=amount<=32?(uint8_t)((v>>(32-amount))&1):0;
  r.value=amount<32?v<<amount:0;
 } else if(kind==1) {
  r.carry=amount<=32?(uint8_t)((v>>(amount-1))&1):0;
  r.value=amount<32?v>>amount:0;
 } else if(kind==2) {
  unsigned sign=v>>31;
  if(amount>=32) {r.value=sign?~0u:0;r.carry=sign;}
  else {r.carry=(v>>(amount-1))&1;r.value=(v>>amount)|(sign?(~0u<<(32-amount)):0);}
 } else {
  amount&=31;
  r.value=amount?((v>>amount)|(v<<(32-amount))):v;r.carry=r.value>>31;
 }
 return r;
}
static inline void nimbus_agb_op_flags(NimbusAgbCpu* c,NimbusAgbAluResult r,int arithmetic) {
 uint32_t flags=(r.value&0x80000000u)|(!r.value?0x40000000u:0)|((uint32_t)r.carry<<29);
 if(arithmetic)flags|=(uint32_t)r.overflow<<28;
 else flags|=c->cpsr&0x10000000u;
 c->cpsr=(c->cpsr&0x0fffffffu)|flags;
}
