// Copyright (c) 2026 The Nimbus Project. All rights reserved.
#include "nimbus_agb_cpu.h"
#include "nimbus_agb_cpu_ops.h"
#include <string.h>
static int valid(unsigned m) { return m==NIMBUS_AGB_USR || m==NIMBUS_AGB_SYS || m==NIMBUS_AGB_FIQ || m==NIMBUS_AGB_IRQ || m==NIMBUS_AGB_SVC || m==NIMBUS_AGB_ABT || m==NIMBUS_AGB_UND; }
static uint32_t* bank(NimbusAgbCpu* c,unsigned m) {
 switch(m) { case NIMBUS_AGB_FIQ:return c->fiq+5; case NIMBUS_AGB_IRQ:return c->irq;
 case NIMBUS_AGB_SVC:return c->svc; case NIMBUS_AGB_ABT:return c->abt; case NIMBUS_AGB_UND:return c->und; default:return c->usr+5; }
}
uint32_t* nimbus_agb_cpu_spsr(NimbusAgbCpu* c) {
 switch(c->cpsr&31) {case NIMBUS_AGB_FIQ:return &c->spsr_fiq;case NIMBUS_AGB_IRQ:return &c->spsr_irq;case NIMBUS_AGB_SVC:return &c->spsr_svc;case NIMBUS_AGB_ABT:return &c->spsr_abt;case NIMBUS_AGB_UND:return &c->spsr_und;default:return 0;}
}
int nimbus_agb_cpu_set_cpsr(NimbusAgbCpu* c,uint32_t value) {
 unsigned old=c->cpsr&31, next=value&31;
 if(!valid(next) || !valid(old)) return 0;
 if(old!=next) {
  uint32_t* b=bank(c,old);b[0]=c->r[13];b[1]=c->r[14];
  if(old==NIMBUS_AGB_FIQ || next==NIMBUS_AGB_FIQ) {
   uint32_t* save=old==NIMBUS_AGB_FIQ?c->fiq:c->usr;
   uint32_t* load=next==NIMBUS_AGB_FIQ?c->fiq:c->usr;
   for(unsigned i=0;i<5;i++) {save[i]=c->r[8+i];c->r[8+i]=load[i];}
  }
  b=bank(c,next);c->r[13]=b[0];c->r[14]=b[1];
 }
 if((c->cpsr^value)&NIMBUS_AGB_T) c->pipeline_valid=0;
 c->cpsr=value;return 1;
}
void nimbus_agb_cpu_reset(NimbusAgbCpu* c) {memset(c,0,sizeof *c);c->cpsr=NIMBUS_AGB_SVC|NIMBUS_AGB_I|NIMBUS_AGB_F;}
int nimbus_agb_cpu_exception(NimbusAgbCpu* c,unsigned mode,uint32_t vector,uint32_t address) {
 if(mode!=NIMBUS_AGB_FIQ && mode!=NIMBUS_AGB_IRQ && mode!=NIMBUS_AGB_SVC && mode!=NIMBUS_AGB_ABT && mode!=NIMBUS_AGB_UND) return 0;
 uint32_t old=c->cpsr, value=(old&~(31u|NIMBUS_AGB_T))|mode|NIMBUS_AGB_I;
 if(mode==NIMBUS_AGB_FIQ)value|=NIMBUS_AGB_F;
 if(!nimbus_agb_cpu_set_cpsr(c,value))return 0;
 *nimbus_agb_cpu_spsr(c)=old;c->r[14]=address;c->r[15]=vector&~3u;c->pipeline_valid=0;c->halted=0;return 1;
}
int nimbus_agb_cpu_exception_return(NimbusAgbCpu* c,uint32_t address) {
 uint32_t* p=nimbus_agb_cpu_spsr(c);if(!p)return 0;
 uint32_t saved=*p;if(!nimbus_agb_cpu_set_cpsr(c,saved))return 0;
 c->r[15]=address&((saved&NIMBUS_AGB_T)?~1u:~3u);c->pipeline_valid=0;return 1;
}
int nimbus_agb_cpu_condition(uint32_t f,unsigned cond) {return nimbus_agb_op_condition(f,cond);}


NimbusAgbAluResult nimbus_agb_cpu_add(uint32_t a,uint32_t b,unsigned carry) {return nimbus_agb_op_add(a,b,carry);}

NimbusAgbAluResult nimbus_agb_cpu_shift(uint32_t v,unsigned kind,unsigned amount,unsigned carry,int immediate) {return nimbus_agb_op_shift(v,kind,amount,carry,immediate);}

void nimbus_agb_cpu_flags(NimbusAgbCpu* c,NimbusAgbAluResult r,int arithmetic) {nimbus_agb_op_flags(c,r,arithmetic);}


uint32_t nimbus_agb_cpu_user_read(const NimbusAgbCpu* c,unsigned reg) {
 if(reg>15)return 0;
 unsigned mode=c->cpsr&31;
 if(reg>=8 && reg<=12 && mode==NIMBUS_AGB_FIQ)return c->usr[reg-8];
 if(reg>=13 && reg<=14 && mode!=NIMBUS_AGB_USR && mode!=NIMBUS_AGB_SYS)return c->usr[reg-8];
 return c->r[reg];
}
void nimbus_agb_cpu_user_write(NimbusAgbCpu* c,unsigned reg,uint32_t value) {
 if(reg>15)return;
 unsigned mode=c->cpsr&31;
 if(reg>=8 && reg<=12 && mode==NIMBUS_AGB_FIQ)c->usr[reg-8]=value;
 else if(reg>=13 && reg<=14 && mode!=NIMBUS_AGB_USR && mode!=NIMBUS_AGB_SYS)c->usr[reg-8]=value;
 else c->r[reg]=value;
}

int nimbus_agb_cpu_pipeline_refill(NimbusAgbCpu* c,const NimbusAgbCpuHost* h) {
 if(!h || !h->read)return 0;
 unsigned width=(c->cpsr&NIMBUS_AGB_T)?2:4;
 c->r[15]&=~(width-1u);
 for(unsigned i=c->pipeline_valid;i<2;i++) {
  uint32_t at=c->r[15]+i*width;
  if(!h->read(h->user,c,at,width,NIMBUS_AGB_ACCESS_FETCH|NIMBUS_AGB_ACCESS_REFILL|(i?NIMBUS_AGB_ACCESS_SEQUENTIAL:0),&c->pipeline[i]))return 0;
  c->pipeline_valid=(uint8_t)(i+1);c->fetch_address=at;
 }
 c->fetch_sequential=1;return 1;
}
int nimbus_agb_cpu_pipeline_fetch(NimbusAgbCpu* c,const NimbusAgbCpuHost* h,uint32_t* opcode) {
 if(c->pipeline_valid<2 && !nimbus_agb_cpu_pipeline_refill(c,h))return 0;
 unsigned width=(c->cpsr&NIMBUS_AGB_T)?2:4;uint32_t next;
 c->fetch_address=c->r[15]+width*2;
 if(!h->read(h->user,c,c->fetch_address,width,NIMBUS_AGB_ACCESS_FETCH|(c->fetch_sequential?NIMBUS_AGB_ACCESS_SEQUENTIAL:0),&next))return 0;
 *opcode=c->pipeline[0];c->pipeline[0]=c->pipeline[1];c->pipeline[1]=next;c->fetch_sequential=1;return 1;
}

int nimbus_agb_cpu_pipeline_advance(NimbusAgbCpu* c,const NimbusAgbCpuHost* h,uint32_t address,unsigned width) {
 if(!h || !h->read || (width!=2 && width!=4))return 0;
 uint32_t next;c->fetch_address=address+width*2;
 if(!h->read(h->user,c,c->fetch_address,width,NIMBUS_AGB_ACCESS_FETCH|(c->fetch_sequential?NIMBUS_AGB_ACCESS_SEQUENTIAL:0),&next))return 0;
 if(c->pipeline_valid>=2){c->pipeline[0]=c->pipeline[1];c->pipeline[1]=next;}
 c->fetch_sequential=1;return 1;
}

uint32_t nimbus_agb_cpu_abi_version(void){return NIMBUS_AGB_CPU_ABI;}
uint32_t nimbus_agb_cpu_state_size(void){return (uint32_t)sizeof(NimbusAgbCpu);}
uint32_t nimbus_agb_cpu_host_size(void){return (uint32_t)sizeof(NimbusAgbCpuHost);}
