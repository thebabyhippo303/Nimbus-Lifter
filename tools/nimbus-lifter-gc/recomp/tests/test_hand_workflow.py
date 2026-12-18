# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import json
import importlib.util
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from types import SimpleNamespace
import unittest

from recomp.backend.hand import attach
from recomp.hand.catalog import Catalog, file_path
from recomp.replacements import Entry


class HandWorkflowTests(unittest.TestCase):
    def test_entry_policy_is_ordered_bounded_and_suffix_only_is_allowed(self):
        document = Catalog().data
        unit = next(row for row in document['units'] if row['address'] == '0x8024F4EC')
        self.assertEqual(unit['entries'], ['0x8024F540'])
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'registry.yaml'
            for entries in ([], ['0x8024F540', '0x8024F540'], ['0x8024F5F8'], ['0x8024F541']):
                changed = dict(document, units=[dict(unit, entries=entries)])
                path.write_text(json.dumps(changed))
                with self.assertRaises(ValueError): Catalog(path)
        entry = Entry(0x8024F4EC, 'hand', 'func_8024F4EC', True, False, 'fixture', {},
                      qualification={'entries': [0x8024F540]})
        self.assertEqual(entry.handled_entries, (0x8024F540,))

    @unittest.skipUnless(os.environ.get('NIMBUS_PREVIOUS_PRINTER'), 'previous owned printer snapshot required')
    def test_default_printer_hooks_preserve_all_raw_variant_bytes(self):
        from recomp.backend.cprint import emit
        from recomp.frontend.decode import TABLE
        from recomp.frontend.dol import Image, Section
        from recomp.frontend.ranges import FunctionRange
        from recomp.ir.build import build
        spec = importlib.util.spec_from_file_location('recomp.backend.hand_previous_printer',
                                                       os.environ['NIMBUS_PREVIOUS_PRINTER'])
        previous = importlib.util.module_from_spec(spec); spec.loader.exec_module(previous)
        checked = 0
        for opcode in TABLE:
            for mode in (0, 1, 1024, 1025):
                word = opcode.bits | (mode & (1 if opcode.record else 0)) | (mode & (1024 if opcode.overflow else 0))
                image = Image((Section(0, 0x80001000, word.to_bytes(4, 'big') + bytes.fromhex('4E800020'), True),), 0x80001000)
                fn = build(image, FunctionRange(0x80001000, 0x80001008))
                self.assertEqual(emit(fn, 'printer-hook-regression'), previous.emit(fn, 'printer-hook-regression'))
                checked += 1
        self.assertEqual(checked, len(TABLE) * 4)

    def test_directive_roster_has_forty_unique_units_and_gated_active_rows(self):
        catalog = Catalog()
        self.assertEqual(len(catalog.units), 40)
        for row in catalog.units:
            if row['status'] == 'active':
                self.assertTrue(all(row['gates'][gate] == 'pass' for gate in ('E3', 'E2', 'C9')))
        self.assertEqual(catalog.find('func_802E5CE8')['name'], 'GXLoadPosMtxImm')
        with self.assertRaisesRegex(ValueError, 'duplicate selected'):
            catalog.selected(['802E5CE8', 'func_802E5CE8'])
        with self.assertRaisesRegex(ValueError, 'relative'):
            file_path(catalog.root, '../runtime.c')

    def test_active_status_cannot_bypass_missing_gates(self):
        document = Catalog().data
        document['units'][0]['status'] = 'active'
        document['units'][0]['sources'] = ['unit.c']
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'registry.yaml'; path.write_text(json.dumps(document))
            with self.assertRaisesRegex(ValueError, 'requires E3/E2/C9'):
                Catalog(path)

    @unittest.skipUnless(shutil.which('cc'), 'cc required')
    def test_production_symbol_rename_survives_private_hand_include(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            unit = root / 'unit.c'
            unit.write_text('void func_80001000(NimbusCPU *cpu) { cpu->gpr[3] = 9; }\n')
            header = '''
typedef unsigned u32;
typedef struct {u32 pc, gpr[32];} NimbusCPU;
extern unsigned char nimbus_replacement_enabled_flags[1];
void func_80001000_base(NimbusCPU *);
'''
            (root / 'generated.h').write_text(header)
            base = '#include "generated.h"\nvoid func_80001000_base(NimbusCPU *cpu) { cpu->gpr[3] = 7; }\n'
            entry = SimpleNamespace(symbol='func_80001000', address=0x80001000, sources=[str(unit)])
            source, _ = attach(base, [], entry, 0)
            (root / 'unit_body.c').write_text(source)
            (root / 'driver.c').write_text('''
#include "generated.h"
#include <assert.h>
unsigned char nimbus_replacement_enabled_flags[1] = {1};
void D_func_80001000(NimbusCPU *);
int main(void) {
    NimbusCPU cpu = {0}; cpu.pc = 0x80001000;
    D_func_80001000(&cpu); assert(cpu.gpr[3] == 9);
    nimbus_replacement_enabled_flags[0] = 0;
    D_func_80001000(&cpu); assert(cpu.gpr[3] == 7);
    cpu.pc += 4; nimbus_replacement_enabled_flags[0] = 1;
    D_func_80001000(&cpu); assert(cpu.gpr[3] == 7);
    return 0;
}
''')
            obj = root / 'unit.o'; exe = root / 'probe'
            subprocess.run(['cc', '-Wall', '-Wextra', '-Werror',
                            '-Dfunc_80001000=D_func_80001000', '-c', str(root / 'unit_body.c'),
                            '-o', str(obj)], check=True, capture_output=True, text=True)
            subprocess.run(['cc', '-Wall', '-Wextra', '-Werror', str(root / 'driver.c'),
                            str(obj), '-o', str(exe)], check=True, capture_output=True, text=True)
            subprocess.run([str(exe)], check=True, capture_output=True, text=True)

    @unittest.skipUnless(shutil.which('cc'), 'cc required')
    def test_suffix_guard_routes_only_declared_entry_before_any_write(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp); unit = root / 'unit.c'
            unit.write_text('void func_80001000(NimbusCPU *cpu) { cpu->value = 9; }\n')
            header = 'typedef struct { unsigned pc, value; } NimbusCPU;\nextern unsigned char nimbus_replacement_enabled_flags[1];\n'
            (root / 'generated.h').write_text(header)
            base = '#include "generated.h"\nvoid func_80001000_base(NimbusCPU *cpu) { cpu->value = 7; }\n'
            entry = Entry(0x80001000, 'hand', 'func_80001000', True, False, 'fixture', {},
                          (str(unit),), b'\0' * 8, qualification={'entries': [0x80001004]})
            text, _ = attach(base, [], entry, 0); (root / 'body.c').write_text(text)
            (root / 'main.c').write_text('''
#include "generated.h"
#include <assert.h>
unsigned char nimbus_replacement_enabled_flags[1] = {1};
void func_80001000(NimbusCPU *);
int main(void) {
    for (unsigned pc=0x80001000; pc<=0x80001008; pc+=4) {
        NimbusCPU cpu={pc,0};func_80001000(&cpu);assert(cpu.value==(pc==0x80001004?9u:7u));
    }
    nimbus_replacement_enabled_flags[0]=0;
    NimbusCPU cpu={0x80001004,0};func_80001000(&cpu);assert(cpu.value==7);
    return 0;
}
''')
            exe = root / 'entry'
            subprocess.run(['cc', '-Wall', '-Wextra', '-Werror', str(root / 'body.c'),
                            str(root / 'main.c'), '-o', str(exe)], check=True, capture_output=True, text=True)
            subprocess.run([str(exe)], check=True, capture_output=True, text=True)
