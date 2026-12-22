/* Copyright (c) 2026 The Nimbus Project. All rights reserved.
 * Draws that a game opens itself (nimbus_hand_gx.h, ngx__own_draw): whole and store by store, behind state commands, with vertices from
 * other functions, larger than the buffer, and a hooked GXBegin as before.
 * gcc -std=gnu11 -O2 -I.. test_own_draws.c -o test_own_draws && ./test_own_draws */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define NIMBUS_OWN_DRAWS 1
#include "nimbus_hand_gx.h"
unsigned char sagas_gp_buf[4096 + 64]; unsigned sagas_gp_n;
static NimbusGxStream S; static NimbusGxCmd cmds[4096]; static uint32_t pay[1 << 20];
static unsigned char acc[1 << 18]; static unsigned acc_n; static int stops;
static void need(NimbusGxStream* s, uint32_t w) { (void)s; (void)w; puts("no room"); exit(1); }
/* as Kami's host_gx_lift does it */
static void lift(int mode) {
  const unsigned open = nimbus_gx_draw_open, n = sagas_gp_n;
  if (!open) return;
  if (acc_n + n >= open) {
    const unsigned used = open - acc_n; memcpy(acc + acc_n, sagas_gp_buf, used);
    ngx_draw(&S, acc[0], (uint32_t)acc[1] << 8 | acc[2], acc + 3, open - 3u); acc_n = 0;
    memmove(sagas_gp_buf, sagas_gp_buf + used, n - used); sagas_gp_n = n - used; nimbus_gx_draw_open = 0;
  } else if (mode == 1) stops++;
  else if (mode == 0) { memcpy(acc + acc_n, sagas_gp_buf, n); acc_n += n; sagas_gp_n = 0; }
}
static void put(const void* p, unsigned n) {     /* a store the hooks see as "may go on with a command" */
  ngx_gp_block_cont(p, n);
}
static void put8(unsigned v) { unsigned char b = (unsigned char)v; put(&b, 1); }
static void put16(unsigned v) { unsigned char b[2] = {v >> 8, v}; put(b, 2); }
static void put32(uint32_t v) { unsigned char b[4] = {v >> 24, v >> 16, v >> 8, v}; put(b, 4); }
static int bad;
static void check(const char* what, int ok) { printf("  %s %s\n", ok ? "ok  " : "BAD ", what); bad += !ok; }
static unsigned count(int type) { unsigned n = 0; for (NimbusGxCmd* c = cmds; c < S.cmd; c++) n += c->type == type; return n; }
static void clear(void) { S.cmd = cmds; S.pay = pay; }
int main(void) {
  S.cmd = S.cmd_begin = cmds; S.cmd_end = cmds + 4096; S.pay = S.pay_begin = pay; S.pay_end = pay + (1 << 20); S.need = need;
  nimbus_gx_stream = &S; nimbus_gx_lift = lift;
  for (int dedup = 0; dedup < 2; dedup++) {
    S.dedup = dedup; clear(); printf("dedup %d\n", dedup);
    uint32_t* d = ngx_scope_enter(1);            /* the SDK sets the format: position and colour, direct */
    unsigned char vcd[] = {8, 0x50, 0, 0, 0x22, 0, 8, 0x60, 0, 0, 0, 0, 8, 0x77, 0x40, 0x01, 0x40, 0x09, 8, 0x87, 0, 0, 0, 0, 8, 0x97, 0, 0, 0, 0};
    ngx_gp_block(vcd, sizeof vcd); ngx_scope_exit(d);
    const uint32_t v = ngx_vertex_size(S.cp[0x50], S.cp[0x60], S.cp[0x77], S.cp[0x87], S.cp[0x97]);
    printf("  vertex size %u\n", v); check("the format is known", v == 16 && count(NGX_CP) == (dedup ? 0u : 5u));  /* with dedup the same values again are dropped */
    clear(); d = ngx_scope_enter(2);              /* a game function draws four vertices, store by store */
    put8(0x87); put16(4); for (int i = 0; i < 4; i++) { put32(i); put32(0); put32(7); put32(0x87010203); }
    ngx_scope_exit(d);
    check("a whole draw", count(NGX_DRAW) == 1 && cmds[0].a == 0x87 && cmds[0].b == 64 && cmds[0].c == 4 && !sagas_gp_n && !nimbus_gx_draw_open);
    clear(); d = ngx_scope_enter(2);              /* a state command, a draw, and another draw right behind it */
    unsigned char bp[] = {0x61, 0x22, 1, 2, 3}; ngx_gp_block(bp, 5);
    for (int k = 0; k < 2; k++) { put8(0x9F); put16(3); for (int i = 0; i < 12; i++) put32(0x61000000u + i); }
    ngx_scope_exit(d);
    check("two draws behind a state command", count(NGX_BP) == 1 && count(NGX_DRAW) == 2 && !sagas_gp_n && !nimbus_gx_draw_open);
    clear(); d = ngx_scope_enter(2); put8(0x87); put16(8);      /* one function opens, others write the vertices */
    for (int i = 0; i < 8; i++) { uint32_t* e = ngx_scope_enter(2); put32(0); put32(0); put32(0); put32(0x08500000u); ngx_scope_exit(e); }
    ngx_scope_exit(d); lift(0);
    check("vertices from other functions", count(NGX_DRAW) == 1 && cmds[0].b == 128 && count(NGX_CP) == 0 && !sagas_gp_n && !nimbus_gx_draw_open);
    clear(); d = ngx_scope_enter(2); put8(0x87); put16(1000); for (int i = 0; i < 4000; i++) put32(i); ngx_scope_exit(d);
    d = ngx_scope_enter(1); ngx_gp_block(bp, 5); ngx_scope_exit(d);
    check("a draw larger than the buffer", count(NGX_DRAW) == 1 && cmds[0].b == 16000 && count(NGX_BP) == 1 && !sagas_gp_n && !nimbus_gx_draw_open);
    int same = 1; for (int i = 0; i < 4000; i++) { const unsigned char* q = (const unsigned char*)pay + 4 * i; same &= ngx__be32(q) == (uint32_t)i; }
    check("with its vertices in order", same);
    clear(); d = ngx_scope_enter(2); ngx_begin(0x87, 2, 16); for (int i = 0; i < 8; i++) put32(i); ngx_scope_exit(d); lift(0);
    check("a hooked GXBegin as before", count(NGX_DRAW) == 1 && cmds[0].b == 32 && !sagas_gp_n && !nimbus_gx_draw_open);
  }
  check("no draw was cut short", stops == 0); check("nothing went as raw bytes", count(NGX_FIFO_BYTES) == 0);
  puts(bad ? "BAD" : "ALL GOOD"); return bad != 0;
}
