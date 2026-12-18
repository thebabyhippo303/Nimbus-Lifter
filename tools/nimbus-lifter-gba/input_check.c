#include <sys/stat.h>
#include "host/agb_core_api.h"
#include "host/agb_gx_out.h"
#include <assert.h>
int main(void){
 assert(agx_keys_port(0)==0&&agx_keys_port(1)==0);
 SagasLivePad p={0};p.buttons=0x100;agx_on_pad(&p);assert(agx_keys_port(0)==AGB_A&&agx_keys_port(1)==0);
 p.port=1;p.buttons=0x200;agx_on_pad(&p);assert(agx_keys_port(1)==AGB_B&&agx_keys_port(0)==AGB_A);
 p.error=-1;p.x=127;p.y=-128;agx_on_pad(&p);assert(agx_keys_port(1)==0);
 p.port=3;p.error=0;agx_on_pad(&p);assert(agx_keys_port(1)==0);
 p.port=0;p.error=-1;agx_on_pad(&p);assert(agx_keys_port(0)==0);
 puts("PASS: independent remapped ports; unassigned/disconnected inputs stay neutral");return 0;
}
