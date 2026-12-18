// Pack replacement must invalidate cached tile pointers even within the same frame.
#define _GNU_SOURCE
static void agb_ppu_hook(void* gba, int x, int y);
#define AGB_PPU_HOOK(g, x, y) agb_ppu_hook((void*)(g), (x), (y))
#include "rt/agb_rt.h"
#include "rt/agb_hires.h"
#include <assert.h>
int main(void) {
  static gba_t gba;
  static AgbHdMemo memo;
  const uint64_t k = agb_hd_ctxkey(AGB_HD_EMPTY_KEY, AGB_HD_EMPTY_KEY,
      AGB_HD_EMPTY_KEY, AGB_HD_EMPTY_KEY, AGB_HD_EMPTY_KEY);
  AgbHdEnt first = {.key=k,.tile=1}, second = {.key=k,.tile=2};
  AgbHdPack pack = {.epoch=1,.nctx=1,.ctx=&first};
  AgbHdCtx ctx = {.P=&pack,.M=&memo,.gen=17,.n=2};
  assert(agb_hr_obj_ctx(&gba,&ctx,0,1,0,0,0,1,1,0,0,1,0)==&first);
  assert(agb_hr_text_ctx(&gba,&ctx,0,0,0,0,0,0,0,0)==&first);
  pack.ctx=&second; pack.epoch=2;
  assert(agb_hr_obj_ctx(&gba,&ctx,0,1,0,0,0,1,1,0,0,1,0)==&second);
  assert(agb_hr_text_ctx(&gba,&ctx,0,0,0,0,0,0,0,0)==&second);
  puts("PASS: sprite and background caches follow replacement pack within the same frame");
  return 0;
}
