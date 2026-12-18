# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Synthetic fixed-bank lift/dispatch checks; no game payloads or emulator code.

Run with TMPDIR pointing outside tree. Native checks compile one small fixture
at a time and exercise actual generated C plus the kernel bank-switch guard.
"""
import csv
import hashlib
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

TOOL = Path(__file__).resolve().parents[1]
ROOT = TOOL.parents[2]
sys.path.insert(0, str(TOOL))
import discover
import emit
import image

BANK0, BANK1, STRIDE = 0x09000000, 0x09001000, 0x1000
FIELDS = ('name', 'file_bytes', 'afs_offset', 'sha256', 'header_id',
          'load_base', 'text_bytes', 'data_bytes', 'bss_bytes')


def member(ident, base, value, bss=0, ctor_end=0):
    header = [0x336F574D, ident, base, 12, 0, bss, 0, ctor_end] + [0] * 8
    return struct.pack('<16I3I', *header, 0x24020000 | value, 0x03E00008, 0)


def fixture(folder, blobs=None):
    blobs = blobs or [member(1, BANK0, 11), member(2, BANK0, 22), member(3, BANK1, 33)]
    archive, report = folder / 'archive.bin', folder / 'members.tsv'
    archive.write_bytes(b''.join(blobs))
    with report.open('w') as stream:
        writer = csv.DictWriter(stream, fieldnames=FIELDS, delimiter='\t')
        writer.writeheader()
        offset = 0
        for i, blob in enumerate(blobs):
            header = struct.unpack_from('<8I', blob)
            writer.writerow(dict(zip(FIELDS, (f'member{i}.bin', len(blob), offset,
                hashlib.sha256(blob).hexdigest(), header[1], header[2], header[3], header[4], header[5]))))
            offset += len(blob)
    return archive, report


class MwoIntake(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='nimbus-mwo-')
        self.folder = Path(self.temp.name)
        self.addCleanup(self.temp.cleanup)

    def test_header_ids_and_non_executable_header(self):
        archive, report = fixture(self.folder)
        overlays = image.load_mwo_overlays(archive, report, STRIDE, expected_count=3)
        self.assertEqual([o.module_id for o in overlays], [1, 2, 3])
        self.assertEqual(overlays[0].code, [(BANK0 + 64, BANK0 + 76)])
        self.assertIsNone(overlays[0].word(BANK0))
        self.assertEqual(overlays[2].meta['bank_region'], [BANK1, BANK1 + STRIDE])

    def test_partial_and_empty_manifests_reject(self):
        archive, report = fixture(self.folder)
        with self.assertRaisesRegex(ValueError, 'every member'):
            image.load_mwo_overlays(archive, report, STRIDE, expected_count=480)
        report.write_text('\t'.join(FIELDS) + '\n')
        with self.assertRaisesRegex(ValueError, 'every member'):
            image.load_mwo_overlays(archive, report, STRIDE)

    def test_changed_or_truncated_archive_rejects(self):
        archive, report = fixture(self.folder)
        raw = archive.read_bytes()
        archive.write_bytes(raw[:-1])
        with self.assertRaisesRegex(ValueError, 'differs from intake'):
            image.load_mwo_overlays(archive, report, STRIDE)
        archive.write_bytes(bytes([raw[0] ^ 1]) + raw[1:])
        with self.assertRaisesRegex(ValueError, 'differs from intake'):
            image.load_mwo_overlays(archive, report, STRIDE)

    def test_unsupported_relocation_metadata_rejects(self):
        cases = ([member(2, BANK0, 11)],
                 [member(1, BANK0, 11), member(1, BANK1, 22)],
                 [member(1, BANK0, 11, bss=4)],
                 [member(1, BANK0, 11, ctor_end=4)])
        for blobs in cases:
            with self.subTest(header=struct.unpack_from('<8I', blobs[-1])):
                archive, report = fixture(self.folder, blobs)
                with self.assertRaises(ValueError):
                    image.load_mwo_overlays(archive, report, STRIDE)


@unittest.skipUnless(shutil.which('clang-20'), 'clang-20 required for emitted C')
class NativeBanks(unittest.TestCase):
    def test_dispatch_uses_each_console_ram_and_detects_replacement(self):
        with tempfile.TemporaryDirectory(prefix='nimbus-mwo-native-') as name:
            folder = Path(name)
            archive, report = fixture(folder)
            overlays = image.load_mwo_overlays(archive, report, STRIDE)
            main = image.Image('main', 'F', 0)
            main.add_region(0x08804000, struct.pack('<3I', 0x24020007, 0x03E00008, 0))
            main.code = [(0x08804000, 0x0880400c)]
            main.entry = 0x08804000
            main.sha256 = hashlib.sha256(main.regions[0][1]).hexdigest()
            modules = []
            for im in [main] + overlays:
                im.overlay_region = (BANK0, BANK1 + STRIDE)
                if im.module_id:
                    im.extra_seeds = [(im.code[0][0], 'synthetic member entry')]
                modules.append((im, discover.Discovery(im, weak=False, gaps=False).run(discover.strong_seeds(im))))
            emitter = emit.Emitter(modules, game_id='SYNTHETIC', overlay_region=(BANK0, BANK1 + STRIDE))
            code, metadata = emitter.build(main.sha256)
            self.assertEqual(metadata['trap_candidates'], 0)
            (folder / 'core.c').write_text(code)
            streamed = emit.Emitter(modules, game_id='SYNTHETIC', overlay_region=(BANK0, BANK1 + STRIDE))
            ok, meta2 = streamed.build(main.sha256, output_path=str(folder / 'stream.c'))
            self.assertIs(ok, True)
            self.assertEqual(metadata, meta2)
            self.assertEqual(code.encode(), (folder / 'stream.c').read_bytes())
            (folder / 'harness.c').write_text(NATIVE_HARNESS)
            binary = folder / 'bank-test'
            subprocess.run(['clang-20', '-std=gnu11', '-O1', '-I', str(ROOT / 'runtime/nimbus-cpu-psp/include'),
                str(folder / 'core.c'), str(folder / 'harness.c'), '-o', str(binary)], check=True, capture_output=True)
            result = subprocess.run([str(binary), str(archive)], check=True, capture_output=True, text=True)
            self.assertIn('independent RAM, replacement, corruption, aliases and fresh RAM: PASS', result.stdout)

    def test_kernel_guard_checks_only_replaced_bank_including_diversions(self):
        with tempfile.TemporaryDirectory(prefix='nimbus-bank-guard-') as name:
            folder = Path(name)
            source = folder / 'guard.c'
            source.write_text(GUARD_HARNESS)
            kernel = ROOT / 'runtime/nimbus-psp-hle/src/kernel'
            includes = [ROOT / 'runtime/nimbus-cpu-psp/include', ROOT / 'runtime/nimbus-psp-hle/include', ROOT / 'host-n6', kernel]
            args = ['clang-20', '-std=gnu11', '-O1', '-g', '-ffunction-sections', '-fdata-sections',
                    '-fsanitize=address,undefined', '-fno-sanitize-recover=undefined']
            for path in includes:
                args.extend(['-I', str(path)])
            args.extend([str(source), str(kernel / 'k_sched.c'), '-Wl,--gc-sections', '-o', str(folder / 'guard')])
            subprocess.run(args, check=True, capture_output=True)
            result = subprocess.run([str(folder / 'guard')], check=True, capture_output=True, text=True)
            self.assertIn('bank guard and saved diversions: PASS', result.stdout)


NATIVE_HARNESS = r'''
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "nimbus_psp_lift.h"
#define B0 0x09000000u
#define B1 0x09001000u
struct NimbusPspMachine { NimbusPspMachineHead head; uint32_t trap, bank, id; int refuse; };
void nimbus_psp_trap(NimbusPspCtx* c, uint32_t k, uint32_t a, uint32_t w) { (void)a; (void)w; c->m->trap = k; }
void nimbus_psp_budget_expired(NimbusPspCtx* c) { c->budget = 0; }
int nimbus_psp_hle_call(NimbusPspCtx* c, uint32_t n) { (void)c; (void)n; abort(); }
int nimbus_psp_overlay_bank_enter(NimbusPspCtx* c, uint32_t bank, uint32_t id, uint32_t lo, uint32_t bytes) {
  assert(bytes == 0x1000 && lo == (bank ? B1 : B0)); c->m->bank = bank; c->m->id = id;
  return c->m->refuse ? NIMBUS_PSP_TRAP : NIMBUS_PSP_RUN;
}
static void run(struct NimbusPspMachine* m, uint8_t* mem, uint32_t pc, uint32_t value, uint32_t trap) {
  NimbusPspCtx c = {0}; c.mem = mem; c.m = m; c.pc = pc; c.r[31] = NIMBUS_PSP_PC_HALT; c.budget = 100;
  m->trap = 0; m->head.active_overlay = 999; nimbus_psp_game_dispatch(&c);
  assert(m->trap == trap); assert(m->head.active_overlay == 999);
  if (!trap && !m->refuse) { assert(c.r[2] == value); assert(c.pc == NIMBUS_PSP_PC_HALT); }
  if (m->refuse) { assert(c.r[2] == 0); assert(c.budget == 0); }
}
static uint8_t* memory(void) {
  void* p = mmap(0, NIMBUS_PSP_SPACE_BYTES, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE, -1, 0);
  assert(p != MAP_FAILED); return p;
}
int main(int argc, char** argv) {
  assert(argc == 2); uint8_t blobs[3][76]; FILE* f = fopen(argv[1], "rb"); assert(f);
  assert(fread(blobs, 76, 3, f) == 3); fclose(f);
  uint8_t* a = memory(); uint8_t* b = memory(); struct NimbusPspMachine ma = {0}, mb = {0};
  memcpy(a+B0, blobs[0], 76); memcpy(a+B1, blobs[2], 76);
  memcpy(b+B0, blobs[1], 76); memcpy(b+B1, blobs[2], 76);
  run(&ma,a,B0+64,11,0); assert(ma.bank == 0 && ma.id == 1);
  run(&ma,a,B1+64,33,0); assert(ma.bank == 1 && ma.id == 3);
  run(&mb,b,B0+64,22,0); assert(mb.id == 2); run(&ma,a,B0+64,11,0);
  memcpy(a+B0,blobs[1],76); run(&ma,a,B0+64,22,0); run(&ma,a,B1+64,33,0);
  run(&ma,a,0x80000000u|B0|64u,22,0);
  a[B0+64] ^= 1; run(&ma,a,B0+64,0,NIMBUS_PSP_TRAP_OVERLAY); memcpy(a+B0,blobs[1],76);
  a[B0+4] = 3; run(&ma,a,B0+64,0,NIMBUS_PSP_TRAP_OVERLAY); memcpy(a+B0,blobs[1],76);
  a[B0] = 0; run(&ma,a,B0+64,0,NIMBUS_PSP_TRAP_OVERLAY); memcpy(a+B0,blobs[1],76);
  run(&ma,a,B0+68,0,NIMBUS_PSP_TRAP_NO_ENTRY);
  ma.refuse = 1; run(&ma,a,B0+64,0,0); ma.refuse = 0;
  munmap(a,NIMBUS_PSP_SPACE_BYTES); a = memory();
  memcpy(a+B0,b+B0,0x2000); memset(&ma,0,sizeof ma); run(&ma,a,B0+64,22,0); run(&ma,a,B1+64,33,0);
  munmap(a,NIMBUS_PSP_SPACE_BYTES); munmap(b,NIMBUS_PSP_SPACE_BYTES);
  puts("independent RAM, replacement, corruption, aliases and fresh RAM: PASS"); return 0;
}
'''

GUARD_HARNESS = r'''
#include <assert.h>
#include "k_internal.h"
int npk_fail(NimbusPspKernel* k, NimbusPspMachineStop kind, const char* fmt, ...) {
  va_list ap; va_start(ap,fmt); vsnprintf(k->error,sizeof k->error,fmt,ap); va_end(ap); k->stop=kind; return NIMBUS_PSP_TRAP;
}
int main(void) {
  NimbusPspKernel* k = calloc(1,sizeof *k); assert(k); k->slot_base=0x09000000; k->slot_size=0x2000;
  NpkThread* t=&k->c.th[1]; t->used=1; t->uid=42; t->status=NIMBUS_PSP_THS_READY; strcpy(t->name,"other");
  t->ctx.pc=0x09001040;
  assert(nimbus_psp_kernel_overlay_switched(k,7,1,2)==-1);
  assert(nimbus_psp_kernel_overlay_bank_switched(k,7,1,2,0x09000000,0x1000)==0);
  t->ctx.pc=0x89000040; assert(nimbus_psp_kernel_overlay_bank_switched(k,7,1,2,0x09000000,0x1000)==-1);
  assert(strstr(k->error,"bank 09000000"));
  assert(nimbus_psp_kernel_overlay_bank_switched(k,42,1,2,0x09000000,0x1000)==0);
  t->ctx.pc=0x08804000; t->ndiv=1; t->div[0].ctx.pc=0x09000040;
  assert(nimbus_psp_kernel_overlay_bank_switched(k,7,1,2,0x09000000,0x1000)==-1);
  assert(strstr(k->error,"level 0")); t->div[0].ctx.pc=0x09001000;
  assert(nimbus_psp_kernel_overlay_bank_switched(k,7,1,2,0x09000000,0x1000)==0);
  t->ctx.pc=0x09000040; t->status=NIMBUS_PSP_THS_DORMANT;
  assert(nimbus_psp_kernel_overlay_bank_switched(k,7,1,2,0x09000000,0x1000)==0);
  t->status=NIMBUS_PSP_THS_DEAD;
  assert(nimbus_psp_kernel_overlay_bank_switched(k,7,1,2,0x09000000,0x1000)==0);
  free(k); puts("bank guard and saved diversions: PASS"); return 0;
}
'''


if __name__ == '__main__':
    unittest.main()
