// Read-only visual parity gate. No ROM/state mutation or remote-player render.
#include "rt/agb_module.h"
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#define FRAMES 1400
typedef struct {uint64_t ram[2],picture[2];} Digest;
static Digest reference[FRAMES];static uint64_t visual[FRAMES];
static uint32_t keys(int p,int f){
 if(!p)return (f>=30&&f<=33)||(f>=300&&f<=303)||(f>=700&&f<=703)?1:(f>=120&&f<=123)?8:0;
 for(int i=0;i<9;i++)if(f>=20+i*14&&f<=23+i*14)return 128;
 return (f>=166&&f<=169)||(f>=426&&f<=429)||(f>=740&&f<=743)?1:(f>=256&&f<=259)?8:0;
}
static uint64_t hash(const void* data,size_t n){const uint8_t* b=data;uint64_t h=0xcbf29ce484222325ull;while(n--)h=(h^*b++)*0x100000001b3ull;return h;}
static const NimbusAgbModule* load(const char* file){void* h=dlopen(file,RTLD_NOW|RTLD_LOCAL);if(!h){fprintf(stderr,"%s\n",dlerror());exit(1);}const NimbusAgbModule*(*get)(void)=dlsym(h,"nimbus_agb_get_module");if(!get)exit(2);return get();}
static void run(const NimbusAgbModule* c,const char* rom,const char* state,int view,int cel,int baseline){
 char error[300];NimbusAgbMachine* m[2]={c->create(rom,NULL,error,sizeof error),c->create(rom,NULL,error,sizeof error)};
 if(!m[0]||!m[1]||!c->link_pair(m[0],m[1])||!c->link_state_load(m[0],state)){fprintf(stderr,"setup failed: %s\n",c->state_error());exit(3);}
 const int scale=view==0?2:3;if(!baseline){c->set_scale(m[view],scale);c->set_look(m[view],cel);if(cel&&getenv("NIMBUS_TEST_PACK")){int tiles=c->set_pack(m[view],getenv("NIMBUS_TEST_PACK"));if(tiles<=0){fprintf(stderr,"HD pack did not load\n");exit(9);}fprintf(stderr,"HD pack: %d tiles for local view %d\n",tiles,view);}}
 int changed=0,enhanced=0,fight_frames=0;int16_t audio[4096];
 for(int f=0;f<FRAMES;f++){
  c->set_keys(m[0],keys(0,f));c->set_keys(m[1],keys(1,f));c->link_run_frame(m[0],m[1]);
  for(int p=0;p<2;p++){
   uint64_t ram=c->ram_digest(m[p]),picture=c->frame_digest(m[p]);
   if(baseline){reference[f].ram[p]=ram;reference[f].picture[p]=picture;}
   else if(ram!=reference[f].ram[p]||picture!=reference[f].picture[p]){fprintf(stderr,"DETERMINISM FAILURE frame=%d console=%d view=%d cel=%d\n",f,p,view,cel);exit(4);}
   while(c->audio_drain(m[p],audio,sizeof audio/sizeof *audio)){}
  }
  if(!baseline){int fight=c->fight_active(m[0])&&c->fight_active(m[1]);if(fight)fight_frames++;if(f<300&&fight){fprintf(stderr,"team selection misclassified as a fight\n");exit(7);}uint32_t width,height;int hd;const uint32_t* px=c->picture(m[view],&width,&height,&hd);
   if(f>3){if(width!=240u*scale||height!=160u*scale){fprintf(stderr,"missing enhanced local picture\n");exit(5);}enhanced++;}
   uint64_t v=hash(px,(size_t)width*height*4);if(!cel)visual[f]=v;else if(v!=visual[f])changed++;
  }
 }
 if(!baseline&&cel&&!changed){fprintf(stderr,"cel effect never reached local fighter picture\n");exit(6);}
 if(!baseline&&fight_frames<200){fprintf(stderr,"fight scene never identified\n");exit(8);}
 printf("PASS view=%d cel=%d baseline=%d enhanced_frames=%d cel_changed_frames=%d fight_frames=%d; both consoles' RAM/native frames match r1\n",view,cel,baseline,enhanced,changed,fight_frames);fflush(stdout);
 c->destroy(m[1]);c->destroy(m[0]);
}
int main(int argc,char** argv){if(argc!=5)return 2;const NimbusAgbModule* old=load(argv[1]);const NimbusAgbModule* next=load(argv[2]);run(old,argv[3],argv[4],0,0,1);for(int view=0;view<2;view++){run(next,argv[3],argv[4],view,0,0);run(next,argv[3],argv[4],view,1,0);}return 0;}
