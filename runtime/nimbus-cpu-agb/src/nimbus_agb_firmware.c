// Copyright (c) 2026 The Nimbus Project. All rights reserved.
#include "nimbus_agb_firmware.h"
#include <string.h>
void nimbus_agb_firmware_boot(NimbusAgbFirmware* f,NimbusAgbCpu* c,uint32_t entry) {
 memset(f,0,sizeof *f);nimbus_agb_cpu_reset(c);
 c->svc[0]=0x03007fe0;c->irq[0]=0x03007fa0;c->usr[5]=0x03007f00;
 c->r[13]=c->svc[0];
 nimbus_agb_cpu_set_cpsr(c,NIMBUS_AGB_SYS);
 c->r[14]=0x08000000u; // measured hand-over value (owner's BIOS via the oracle, 2026-11-02); the BIOS leaves lr at the cartridge entry
 c->r[15]=entry&~3u;
}
NimbusAgbExit nimbus_agb_firmware_irq_begin(NimbusAgbFirmware* f,NimbusAgbCpu* c,const NimbusAgbCpuHost* h,uint32_t token) {
 if(!f || !c || !h || !h->read || !h->write || (token&3) || f->irq_depth>=NIMBUS_AGB_IRQ_NESTING_LIMIT || (c->cpsr&(31|NIMBUS_AGB_T))!=NIMBUS_AGB_IRQ || c->r[13]<24)
  return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;
 const unsigned registers[]={0,1,2,3,12,14};uint32_t frame=c->r[13]-24;
 c->r[13]=frame;
 for(unsigned i=0;i<6;i++)
  if(!h->write(h->user,c,frame+i*4,4,i?NIMBUS_AGB_ACCESS_SEQUENTIAL:0,c->r[registers[i]]))return NIMBUS_AGB_EXIT_BUS_FAULT;
 uint32_t handler;
 c->r[0]=0x04000000;
 if(!h->read(h->user,c,0x03007ffc,4,0,&handler))return NIMBUS_AGB_EXIT_BUS_FAULT;
 f->irq[f->irq_depth++]=(NimbusAgbIrqContinuation){token,frame};
 c->r[14]=token;c->r[15]=handler&~3u;c->pipeline_valid=0;
 return NIMBUS_AGB_EXIT_CONTINUE;
}
int nimbus_agb_firmware_is_irq_return(const NimbusAgbFirmware* f,const NimbusAgbCpu* c) {
 return f && c && f->irq_depth && f->irq_depth<=NIMBUS_AGB_IRQ_NESTING_LIMIT && c->r[15]==f->irq[f->irq_depth-1].token;
}
NimbusAgbExit nimbus_agb_firmware_irq_return(NimbusAgbFirmware* f,NimbusAgbCpu* c,const NimbusAgbCpuHost* h) {
 if(!nimbus_agb_firmware_is_irq_return(f,c) || !h || !h->read || (c->cpsr&(31|NIMBUS_AGB_T))!=NIMBUS_AGB_IRQ || c->r[13]>UINT32_MAX-24)return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;
 const unsigned registers[]={0,1,2,3,12,14};uint32_t frame=c->r[13];
 for(unsigned i=0;i<6;i++) {
  uint32_t value;if(!h->read(h->user,c,frame+i*4,4,i?NIMBUS_AGB_ACCESS_SEQUENTIAL:0,&value))return NIMBUS_AGB_EXIT_BUS_FAULT;
  c->r[registers[i]]=value;
 }
 c->r[13]=frame+24;f->irq_depth--;
 if(!nimbus_agb_cpu_exception_return(c,c->r[14]-4))return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;
 return NIMBUS_AGB_EXIT_CONTINUE;
}

NimbusAgbExit nimbus_agb_firmware_swi_begin(NimbusAgbFirmware* f,NimbusAgbCpu* c,const NimbusAgbCpuHost* h,uint32_t token) {
 if(!f || !c || !h || !h->read || !h->write || (token&3) || f->swi_depth>=NIMBUS_AGB_IRQ_NESTING_LIMIT)return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;
 const uint32_t return_address=c->r[15];
 if(!nimbus_agb_cpu_exception(c,NIMBUS_AGB_SVC,8,return_address) || c->r[13]<16)return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;
 uint32_t svc_frame=c->r[13]-16,saved=c->spsr_svc;
 const uint32_t values[]={c->r[11],c->r[12],c->r[14]};
 c->r[13]-=12;
 for(unsigned i=0;i<3;i++)if(!h->write(h->user,c,c->r[13]+i*4,4,i?NIMBUS_AGB_ACCESS_SEQUENTIAL:0,values[i]))return NIMBUS_AGB_EXIT_BUS_FAULT;
 c->r[13]=svc_frame;
 if(!h->write(h->user,c,svc_frame,4,0,saved))return NIMBUS_AGB_EXIT_BUS_FAULT;
 c->r[11]=(saved&NIMBUS_AGB_I)|NIMBUS_AGB_SYS;
 if(!nimbus_agb_cpu_set_cpsr(c,c->r[11]) || c->r[13]<8)return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;
 uint32_t user_frame=c->r[13]-8;c->r[13]=user_frame;
 if(!h->write(h->user,c,user_frame,4,0,c->r[2]) || !h->write(h->user,c,user_frame+4,4,NIMBUS_AGB_ACCESS_SEQUENTIAL,c->r[14]))return NIMBUS_AGB_EXIT_BUS_FAULT;
 c->r[14]=token;c->r[12]=token;c->r[15]=token;
 f->swi[f->swi_depth++]=(NimbusAgbSwiContinuation){token,svc_frame,user_frame};
 c->pipeline_valid=0;c->fetch_sequential=0;return NIMBUS_AGB_EXIT_CONTINUE;
}
NimbusAgbExit nimbus_agb_firmware_swi_return(NimbusAgbFirmware* f,NimbusAgbCpu* c,const NimbusAgbCpuHost* h) {
 if(!f || !c || !h || !h->read || !f->swi_depth || f->swi_depth>NIMBUS_AGB_IRQ_NESTING_LIMIT || (c->cpsr&(31|NIMBUS_AGB_T))!=NIMBUS_AGB_SYS || c->r[13]>UINT32_MAX-8)return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;
 uint32_t value,frame=c->r[13];
 if(!h->read(h->user,c,frame,4,0,&value))return NIMBUS_AGB_EXIT_BUS_FAULT;
 c->r[2]=value;
 if(!h->read(h->user,c,frame+4,4,NIMBUS_AGB_ACCESS_SEQUENTIAL,&value))return NIMBUS_AGB_EXIT_BUS_FAULT;
 c->r[14]=value;c->r[13]=frame+8;c->r[12]=0xd3;
 if(!nimbus_agb_cpu_set_cpsr(c,0xd3) || c->r[13]>UINT32_MAX-16)return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;
 frame=c->r[13];
 if(!h->read(h->user,c,frame,4,0,&value))return NIMBUS_AGB_EXIT_BUS_FAULT;
 c->spsr_svc=value;
 const unsigned regs[]={11,12,14};
 for(unsigned i=0;i<3;i++) {
  if(!h->read(h->user,c,frame+4+i*4,4,i?NIMBUS_AGB_ACCESS_SEQUENTIAL:0,&value))return NIMBUS_AGB_EXIT_BUS_FAULT;
  c->r[regs[i]]=value;
 }
 c->r[13]=frame+16;f->swi_depth--;
 if(!nimbus_agb_cpu_exception_return(c,c->r[14]))return NIMBUS_AGB_EXIT_MISSING_TRANSLATION;
 return NIMBUS_AGB_EXIT_CONTINUE;
}
