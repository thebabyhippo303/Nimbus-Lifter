// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* test_lcache: the direct locked-cache path (sagas_lcache) against the MMIO hooks a host serves it with, for every
 * size at every offset around both ends of the 16 KiB window and at random offsets inside it.
 *
 * cc -O2 -std=gnu11 -fno-strict-aliasing -DNIMBUS_NO_FASTMEM -Iinclude
 *    tests/test_lcache.c tests/host_syms.c src/nimbus_cpu.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "nimbus_cpu.h"

static u8 hooked[0x4000], direct[0x4000];
static unsigned long hooks;
static u64 on_read(NimbusCPU* cpu, u32 addr, u8 size) {
    (void)cpu; hooks++;
    u64 v = 0;
    for (u8 i = 0; i < size; i++) v = v << 8 | (addr + i - 0xE0000000u < 0x4000u ? hooked[addr + i - 0xE0000000u] : 0xEE);
    return v;
}
static void on_write(NimbusCPU* cpu, u32 addr, u64 value, u8 size) {
    (void)cpu; hooks++;
    for (int i = size - 1; i >= 0; i--, value >>= 8) if (addr + (u32)i - 0xE0000000u < 0x4000u) hooked[addr + (u32)i - 0xE0000000u] = (u8)value;
}
static u64 load(NimbusCPU* c, u32 a, int n) { return n == 1 ? nimbus_mem_read8(c, a) : n == 2 ? nimbus_mem_read16(c, a) : n == 4 ? nimbus_mem_read32(c, a) : nimbus_mem_read64(c, a); }
static void store(NimbusCPU* c, u32 a, int n, u64 v) {
    if (n == 1) nimbus_mem_write8(c, a, (u8)v); else if (n == 2) nimbus_mem_write16(c, a, (u16)v); else if (n == 4) nimbus_mem_write32(c, a, (u32)v); else nimbus_mem_write64(c, a, v);
}
int main(void) {
    if (mmap(NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == MAP_FAILED) { perror("mmap"); return 1; }
    static NimbusCPU cpu;
    cpu.external_read = on_read; cpu.external_write = on_write;
    u64 z = 1; unsigned long n = 0;
    for (long i = 0; i < 400000; i++) {
        z = z * 6364136223846793005ull + 1442695040888963407ull;
        const int size = 1 << (z >> 60 & 3);
        const u32 at = i & 1 ? (u32)(z >> 20) & 0x3FFFu : i & 2 ? (u32)(z >> 20) % 16u : 0x4000u - 16u + (u32)(z >> 20) % 16u;
        const u32 ea = 0xE0000000u + at; const int inside = at + (u32)size <= 0x4000u;
        sagas_lcache = NULL; store(&cpu, ea, size, z); const u64 want = load(&cpu, ea, size);
        sagas_lcache = direct; const unsigned long before = hooks;
        if (inside) store(&cpu, ea, size, z); else for (u32 k = at; k < 0x4000u; k++) direct[k] = hooked[k];
        const u64 got = load(&cpu, ea, size);
        if (got != want || memcmp(hooked, direct, sizeof direct) || (inside && hooks != before) || (!inside && hooks == before)) {
            printf("FAIL %d bytes at %08x: direct %llx, hook %llx, hooks %lu\n", size, ea, (unsigned long long)got, (unsigned long long)want, hooks - before);
            return 1;
        }
        n++;
    }
    printf("test_lcache: PASS, %lu accesses\n", n);
    return 0;
}
