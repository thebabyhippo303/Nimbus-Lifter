/* Named DEVELOPMENT harness: owned generated game module + shared native host,
 * memory/MMIO/firmware/audio/DMA. Default costs are explicit UNIT diagnostics;
 * --phase-model opts into unqualified owned GamePak/CPU phase timing. Neither
 * mode is a release/gameplay claim. Shared LCD owns line edges; paired-link
 * wire deadlines are not synthesized by this harness. */
#include "nimbushost_agb.h"
#include "nimbus_gba_mmio.h"
#include "nimbus_agb_program.h"
#include "nimbus_agb_bios_timing.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <strings.h>
typedef struct Probe {
 NimbusHostAgb* machine;NimbusGbaMmio io;NimbusGbaSerialLink link;
 uint32_t fault_at,fault_value,last_inputs[3],last_at,last_access;
 unsigned fault_width,fault_write,last_width,last_write,last_service,reset_flags;
 unsigned phase_model,bus_phase_pending,budget_stop,eeprom_dma_fault;
 uint64_t boundaries,services,dma_units,irq_entries,irq_returns;
 NimbusGbaEeprom* eeprom;
 /* oracle-comparable per-frame digests: a frame ends at the start of VBlank (line 160), as the reference harness defines it */
 FILE* digests;long frame_index,frame_limit;uint64_t sampled_lcd_frame;int done;
 const char* dump_dir;long dump_frame;
 uint64_t vblank_edge_time,vblank_edge_frame;long edge_index; /* the reference harness samples 960 clocks after the VBlank edge (SkyEmu's x-dot 240 point) */
} Probe;
enum { NATIVE_SAMPLE_OFFSET=960 };
static uint64_t limit=5000000;
static uint8_t* accepted_bits;static uint8_t* seen_bits;static FILE* newpc_log;static uint64_t newpc_count;
static int pc_index(uint32_t pc,uint32_t* idx){if(pc>=0x08000000u && pc<0x0a000000u){*idx=(pc-0x08000000u)>>1;return 1;}if(pc>=0x03000000u && pc<0x03008000u){*idx=0x1000000u+((pc-0x03000000u)>>1);return 1;}if(pc>=0x02000000u && pc<0x02040000u){*idx=0x1004000u+((pc-0x02000000u)>>1);return 1;}return 0;}
static int load_accepted(const char* path){FILE* f=fopen(path,"r");if(!f)return 0;accepted_bits=calloc(1,0x1024000u/8+8);seen_bits=calloc(1,0x1024000u/8+8);char line[256];while(fgets(line,sizeof line,f)){if(line[0]=='#')continue;unsigned long at;int t;if(sscanf(line,"%lx %d",&at,&t)==2){uint32_t i;if(pc_index((uint32_t)at,&i))accepted_bits[i>>3]|=(uint8_t)(1u<<(i&7));}}fclose(f);return 1;}
static void note_pc(uint32_t pc,int thumb){uint32_t i;if(!accepted_bits || !pc_index(pc,&i))return;if(accepted_bits[i>>3]&(1u<<(i&7)))return;if(seen_bits[i>>3]&(1u<<(i&7)))return;seen_bits[i>>3]|=(uint8_t)(1u<<(i&7));newpc_count++;if(newpc_log)fprintf(newpc_log,"%08x %d\n",pc,thumb);}
static int trace,swi_trace;
/* Input script, same format as the oracle: "FIRST LAST KEY[+KEY...]" per line, frames inclusive; keys A B SELECT START RIGHT LEFT UP DOWN R L. */
static struct Hold {long first,last;unsigned keys;} holds[4096];static int nholds;
static unsigned key_bit(const char* name){static const char* names[10]={"A","B","SELECT","START","RIGHT","LEFT","UP","DOWN","R","L"};for(unsigned i=0;i<10;i++)if(!strcasecmp(name,names[i]))return 1u<<i;return 0;}
static int load_script(const char* path){
 FILE* f=fopen(path,"r");if(!f)return 0;char line[512];
 while(fgets(line,sizeof line,f)){
  if(line[0]=='#' || line[0]=='\n')continue;long a,b;char keys[256];
  if(sscanf(line,"%ld %ld %255s",&a,&b,keys)!=3)continue;unsigned mask=0;
  for(char* tok=strtok(keys,"+");tok;tok=strtok(NULL,"+")){unsigned bit=key_bit(tok);if(!bit){fclose(f);fprintf(stderr,"unknown key %s\n",tok);return 0;}mask|=bit;}
  if(nholds<4096){holds[nholds].first=a;holds[nholds].last=b;holds[nholds++].keys=mask;}
 }
 fclose(f);return 1;
}
static void apply_keys(Probe* p,long frame){unsigned mask=0;for(int i=0;i<nholds;i++)if(frame>=holds[i].first && frame<=holds[i].last)mask|=holds[i].keys;nimbus_gba_mmio_keys(&p->io,(uint16_t)mask);}
static uint64_t fnv(uint64_t h,const void* data,size_t n){const uint8_t* b=data;for(size_t i=0;i<n;i++){h^=b[i];h*=0x100000001b3ull;}return h;}
static void write_sample(Probe* p);
static int sample_at_wait;
static struct {uint32_t addr;unsigned modes;} sample_pcs[16];static int n_sample_pcs; /* modes: 1=Thumb, 2=ARM; --sample-at-pc anchors (before-edge) */
static int parse_sample_pcs(const char* spec){const char* p=spec;
 while(*p){char tok[40];size_t n=0;while(*p && *p!=',' && n<sizeof tok-1)tok[n++]=*p++;tok[n]=0;if(*p==',')p++;
  unsigned modes=3;const size_t len=strlen(tok);
  if(len>2 && tok[len-2]==':'){if(tok[len-1]=='t' || tok[len-1]=='T')modes=1;else if(tok[len-1]=='a' || tok[len-1]=='A')modes=2;else return 0;tok[len-2]=0;}
  char* end;const unsigned long a=strtoul(tok,&end,0);if(*end || (a&1) || n_sample_pcs>=16)return 0;
  sample_pcs[n_sample_pcs].addr=(uint32_t)a;sample_pcs[n_sample_pcs++].modes=modes;}
 return n_sample_pcs>0;}
static int sample_pc_hit(uint32_t pc,unsigned cpsr){const unsigned mode=(cpsr>>5)&1?1u:2u;for(int i=0;i<n_sample_pcs;i++)if(sample_pcs[i].addr==pc && (sample_pcs[i].modes&mode))return 1;return 0;}
/* Edge policy: keys change at every VBlank edge (as the reference harness does at frame start); digests are taken either at the
 * reference's sample instant (edge + 960 clocks) or, with --sample-at-wait, at each VBlankIntrWait call where both machines are quiescent. */
static void sample_frame(Probe* p){
 if(p->done)return;
 const NimbusGbaLcd* lcd=&p->io.lcd;
 if(lcd->line<160 || p->sampled_lcd_frame==lcd->frames+1)return; /* not in VBlank yet, or this frame was already sampled */
 if(sample_at_wait || n_sample_pcs){p->sampled_lcd_frame=lcd->frames+1;p->edge_index++;apply_keys(p,p->edge_index);return;} /* keys stay on LCD edges; digests at wait/PC anchors */
 if(!p->digests)return;
 if(p->vblank_edge_frame!=lcd->frames+1 || lcd->now<p->vblank_edge_time+NATIVE_SAMPLE_OFFSET)return; /* wait for the reference's sample instant */
 p->sampled_lcd_frame=lcd->frames+1;
 write_sample(p);
}
static void write_sample(Probe* p){
 const NimbusGbaLcd* lcd=&p->io.lcd;
 const NimbusGbaMemory* m=nimbushost_agb_memory(p->machine);const NimbusAgbCpu* c=nimbushost_agb_cpu(p->machine);const uint64_t S=0xcbf29ce484222325ull;
 uint8_t backup[8192];size_t nb=p->eeprom?nimbus_gba_eeprom_export_image(p->eeprom,backup,sizeof backup,NIMBUS_GBA_EEPROM_BLOCK_LE64,0):0;if(nb<512){memset(backup,0,512);}
 fprintf(p->digests,"%ld %016llx %016llx %016llx %016llx %016llx %016llx %016llx",p->frame_index,
  (unsigned long long)fnv(S,nimbus_gba_memory_ewram(m),0x40000),(unsigned long long)fnv(S,nimbus_gba_memory_iwram(m),0x7d00),(unsigned long long)fnv(S,nimbus_gba_memory_iwram(m)+0x7d00,0x8000-0x7d00),(unsigned long long)fnv(S,nimbus_gba_memory_vram(m),0x18000),
  (unsigned long long)fnv(S,nimbus_gba_memory_palette(m),0x400),(unsigned long long)fnv(S,nimbus_gba_memory_oam(m),0x400),(unsigned long long)fnv(S,backup,512));
 for(int r=0;r<16;r++)fprintf(p->digests," %08x",c->r[r]);
 fprintf(p->digests," %08x %u %llu %llu\n",c->cpsr,(unsigned)(lcd->line*1232u+(lcd->hblank?1006u:0u)),(unsigned long long)lcd->frames,(unsigned long long)c->cycles);
 if(p->dump_dir && p->frame_index==p->dump_frame){ /* raw memory images at this frame, for byte-level diffs against the reference */
  static const struct {const char* name;size_t size;} regions[5]={{"ewram.bin",0x40000},{"iwram.bin",0x8000},{"vram.bin",0x18000},{"palette.bin",0x400},{"oam.bin",0x400}};
  const uint8_t* bases[5]={nimbus_gba_memory_ewram(m),nimbus_gba_memory_iwram(m),nimbus_gba_memory_vram(m),nimbus_gba_memory_palette(m),nimbus_gba_memory_oam(m)};
  for(int i=0;i<5;i++){char path[1200];snprintf(path,sizeof path,"%s/%s",p->dump_dir,regions[i].name);FILE* f=fopen(path,"wb");if(f){fwrite(bases[i],1,regions[i].size,f);fclose(f);}}
  printf("native memory dumped at frame %ld into %s\n",p->frame_index,p->dump_dir);
 }
 p->frame_index++;
 if(p->frame_limit && p->frame_index>=p->frame_limit)p->done=1;else if(!sample_at_wait && !n_sample_pcs)apply_keys(p,p->frame_index);
}
/* MMIO (which includes the attached EEPROM at its 0x0D addresses) is offered first; a miss inside cartridge
 * space falls back to ROM in nimbus_gba_memory (0 = unhandled); any other miss is an unsupported device (-1). */
static int device_read(void*u,uint32_t at,unsigned width,uint32_t*value){
 Probe*p=u;int r=nimbus_gba_mmio_read(&p->io,at,width,value);if(r)return r;
 if(at>=0x08000000 && at<0x0e000000)return 0;
 p->fault_at=at;p->fault_width=width;p->fault_write=0;return -1;
}
static int device_write(void*u,uint32_t at,unsigned width,uint32_t value){
 Probe*p=u;if(trace)fprintf(stderr,"MMIO write %08x width%u value%08x\n",at,width,value);int r=nimbus_gba_mmio_write(&p->io,at,width,value);if(r)return r;
 if(at>=0x08000000 && at<0x0e000000)return 0; /* cartridge space: nimbus_gba_memory applies the mask-ROM write policy */
 p->fault_at=at;p->fault_width=width;p->fault_write=1;p->fault_value=value;return -1;
}
static int bus_cost(void*u,uint32_t at,unsigned width,unsigned access,int write,uint32_t*cycles){
 Probe*p=u;p->last_at=at;p->last_width=width;p->last_write=(unsigned)write;p->last_access=access;
 if(p->phase_model){
  if((access&NIMBUS_AGB_ACCESS_REFILL) && !(access&NIMBUS_AGB_ACCESS_SEQUENTIAL))nimbus_gba_bus_break(&p->io.bus);
  if(nimbus_gba_bus_access(&p->io.bus,at,width,!!(access&NIMBUS_AGB_ACCESS_SEQUENTIAL),!!(access&NIMBUS_AGB_ACCESS_FETCH),NIMBUS_GBA_BUS_CPU,cycles)!=NIMBUS_GBA_BUS_OK)return 0;
 }else *cycles=1;
 p->bus_phase_pending=1;return 1;
}
static void sample_frame(Probe* p);
/* Devices advance edge by edge so a frame sample lands exactly at the VBlank edge even when one step (a charged BIOS
 * service, an idle wait) spans more than a frame; the shared host needs the same discipline for its GPU snapshots. */
static int advance(void*u,NimbusAgbCpu*c,uint64_t until){
 Probe*p=u;if(until>limit){p->budget_stop=1;return 0;}if(until<c->cycles)return 0;
 if(p->phase_model && !p->bus_phase_pending)nimbus_gba_bus_internal(&p->io.bus,(uint32_t)(until-c->cycles),c->pipeline_valid>=2);
 p->bus_phase_pending=0;
 for(;;){
  uint64_t step=until;if(p->io.lcd.next<step)step=p->io.lcd.next;
  if(p->vblank_edge_frame==p->io.lcd.frames+1 && p->io.lcd.line>=160 && p->sampled_lcd_frame!=p->io.lcd.frames+1 && p->vblank_edge_time+NATIVE_SAMPLE_OFFSET>c->cycles && p->vblank_edge_time+NATIVE_SAMPLE_OFFSET<step)step=p->vblank_edge_time+NATIVE_SAMPLE_OFFSET;
  if(!nimbus_gba_mmio_advance(&p->io,step))return 0;
  if(p->io.lcd.line==160 && !p->io.lcd.hblank && p->vblank_edge_frame!=p->io.lcd.frames+1){p->vblank_edge_frame=p->io.lcd.frames+1;p->vblank_edge_time=p->io.lcd.now;}
  sample_frame(p);
  if(step>=until)return 1;
 }
}
static int dma_access(Probe*p,uint32_t at,unsigned width,int sequential,int write,uint32_t*value){
 NimbusAgbCpu*c=nimbushost_agb_cpu(p->machine);uint32_t cycles=1;
 /* PROVISIONAL reference fit (boot-skew REPORT §8): SkyEmu decodes EEPROM DMA host-side at
  * ~0 cycles/unit; charging real bus cost (10/unit) skews BDBE boot +101k. Env-gated, off by default. */
 static int eeprom_dma_free=-1;if(eeprom_dma_free<0)eeprom_dma_free=getenv("NIMBUS_AGB_EEPROM_DMA_FREE")!=NULL;
 if(eeprom_dma_free && p->eeprom && nimbus_gba_eeprom_selects(p->io.rom_bytes,at))cycles=0;
 else if(p->phase_model && nimbus_gba_bus_access(&p->io.bus,at,width,sequential,0,NIMBUS_GBA_BUS_DMA,&cycles)!=NIMBUS_GBA_BUS_OK)return 0;
 if(c->cycles+cycles>limit){p->budget_stop=1;return 0;}if(!nimbus_gba_mmio_advance(&p->io,c->cycles+cycles))return 0;c->cycles+=cycles;
 int ok=write?nimbushost_agb_dma_write(p->machine,at,width,*value):nimbushost_agb_dma_read(p->machine,at,width,value);
 if(!ok){p->fault_at=at;p->fault_width=width;p->fault_write=(unsigned)write;p->fault_value=*value;}return ok;
}
/* Each DMA unit is announced to MMIO before its read so the EEPROM sees explicit transfer begin/suspend/resume/complete. */
static int dma_read(void*u,unsigned channel,uint32_t at,unsigned width,int sequential,uint32_t*value){Probe*p=u;*value=0;if(swi_trace && !sequential)fprintf(stderr,"[dma] clocks=%llu ch=%u src=%08x\n",(unsigned long long)nimbushost_agb_cpu(p->machine)->cycles,channel,at);if(!nimbus_gba_mmio_dma_unit(&p->io,channel)){p->eeprom_dma_fault=1;return 0;}return dma_access(p,at,width,sequential,0,value);}
static int dma_write(void*u,unsigned channel,uint32_t at,unsigned width,int sequential,uint32_t value){(void)channel;Probe*p=u;int ok=dma_access(p,at,width,sequential,1,&value);if(ok)p->dma_units++;return ok;}
static void dma_complete(void*u,unsigned channel,int irq){Probe*p=u;if(!nimbus_gba_mmio_dma_complete(&p->io,channel,irq))p->eeprom_dma_fault=1;}
static NimbusAgbExit boundary(void*u,NimbusAgbCpu*c,uint64_t*deadline){
 Probe*p=u;(void)deadline;p->boundaries++;if(accepted_bits)note_pc(c->r[15],(c->cpsr>>5)&1);if(trace && !(p->boundaries&0xffff))fprintf(stderr,"progress boundaries=%llu clocks=%llu PC=%08x halt=%u\n",(unsigned long long)p->boundaries,(unsigned long long)c->cycles,c->r[15],c->halted);NimbusGbaDmaBus bus={p,dma_read,dma_write,dma_complete};
 while(nimbus_gba_dma_busy(&p->io.dma)){if(nimbus_gba_dma_step(&p->io.dma,&bus)<0)return NIMBUS_AGB_EXIT_BUS_FAULT;c->fetch_sequential=0;}
 sample_frame(p);if(p->done)return NIMBUS_AGB_EXIT_EVENT;
 if(n_sample_pcs && p->digests && sample_pc_hit(c->r[15],c->cpsr)){write_sample(p);if(p->done)return NIMBUS_AGB_EXIT_EVENT;} /* before-edge: r[15] is the next instruction */
 if(p->link.start_requested)return NIMBUS_AGB_EXIT_EVENT;
 if(nimbus_gba_irq_asserted(&p->io.irq) && !(c->cpsr&NIMBUS_AGB_I)){p->irq_entries++;if(swi_trace)fprintf(stderr,"[irq] clocks=%llu line=%u\n",(unsigned long long)c->cycles,p->io.lcd.line);return nimbushost_agb_irq(p->machine);}
 if(p->io.halt){c->halted=1;return NIMBUS_AGB_EXIT_HALT;}
 return NIMBUS_AGB_EXIT_CONTINUE;
}
static int irq_schedule(void*u,NimbusAgbCpu*c,int returning){Probe*p=u;(void)c;if(returning)p->irq_returns++;nimbus_gba_bus_break(&p->io.bus);return 1;}
static int bios_begin(void*u,NimbusAgbCpu*c,unsigned service){Probe*p=u;p->services++;p->last_service=service;if(swi_trace && (service==0x11 || service==0x12)){ /* mirror the host's stream walk to show the counts behind the charged cost */
  NimbusGbaMemory* mem=nimbushost_agb_memory(p->machine);uint32_t header,at=c->r[0]&~3u,out=0,lit=0,mat=0,mb=0;
  if(nimbus_gba_memory_read(mem,at,4,&header)){const uint32_t size=header>>8;at+=4;
   while(out<size){uint32_t flags;if(!nimbus_gba_memory_read(mem,at++,1,&flags))break;
    for(unsigned bit=0;bit<8 && out<size;bit++){if(flags&(0x80u>>bit)){uint32_t b;if(!nimbus_gba_memory_read(mem,at,1,&b))break;const uint32_t n=(b>>4)+3;out+=n;mat++;mb+=n;at+=2;}else{out++;lit++;at++;}}}
   fprintf(stderr,"[lz77] src=%08x size=%u lit=%u match=%u mbytes=%u model=%u\n",c->r[0],size,lit,mat,mb,nimbus_agb_bios_timing_lz77(service,lit,mat,mb));}}if(sample_at_wait && service==5 && p->digests && !p->done)write_sample(p);if(swi_trace)fprintf(stderr,"[swi] clocks=%llu lcd_frame=%llu line=%u svc=%02x r0=%08x r1=%08x r2=%08x lr=%08x\n",(unsigned long long)c->cycles,(unsigned long long)p->io.lcd.frames,p->io.lcd.line,service,c->r[0],c->r[1],c->r[2],c->r[14]);for(unsigned i=0;i<3;i++)p->last_inputs[i]=c->r[i];if(service==1)p->reset_flags=c->r[0];nimbus_gba_bus_break(&p->io.bus);return 1;}
static int bios_end(void*u,NimbusAgbCpu*c,unsigned service,NimbusAgbBiosResult result){Probe*p=u;(void)service;if(swi_trace)fprintf(stderr,"[swi-end] clocks=%llu svc=%02x\n",(unsigned long long)c->cycles,service);nimbus_gba_bus_break(&p->io.bus);return result==NIMBUS_AGB_BIOS_OK;}
static int reset_devices(void*u,NimbusAgbCpu*c,unsigned flags){Probe*p=u;(void)c;return nimbus_gba_mmio_reset_devices(&p->io,flags);}
int main(int argc,char**argv){
 setvbuf(stdout,NULL,_IOLBF,0);trace=getenv("NIMBUS_NATIVE_PROBE_TRACE")!=NULL;swi_trace=getenv("NIMBUS_NATIVE_PROBE_SWI_TRACE")!=NULL;const char* configured_limit=getenv("NIMBUS_NATIVE_PROBE_LIMIT");if(configured_limit){char* end;limit=strtoull(configured_limit,&end,0);if(!limit || *end)return 2;}
 /* Optional cartridge EEPROM (512 B or 8 KB chip): NIMBUS_NATIVE_PROBE_EEPROM_BYTES selects the chip; NIMBUS_NATIVE_PROBE_SAVE names a
  * READ-ONLY source save (BLOCK_LE64 layout, padded container) that is copied into NIMBUS_NATIVE_PROBE_SAVE_WORK (required with a
  * source; all writes go there). Without the first variable no EEPROM is attached and 0x0D accesses stay unsupported, as before. */
 const char* eeprom_bytes_text=getenv("NIMBUS_NATIVE_PROBE_EEPROM_BYTES");const char* save_source=getenv("NIMBUS_NATIVE_PROBE_SAVE");const char* save_work=getenv("NIMBUS_NATIVE_PROBE_SAVE_WORK");
 int phase_model_flag=0,handover=0;const char* script=NULL;const char* digests_path=NULL;long frame_limit=0;long dump_frame=-1;const char* dump_dir=NULL;
 static const char usage[]="usage: native_host_boot_boundary ROM [--phase-model] [--handover] [--input SCRIPT] [--digests FILE] [--frames N] (DEVELOPMENT only)\n";
 for(int i=2;i<argc;i++){
  if(!strcmp(argv[i],"--phase-model"))phase_model_flag=1;
  else if(!strcmp(argv[i],"--handover"))handover=1;
  else if(!strcmp(argv[i],"--input") && i+1<argc)script=argv[++i];
  else if(!strcmp(argv[i],"--digests") && i+1<argc)digests_path=argv[++i];
  else if(!strcmp(argv[i],"--frames") && i+1<argc)frame_limit=atol(argv[++i]);
  else if(!strcmp(argv[i],"--dump-at") && i+2<argc){dump_frame=atol(argv[++i]);dump_dir=argv[++i];}
  else if(!strcmp(argv[i],"--sample-at-wait"))sample_at_wait=1;
  else if(!strcmp(argv[i],"--sample-at-pc") && i+1<argc){if(!parse_sample_pcs(argv[++i])){fprintf(stderr,"bad --sample-at-pc spec\n");return 2;}}
  else if(!strcmp(argv[i],"--accepted") && i+2<argc){if(!load_accepted(argv[++i])){fprintf(stderr,"cannot read accepted records\n");return 2;}newpc_log=fopen(argv[++i],"w");}
  else{fputs(usage,stderr);return 2;}
 }
 if(argc<2){fputs(usage,stderr);return 2;}
 if(sample_at_wait && n_sample_pcs){fprintf(stderr,"--sample-at-wait and --sample-at-pc are mutually exclusive\n");return 2;}
 if(script && !load_script(script)){fprintf(stderr,"cannot read the input script %s\n",script);return 2;}
 FILE*f=fopen(argv[1],"rb");if(!f)return 2;fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);
 if(size<=0 || size>0x2000000){fclose(f);return 2;}unsigned char*rom=malloc((size_t)size);
 if(!rom || fread(rom,1,(size_t)size,f)!=(size_t)size){fclose(f);free(rom);return 2;}fclose(f);
 const NimbusAgbProgram* program=nimbus_agb_game_program();
 if(program->abi_version!=NIMBUS_AGB_PROGRAM_ABI || program->struct_size<sizeof *program || !program->pipeline_development || program->phase_model_version!=NIMBUS_AGB_PHASE_MODEL_VERSION || program->cpu_abi_version!=nimbus_agb_cpu_abi_version() || program->cpu_state_size!=nimbus_agb_cpu_state_size() || program->cpu_host_size!=nimbus_agb_cpu_host_size()){fprintf(stderr,"native program/CPU ABI mismatch\n");free(rom);return 2;}
 printf("native DEVELOPMENT program=%s ABI=%u CPUABI=%u phase=%u qualification=%u exact_ranges=%u RAMvariants=%u instructions=%u\n",program->game_id,program->abi_version,program->cpu_abi_version,program->phase_model_version,program->qualification_flags,program->code_range_count,program->ram_variant_count,program->instruction_variant_count);
 Probe p={0};p.phase_model=(unsigned)phase_model_flag;
 if(!nimbus_gba_link_init(&p.link,2) || !nimbus_gba_mmio_init(&p.io,&p.link,0,NULL)){free(rom);return 2;} // port 1 absent: solo SD stays low
 if(eeprom_bytes_text){
  unsigned eeprom_bytes=(unsigned)strtoul(eeprom_bytes_text,NULL,0);
  if(eeprom_bytes!=NIMBUS_GBA_EEPROM_512 && eeprom_bytes!=NIMBUS_GBA_EEPROM_8K){fprintf(stderr,"NIMBUS_NATIVE_PROBE_EEPROM_BYTES must be 512 or 8192\n");free(rom);return 2;}
  NimbusGbaEepromConfig ecfg={(size_t)size,eeprom_bytes,0};
  p.eeprom=nimbus_gba_eeprom_create(&ecfg);
  if(!p.eeprom || !nimbus_gba_mmio_attach_eeprom(&p.io,p.eeprom,(size_t)size)){fprintf(stderr,"EEPROM device creation/attach failed\n");free(rom);return 2;}
  if(save_source && !save_work){fprintf(stderr,"NIMBUS_NATIVE_PROBE_SAVE needs NIMBUS_NATIVE_PROBE_SAVE_WORK (the source is never written)\n");free(rom);return 2;}
  if(save_work){
   NimbusGbaEepromFiles files={save_source,NIMBUS_GBA_EEPROM_BLOCK_LE64,save_work,NIMBUS_GBA_EEPROM_BLOCK_LE64,8192,NULL,NULL,NULL};
   NimbusGbaEepromStatus st=nimbus_gba_eeprom_attach_files(p.eeprom,&files);
   if(st!=NIMBUS_GBA_EEPROM_OK){fprintf(stderr,"EEPROM save attach failed: status %d\n",(int)st);free(rom);return 2;}
  }
  printf("native EEPROM attached: chip=%u bytes source=%s working=%s (BLOCK_LE64, 8192-byte container)\n",eeprom_bytes,save_source?save_source:"(none)",save_work?save_work:"(none)");
 }
 NimbusHostAgbConfig cfg={0};cfg.rom=rom;cfg.rom_bytes=(size_t)size;cfg.devices=(NimbusGbaMemoryDevices){&p,device_read,device_write};
 cfg.user=&p;cfg.bus_cost=bus_cost;cfg.advance_devices=advance;cfg.boundary=boundary;
 cfg.bios_timing=getenv("NIMBUS_NATIVE_PROBE_NO_BIOS_TIMING")?NIMBUS_AGB_BIOS_TIMING_NONE:NIMBUS_AGB_BIOS_TIMING_ORACLE_V1; /* PROVISIONAL oracle-fitted service costs */
 cfg.irq_return_token_base=0xffff1000;cfg.swi_return_token_base=0xffff2000;cfg.irq_schedule=irq_schedule;cfg.reset_devices=reset_devices;cfg.bios_begin=bios_begin;cfg.bios_end=bios_end;
 p.machine=nimbushost_agb_create(&cfg);if(!p.machine){nimbus_gba_mmio_destroy(&p.io);free(rom);return 2;}
 if(!nimbushost_agb_boot(p.machine,0x08000000)){nimbushost_agb_destroy(p.machine);nimbus_gba_mmio_destroy(&p.io);free(rom);return 2;}
 if(handover && !nimbus_gba_mmio_apply_handover(&p.io)){fprintf(stderr,"hand-over state could not be applied\n");return 2;}
 if(digests_path){p.digests=fopen(digests_path,"w");if(!p.digests){fprintf(stderr,"cannot write %s\n",digests_path);return 2;}}
 p.frame_limit=frame_limit;p.dump_dir=dump_dir;p.dump_frame=dump_frame;apply_keys(&p,0);
 if(handover || digests_path || script)printf("native frame harness: handover=%d script=%s digests=%s frames=%ld\n",handover,script?script:"(none)",digests_path?digests_path:"(none)",frame_limit);
 NimbusAgbExit exit;unsigned calls=0;uint64_t halt_idles=0,halt_wakes=0;do{
  NimbusAgbCpu* state=nimbushost_agb_cpu(p.machine);uint64_t before=state->cycles;uint32_t previous_pc=state->r[15];
  exit=nimbushost_agb_run(p.machine,program->dispatch,limit);
  if(exit==NIMBUS_AGB_EXIT_EVENT && state->cycles==before && state->r[15]==previous_pc){printf("stopped native EVENT without progress PC=%08x halt=%u\n",state->r[15],state->halted);break;}
  if(exit==NIMBUS_AGB_EXIT_HALT){
   /* The CPU is halted (HALTCNT or an IntrWait/VBlankIntrWait continuation): idle the devices to their next event, service
    * DMA that becomes ready, and wake on an unmasked IRQ. Clock and devices advance together; nothing is executed meanwhile. */
   int woke=0;
   while(!woke){
    NimbusGbaDmaBus bus={&p,dma_read,dma_write,dma_complete};
    while(nimbus_gba_dma_busy(&p.io.dma)){if(nimbus_gba_dma_step(&p.io.dma,&bus)<0){exit=NIMBUS_AGB_EXIT_BUS_FAULT;break;}state->fetch_sequential=0;}
    if(exit!=NIMBUS_AGB_EXIT_HALT || p.link.start_requested || p.budget_stop)break;
    if(nimbus_gba_irq_asserted(&p.io.irq) && !(state->cpsr&NIMBUS_AGB_I)){
     p.io.halt=0;p.irq_entries++;halt_wakes++;
     NimbusAgbExit r=nimbushost_agb_irq(p.machine);
     if(r!=NIMBUS_AGB_EXIT_CONTINUE){exit=r;break;}
     woke=1;exit=NIMBUS_AGB_EXIT_EVENT;break;
    }
    uint64_t next=nimbus_gba_mmio_next(&p.io);
    if(next<=state->cycles)next=state->cycles+1;
    if(next>limit){p.budget_stop=1;break;}
    halt_idles++;
    if(!advance(&p,state,next)){exit=NIMBUS_AGB_EXIT_BUS_FAULT;break;}
    state->cycles=next;
    sample_frame(&p);if(p.done)break;
   }
   if(!woke)break;
  }
  if(p.done){printf("stopped after %ld sampled frames\n",p.frame_index);break;}
  if(++calls==100000000u){printf("stopped bounded native host-call budget\n");break;}
 }while(exit==NIMBUS_AGB_EXIT_EVENT && !p.link.start_requested);
 printf("native halt service: idles=%"PRIu64" irq_wakes=%"PRIu64"\n",halt_idles,halt_wakes);
 NimbusAgbCpu*c=nimbushost_agb_cpu(p.machine);
 printf("native host mode=%s exit=%u completed_boundaries=%"PRIu64" clocks=%"PRIu64" next_pc=%08x cpsr=%08x services=%"PRIu64" halt=%u last_service=%02x reset_flags=%02x\n",p.phase_model?"UNQUALIFIED_PHASE_MODEL":"UNIT_COST",exit,p.boundaries,c->cycles,c->r[15],c->cpsr,p.services,c->halted,p.last_service,p.reset_flags);
 if(p.phase_model)printf("development ledger omits unqualified native BIOS/IRQ/DMA-startup internal overhead\n");
 printf("last BIOSresult=%u inputs=%08x,%08x,%08x DMAunits=%"PRIu64" IRQentries=%"PRIu64" IRQreturns=%"PRIu64" LCDframes=%"PRIu64" LCDline=%u\n",nimbushost_agb_last_bios(p.machine),p.last_inputs[0],p.last_inputs[1],p.last_inputs[2],p.dma_units,p.irq_entries,p.irq_returns,p.io.lcd.frames,p.io.lcd.line);
 if(p.budget_stop)printf("stopped at diagnostic clock budget during a phase; not a missing device\n");
 if(p.fault_width)printf("unsupported device %s address=%08x width=%u value=%08x\n",p.fault_write?"write":"read",p.fault_at,p.fault_width,p.fault_value);
 else if(exit==NIMBUS_AGB_EXIT_BUS_FAULT && !p.budget_stop)printf("last bus phase address=%08x width=%u write=%u access=%x\n",p.last_at,p.last_width,p.last_write,p.last_access);
 if(p.link.start_requested)printf("native serial transfer requested; qualified wire deadline required (not executed)\n");
 if(p.digests){fclose(p.digests);printf("native digests: %ld frames written to %s\n",p.frame_index,digests_path);}
 if(accepted_bits){printf("native instructions executed outside the accepted set: %llu (logged)\n",(unsigned long long)newpc_count);if(newpc_log)fclose(newpc_log);}
 printf("native bus policy counters: open_bus_reads=%llu rom_writes_ignored=%llu\n",(unsigned long long)nimbushost_agb_open_bus_reads(p.machine),(unsigned long long)nimbus_gba_memory_rom_writes_ignored(nimbushost_agb_memory(p.machine)));
 if(p.eeprom){
  const NimbusGbaEepromStats* s=nimbus_gba_eeprom_stats(p.eeprom);uint64_t gen=0;const int dirty=nimbus_gba_eeprom_dirty(p.eeprom,&gen);
  printf("native EEPROM stats: read_requests=%u writes_committed=%u bad_headers=%u stop_bit_ones=%u short=%u cancelled=%u abandoned=%u busy_reads=%u stray_writes=%u protocol_errors=%u transfers_rejected=%u dirty=%d busy=%d dma_hook_fault=%u\n",
   s->read_requests,s->writes_committed,s->bad_headers,s->stop_bit_ones,s->short_transactions,s->cancelled_transactions,s->abandoned_transactions,s->reads_while_busy,s->stray_writes,s->protocol_errors,s->transfers_rejected,dirty,nimbus_gba_eeprom_busy(p.eeprom,c->cycles),p.eeprom_dma_fault);
  if(save_work){NimbusGbaEepromStatus st=nimbus_gba_eeprom_flush(p.eeprom);printf("native EEPROM working save flush: status %d -> %s\n",(int)st,save_work);}
  nimbus_gba_eeprom_destroy(p.eeprom);
 }
 nimbushost_agb_destroy(p.machine);nimbus_gba_mmio_destroy(&p.io);free(rom);return 0;
}
