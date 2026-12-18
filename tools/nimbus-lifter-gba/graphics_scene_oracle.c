// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// DEVELOPMENT ONLY. Exports immutable hardware-memory snapshots and reference
// pixels for independent native GPU comparison. Never linked into a game host.
// Build alongside rt/agb_rt.h's reference includes; no native CPU dependency.
#define _GNU_SOURCE
static void capture_ppu(void*,int,int);
#define AGB_PPU_HOOK(g,x,y) capture_ppu((void*)(g),(x),(y))
#include "rt/agb_rt.h"
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif
#define RAW_BYTES 0x18860u
static uint8_t* scenes;
static uint8_t sprite_vram[0x8000],sprite_palette[512],sprite_oam[1024];
static uint8_t have[160];static int active,sprite_valid;static uint64_t frame_number;
static void put16(uint8_t* p,unsigned v){p[0]=v;p[1]=v>>8;}
static void put32(uint8_t* p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=v>>(i*8);}
static void capture_ppu(void* ptr,int x,int y){
 gba_t* g=ptr;
 // The reference evaluates OBJ for the following scanline at HBlank. Keep
 // that source epoch separate from BG's visible-line source epoch.
 if(x==GBA_LCD_HBLANK_START&&(y<159||y==227)){
  memcpy(sprite_vram,g->mem.vram+0x10000,0x8000);memcpy(sprite_palette,g->mem.palette+512,512);memcpy(sprite_oam,g->mem.oam,1024);sprite_valid=1;
 }
 if(!active||x!=0||y<0||y>=160||have[y])return;
 have[y]=1;uint8_t* raw=scenes+(size_t)y*RAW_BYTES;
 memcpy(raw,g->mem.vram,0x18000);memcpy(raw+0x18000,g->mem.palette,1024);memcpy(raw+0x18400,g->mem.oam,1024);memcpy(raw+0x18800,g->mem.io,0x60);
 const unsigned dc=gba_io_read16(g,GBA_DISPCNT),mode=dc&7;
 if(sprite_valid){unsigned start=mode>=3?0x4000:0;memcpy(raw+0x10000+start,sprite_vram+start,0x8000-start);memcpy(raw+0x18200,sprite_palette,512);memcpy(raw+0x18400,sprite_oam,1024);}
 // Normalize the effective source origin to screen-line-zero. The oracle's
 // internal affine accumulator already includes scanline/mosaic progression.
 for(unsigned bg=2;bg<4;bg++){
  const unsigned r=bg==2?0x20:0x30;int sy=y;
  if(gba_io_read16(g,GBA_BG0CNT+bg*2)&64){unsigned my=((gba_io_read16(g,GBA_MOSAIC)>>4)&15)+1;sy-=sy%(int)my;}
  int32_t rx=g->ppu.aff[bg-2].render_bgx-(int16_t)gba_io_read16(g,0x4000000+r+2)*sy;
  int32_t ry=g->ppu.aff[bg-2].render_bgy-(int16_t)gba_io_read16(g,0x4000000+r+6)*sy;
  put32(raw+0x18800+r+8,(uint32_t)rx&0xfffffff);put32(raw+0x18800+r+12,(uint32_t)ry&0xfffffff);
 }
 put16(raw+0x18800,(dc&~0xf00u)|(dc&g->ppu.dispcnt_pipeline[0]&0xf00u));
}
static int selected(unsigned f,unsigned every){return (f>=2700&&f<=3000&&f%10==0)||f==200||f==960||f==1080||f==1300||f==1600||f==1850||f==2050||f==2250||(f>=2400&&f%every==0);}
int main(int argc,char** argv){
 if(argc<4){fprintf(stderr,"usage: graphics_scene_oracle ROM PRIVATE_SAVE_COPY OUT_DIR [frames=4300] [capture_every=120]\n");return 2;}
 unsigned frames=argc>4?atoi(argv[4]):4300,every=argc>5?atoi(argv[5]):120;if(!every)every=120;
 scenes=calloc(160,RAW_BYTES);if(!scenes)return 1;
 static AgbMachine m;if(!agb_load(&m,argv[1],strcmp(argv[2],"-")?argv[2]:NULL))return 1;
#ifdef _WIN32
 _mkdir(argv[3]);
#else
 mkdir(argv[3],0755);
#endif
 uint64_t rs=0x91d9bdcc97f4a7c1ull;int hold=0;uint32_t combo=0;unsigned dumped=0;
 for(unsigned f=0;f<frames;f++){
  uint32_t keys=0;
  if((f>=980&&f<984)||(f>=1100&&f<1104))keys=AGB_START;
  else if(f>=1400&&f<1404)keys=AGB_A;
  else if(f>=1700&&f<1790&&(f-1700)%30<4)keys=AGB_DOWN;
  else if(f>=1850&&f<1854)keys=AGB_A;
  else if(f>1900&&f%14<3)keys=AGB_A;
  else if(f>1900&&f%97==50)keys=AGB_START;
  uint8_t* ram=m.gba->mem.wram1;uint32_t fp;memcpy(&fp,ram+0x2808+0xa4,4);int fight=fp>=0x08b00000&&fp<0x08c20000;
  if(fight){
   put16(ram+0x2720+0x2a,0x7fff);put16(ram+0x2808+0x2a,0x7fff);
   static const uint32_t moves[]={AGB_R|AGB_A,AGB_R|AGB_B,AGB_L|AGB_A,AGB_L|AGB_B,AGB_R|AGB_UP|AGB_A,AGB_R|AGB_DOWN|AGB_B,AGB_A|AGB_B,AGB_L|AGB_R,AGB_R,AGB_L,AGB_B,AGB_A};
   if(--hold<=0){rs^=rs<<13;rs^=rs>>7;rs^=rs<<17;combo=moves[(rs>>11)%(sizeof moves/sizeof *moves)];hold=6+(int)((rs>>40)%14);}keys=hold>4?combo:0;
  }
  if(fight&&f>=2700&&f<3000){uint32_t move=f<2800?(AGB_R|AGB_A):f<2900?(AGB_R|AGB_B):(AGB_L|AGB_A);keys=(f%24)<16?move:0;}
  active=selected(f,every);frame_number=f;memset(have,0,sizeof have);agb_set_keys(&m,keys);agb_run_frame(&m);active=0;
  if(!selected(f,every))continue;unsigned n=0;for(unsigned y=0;y<160;y++)n+=have[y]!=0;if(n!=160){fprintf(stderr,"frame %u missing %u lines\n",f,160-n);continue;}
  char path[2048];snprintf(path,sizeof path,"%s/frame-%06u.nagbo",argv[3],f);FILE* out=fopen(path,"wb");if(!out)return 1;
  uint8_t h[32]={0};memcpy(h,"NAGBORC1",8);put32(h+8,f);put32(h+12,160);put32(h+16,RAW_BYTES);put32(h+20,240*160*4);put32(h+24,fight);fwrite(h,1,32,out);
  for(unsigned y=0;y<160;y++){uint8_t r[16]={0};uint64_t tick=(uint64_t)f*280896+y*1232;for(unsigned i=0;i<8;i++)r[i]=tick>>(i*8);put16(r+8,y);put16(r+10,1);fwrite(r,1,16,out);fwrite(scenes+(size_t)y*RAW_BYTES,1,RAW_BYTES,out);}
  fwrite(m.gba->framebuffer,1,240*160*4,out);fclose(out);dumped++;printf("capture %u: mode%u fight%d %s\n",f,gba_io_read16(m.gba,GBA_DISPCNT)&7,fight,path);fflush(stdout);
 }
 printf("exported %u hardware scene frames; development reference pixels only\n",dumped);return dumped?0:1;
}
