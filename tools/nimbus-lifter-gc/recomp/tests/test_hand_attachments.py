# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Synthetic validation overlay integration; never qualifies providers or a game.

Remote only, like the other compiled recompiler contracts. The E3 test artifact
below is written only after a real compiled hand/base comparison passes. E2/C9
are explicitly absent. No canonical registry or active hand unit is changed.
"""
import copy
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

from recomp import VERSION
from recomp.backend import cprint, dispatch, hand, header, module, replacements as replacement_c
from recomp.frontend.dol import load as dol_load
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from recomp.ir.effects import runtime_table
from recomp.ir.verify import verify
from recomp.replacements import Entry, ExternalSource, Registry, parse, load
from recomp.tests.test_frontend import image_bytes
from recomp.tests.test_native_provider_support import fixture_manifest
from recomp.tests.test_hybrid_bridge_execution import BASE as BRIDGE_BASE
from recomp.backend.bridge_adapter import emit_support_from_registry
from recomp.backend.module import validate_native_provider_support

from recomp.workspace import PACKAGE_ROOT, SOURCE_ROOT

ROOT = SOURCE_ROOT
RUNTIME = ROOT / 'runtime/nimbus-cpu-r2'
GUEST = bytes.fromhex('386000014E800020')
START = 0x80001000


def digest(data):
    return hashlib.sha256(data).hexdigest()


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    pending = path.with_name(path.name + '.new')
    pending.write_bytes(text if isinstance(text, bytes) else text.encode())
    os.replace(pending, path)


def attachment(source='unit.c', **changes):
    row = {'address': START, 'kind': 'hand', 'wrapper': 'func_80001000',
           'default_enabled': True, 'has_calls': False, 'cycle_rule': 'same two guest cycles as base',
           'sources': [source], 'guest_bytes': GUEST.hex(), 'guest_sha256': digest(GUEST),
           'name': 'synthetic_addi_return', 'entries': [START],
           'preconditions': 'exact entry; gpr4 zero', 'state_written': ['gpr3', 'pc', 'downcount'],
           'exactness': 'whole CPU compared against owned base in compiled preflight',
           'tests': ['compiled synthetic preflight'], 'gain': 'unmeasured; validation only',
           'validated_emitter': VERSION, 'gates': {'E3': 'pass', 'E2': 'pending', 'C9': 'pending'},
           'gate_evidence': {'E3': {'path': 'e3.json', 'sha256': 'a' * 64}, 'E2': None, 'C9': None}}
    row.update(changes)
    return row


def document(row=None):
    return {'schema': 1, 'replacements': [], 'hand_attachments': [row or attachment()],
            'external_sources': [{'path': (row or attachment())['sources'][0], 'sha256': 'b' * 64,
                                  'role': 'hand', 'ownership': 'owner'}]}


class HandAttachmentMetadataTests(unittest.TestCase):
    def test_explicit_overlay_and_pending_only(self):
        data = document()
        with self.assertRaisesRegex(ValueError, 'passing E2'):
            parse(data, VERSION)
        registry = parse(data, VERSION, validation_overlay=True)
        self.assertEqual(registry.entries, ())
        self.assertEqual(registry.hand_control_index(START), 0)
        self.assertEqual(registry.hand_at(START).symbol, 'func_80001000')
        self.assertIsNone(registry.hand_at(START + 4))
        self.assertFalse(registry.manifest()['hand_validation']['qualified'])
        self.assertEqual(registry.manifest()['hand_validation']['pending'],
                         {'func_80001000': ['E2', 'C9']})
        for gates in ({'E3': 'pending', 'E2': 'pending', 'C9': 'pending'},
                      {'E3': 'pass', 'E2': 'failed', 'C9': 'pending'}):
            bad = copy.deepcopy(data); bad['hand_attachments'][0]['gates'] = gates
            with self.assertRaisesRegex(ValueError, 'E2/C9 pass or pending'):
                parse(bad, VERSION, validation_overlay=True)
        bad = copy.deepcopy(data)
        bad['hand_attachments'][0]['gate_evidence']['E2'] = {'path': 'fake.json', 'sha256': 'a' * 64}
        with self.assertRaisesRegex(ValueError, 'pending E2'):
            parse(bad, VERSION, validation_overlay=True)
        progressed = copy.deepcopy(data)
        progressed['hand_attachments'][0]['gates']['E2'] = 'pass'
        with self.assertRaisesRegex(ValueError, 'E2 evidence artifact'):
            parse(progressed, VERSION, validation_overlay=True)
        progressed['hand_attachments'][0]['gate_evidence']['E2'] = {'path':'e2.json','sha256':'c'*64}
        registry = parse(progressed, VERSION, validation_overlay=True)
        self.assertEqual(registry.attachment_validation()['pending'], {'func_80001000':['C9']})

    def test_duplicate_raw_units_and_source_ownership(self):
        data = document(); data['hand_attachments'] *= 2
        with self.assertRaisesRegex(ValueError, 'two raw hand'):
            parse(data, VERSION, validation_overlay=True)
        data = document(); data['hand_attachments'][0]['legacy_index'] = 0
        with self.assertRaisesRegex(ValueError, 'legacy bridge index'):
            parse(data, VERSION, validation_overlay=True)
        data = document(); data['external_sources'][0]['ownership'] = 'game_derived'
        with self.assertRaisesRegex(ValueError, 'owned hand source'):
            parse(data, VERSION, validation_overlay=True)
        data = document()
        data['external_sources'].append({'path': 'orphan.c', 'sha256': 'c' * 64,
                                         'role': 'hand', 'ownership': 'owner'})
        with self.assertRaisesRegex(ValueError, 'orphan hand source'):
            parse(data, VERSION, validation_overlay=True)
        legacy = Entry(START, 'hand', 'func_80001000', True, False, 'same', {})
        with self.assertRaisesRegex(ValueError, 'two raw hand'):
            Registry((legacy,), hand_attachments=(legacy,))

    def test_observer_critical_targets_are_rejected_at_registry_and_module_boundary(self):
        for address in (0x801D9420, 0x80228890):
            data = document(attachment(address=address, wrapper=f'func_{address:08X}'))
            data['context'] = {'native_provider_support': {'schema': 1}}
            with self.assertRaisesRegex(ValueError, 'NativeObserverPolicy'):
                parse(data, VERSION, validation_overlay=True)
            manifest = fixture_manifest()
            manifest['hand_attachments'] = [{'address': address}]
            with self.assertRaisesRegex(ValueError, 'NativeObserverPolicy'):
                validate_native_provider_support(manifest)

    def test_full_native_prefix_and_143_provider_binding_are_unchanged(self):
        manifest = fixture_manifest()
        data = copy.deepcopy(manifest); data['schema'] = 1
        native_indices = {5809, 5881, 5882, 5883, 5884}
        for index, row in enumerate(data['replacements']):
            row.update(kind='native' if index in native_indices else 'matched_c',
                       default_enabled=True, has_calls=index % 3 == 0, cycle_rule='synthetic fixture')
            row['provenance'].update(store_a_sha256='a' * 64, tweak_rules_version='synthetic')
        baseline = parse(data, VERSION).manifest()
        data['hand_attachments'] = [attachment()]
        data['external_sources'].append(document()['external_sources'][0])
        registry = parse(data, VERSION, validation_overlay=True)
        self.assertEqual(registry.manifest()['replacements'], baseline['replacements'])
        self.assertEqual(registry.context, baseline['context'])
        self.assertEqual(registry.legacy_count, 5935)
        self.assertEqual(registry.matched_count, 5930)
        self.assertEqual(registry.hand_control_index(START), 5935)
        checked = dict(manifest, **registry.manifest())
        self.assertTrue(validate_native_provider_support(checked))
        changed = copy.deepcopy(checked)
        changed['replacements'][100]['provenance']['accepted_provider_source'] = '/changed.c'
        with self.assertRaisesRegex(ValueError, 'source path differs'):
            validate_native_provider_support(changed)

    def test_empty_default_schema_and_old_hand_are_compatible(self):
        registry = parse({'schema': 1, 'replacements': []}, VERSION)
        self.assertNotIn('hand_attachments', registry.manifest())
        self.assertNotIn('hand_validation', registry.manifest())
        self.assertFalse(registry.validation_overlay)
        self.assertEqual(registry.controls, ())
        legacy = Entry(START, 'hand', 'func_80001000', True, False, 'same', {})
        registry = Registry((legacy,))
        self.assertEqual(registry.hand_control_index(START), 0)
        self.assertEqual(registry.hand_bases(), ('func_80001000',))


UNIT = r'''#include "nimbus_hand.h"
extern unsigned nimbus_test_hand_hits;
void func_80001000(NimbusCPU *cpu) {
    if (cpu->gpr[4]) {func_80001000_base(cpu);return;}
    ++nimbus_test_hand_hits;
    cpu->gpr[3]=1;
    cpu->downcount-=2;
    cpu->pc=cpu->lr;
}
'''

PREFLIGHT = r'''#include "generated.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
unsigned nimbus_test_hand_hits;
unsigned char nimbus_replacement_enabled_flags[]={1};
int main(void) {
    unsigned cases=0;
    for (unsigned exact=0;exact<2;++exact) {
        nimbus_ppc_set_fp_status_exact((int)exact);
        for (unsigned refusal=0;refusal<2;++refusal) {
            NimbusCPU cpu,base;memset(&cpu,0,sizeof(cpu));
            cpu.pc=0x80001000u;cpu.lr=0x80002000u;cpu.downcount=100;
            cpu.gpr[4]=refusal;cpu.msr=exact ? NIMBUS_MSR_FP : 0;
            memcpy(&base,&cpu,sizeof(base));func_80001000_base(&base);func_80001000(&cpu);
            assert(!memcmp(&cpu,&base,sizeof(cpu)));++cases;
        }
    }
    assert(nimbus_test_hand_hits==2);
    printf("synthetic E3 preflight: PASS cases=%u accepted=2 fallback=2\n",cases);
    return 0;
}
'''

# This support TU is independently written, compiled by the actual core builder,
# and exported for a tiny ctypes entry. No provider/game body or reference oracle.
SUPPORT = r'''#include "generated.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
unsigned nimbus_test_hand_hits;
static unsigned provider_calls,host_calls;
static int provider_handles,host_handles;
int synthetic_provider(NimbusCPU *cpu) {
    ++provider_calls;
    if (!provider_handles) return 0;
    cpu->gpr[3]=21;cpu->downcount-=7;cpu->pc=cpu->lr;return 1;
}
static bool synthetic_host(NimbusCPU *cpu,u32 address) {
    ++host_calls;
    if (!host_handles || address!=0x80001000u) return false;
    cpu->gpr[3]=31;cpu->downcount-=3;cpu->pc=cpu->lr;return true;
}
static void fresh(NimbusCPU *cpu,u32 pc,u32 refusal) {
    memset(cpu,0,sizeof(*cpu));cpu->pc=pc;cpu->lr=0x80002000u;cpu->downcount=100;
    cpu->gpr[3]=77;cpu->gpr[4]=refusal;cpu->host_call=synthetic_host;
}
static unsigned cases;
static void check(int primary,int enabled,int provider,int host,u32 pc,u32 refusal,
                  int cached,unsigned want_provider,unsigned want_host,unsigned want_hand,
                  u32 want_value,s64 want_downcount,NimbusFunction held) {
    assert(nimbus_control_set_role(0x80001000u,NIMBUS_CONTROL_PRIMARY,primary));
    assert(nimbus_control_set_role(0x80001000u,NIMBUS_CONTROL_HAND,enabled));
    provider_handles=provider;host_handles=host;
    provider_calls=host_calls=nimbus_test_hand_hits=0;
    NimbusCPU cpu,base;fresh(&cpu,pc,refusal);memcpy(&base,&cpu,sizeof(base));
    if (cached) held(&cpu); else assert(nimbus_call(&cpu,pc));
    assert(provider_calls==want_provider && host_calls==want_host);
    assert(nimbus_test_hand_hits==want_hand);
    assert(cpu.gpr[3]==want_value && cpu.downcount==want_downcount && cpu.pc==cpu.lr);
    if (!want_value || want_value==1 || want_value==77) {
        func_80001000_base(&base);
        assert(!memcmp(&cpu,&base,sizeof(cpu)));
    }
    ++cases;
}
__attribute__((visibility("default"))) int nimbus_test_routing(void) {
    const char *mask=getenv("HY_DISABLE");
    const int disabled=mask && (!strcmp(mask,"all") || !strcmp(mask,"80001000"));
    assert(nimbus_replacement_count==1 && hy_repl_count==0);
    assert(nimbus_control_count==2 && nimbus_hand_count==1);
    assert(nimbus_replacement_enabled_flags[0]==!disabled && nimbus_replacement_enabled_flags[1]==!disabled);
    assert(&hy_enabled[0]==&nimbus_replacement_enabled_flags[0]);
    assert(nimbus_replacement_index(0x80001000u)==0 && nimbus_hand_index(0x80001000u)==1);
    assert(nimbus_hand_index(0x80001004u)==-1);
    assert(nimbus_control_roles[0]==0 && nimbus_control_roles[1]==1);
    NimbusFunction held=nimbus_lookup(0x80001000u);assert(held);
    check(1,1,1,1,0x80001000u,0,0,1,0,0,21,93,held);
    check(1,1,0,1,0x80001000u,0,0,1,1,0,31,97,held);
    check(1,1,0,0,0x80001000u,0,0,1,1,1,1,98,held);
    check(1,0,0,0,0x80001000u,0,0,1,1,0,1,98,held);
    check(0,1,1,0,0x80001000u,0,0,0,1,1,1,98,held);
    check(0,0,1,0,0x80001000u,0,0,0,1,0,1,98,held);
    check(1,1,0,0,0x80001000u,1,0,1,1,0,1,98,held);
    check(1,1,1,0,0x80001004u,0,0,0,1,0,77,100,held);
    /* Cached raw pointers intentionally bypass dispatch; test only their own
       current hand guard, never invent a cached provider/HLE routing path. */
    check(0,0,0,0,0x80001000u,0,1,0,0,0,1,98,held);
    check(0,1,0,0,0x80001000u,0,1,0,0,1,1,98,held);
    check(0,1,0,0,0x80001004u,0,1,0,0,0,77,100,held);
    hy_enabled[0]=1;assert(nimbus_replacement_enabled_flags[1]==1);
    hy_enabled[0]=0;assert(nimbus_replacement_enabled_flags[1]==1);
    nimbus_control_disable_address(0x80001000u);
    assert(!nimbus_replacement_enabled_flags[0] && !nimbus_replacement_enabled_flags[1]);
    assert(!nimbus_control_set_role(0x80001004u,NIMBUS_CONTROL_HAND,1));
    assert(!nimbus_control_set_role(0x80001000u,99,1));
    printf("owned overlay routing: PASS cases=%u\n",cases);
    return (int)cases;
}
'''


HYBRID_DRIVER = r'''#include "generated.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
unsigned nimbus_test_hand_hits;
static unsigned provider_calls,host_calls,cases;
static int provider_handles,host_mask;
int hy_80001000(NimbusCPU *cpu) {
    ++provider_calls;
    if (!provider_handles) return 0;
    cpu->gpr[3]=21;cpu->downcount-=7;cpu->pc=cpu->lr;return 1;
}
static bool host(NimbusCPU *cpu,u32 address) {
    ++host_calls;
    if (!((host_mask&1) && address==0x80001000u) &&
        !((host_mask&2) && address==0x1000u)) return false;
    cpu->gpr[3]=31;cpu->downcount-=3;cpu->pc=cpu->lr;return true;
}
static void fresh(NimbusCPU *cpu,u32 pc,u32 refusal) {
    memset(cpu,0,sizeof(*cpu));cpu->pc=pc;cpu->lr=0x80002000u;
    cpu->ram_size=0x01800000u;cpu->downcount=100;
    cpu->gpr[3]=77;cpu->gpr[4]=refusal;cpu->host_call=host;
}
static void route_case(int primary,int hand_enabled,int handles,int host_handles,
                       u32 address,u32 refusal,unsigned want_provider,unsigned want_host,
                       unsigned want_hand,u32 value,s64 downcount,NimbusCPU *output) {
    assert(nimbus_control_set_role(0x80001000u,NIMBUS_CONTROL_PRIMARY,primary));
    assert(nimbus_control_set_role(0x80001000u,NIMBUS_CONTROL_HAND,hand_enabled));
    provider_handles=handles;host_mask=host_handles;
    provider_calls=host_calls=nimbus_test_hand_hits=0;
    NimbusCPU cpu;fresh(&cpu,address,refusal);
    assert(nimbus_call(&cpu,address));
    assert(provider_calls==want_provider && host_calls==want_host && nimbus_test_hand_hits==want_hand);
    assert(cpu.gpr[3]==value && cpu.pc==cpu.lr && cpu.downcount==downcount && !cpu.exception);
    if(output)memcpy(output,&cpu,sizeof(cpu));
    ++cases;
}
static void run_contract(void) {
    const char *mask=getenv("HY_DISABLE");
    const int disabled=mask && (!strcmp(mask,"all") || !strcmp(mask,"80001000"));
    assert(nimbus_replacement_count==1 && hy_repl_count==1);
    assert(nimbus_control_count==2 && nimbus_hand_count==1);
    assert(nimbus_replacement_enabled_flags[0]==!disabled && nimbus_replacement_enabled_flags[1]==!disabled);
    assert(hy_repl_addrs[0]==0x80001000u && sagas_hybrid_has_calls[0]==1);
    assert(&hy_enabled[0]==&nimbus_replacement_enabled_flags[0]);
    assert(nimbus_replacement_index(0x80001000u)==0 && nimbus_hand_index(0x80001000u)==1);
    assert(nimbus_hand_index(0x80001004u)==-1);
    assert(nimbus_control_roles[0]==0 && nimbus_control_roles[1]==1);
    NimbusFunction held=nimbus_lookup(0x80001000u);assert(held);
    NimbusCPU accepted,base,refused,refused_base;
    route_case(1,1,1,1,0x80001000u,0,1,0,0,21,93,0);
    route_case(1,1,0,1,0x80001000u,0,1,1,0,31,97,0);
    route_case(1,1,0,0,0x80001000u,0,1,1,1,1,98,&accepted);
    route_case(1,0,0,0,0x80001000u,0,1,1,0,1,98,&base);
    assert(!memcmp(&accepted,&base,sizeof(base)));
    route_case(0,1,1,0,0x80001000u,0,0,1,1,1,98,0);
    route_case(0,0,1,0,0x80001000u,0,0,1,0,1,98,0);
    route_case(1,1,0,0,0x80001000u,1,1,1,0,1,98,&refused);
    route_case(1,0,0,0,0x80001000u,1,1,1,0,1,98,&refused_base);
    assert(!memcmp(&refused,&refused_base,sizeof(refused)));
    route_case(1,1,1,0,0x80001004u,0,0,1,0,77,100,0);
    route_case(1,1,1,0,0x1000u,0,1,1,0,21,93,0);
    route_case(1,1,0,1,0x1000u,0,1,2,0,31,97,0);
    route_case(1,1,0,0,0x1000u,0,1,2,1,1,98,0);
    route_case(0,1,1,0,0x1000u,0,0,2,1,1,98,0);
    route_case(1,1,1,2,0x1000u,0,0,1,0,31,97,0);
    assert(nimbus_control_set_role(0x80001000u,NIMBUS_CONTROL_PRIMARY,1));
    memset(hy_enabled,0,hy_repl_count);
    assert(!nimbus_replacement_enabled_flags[0] && nimbus_replacement_enabled_flags[1]);
    /* Holding a raw pointer grants no bypass of provider/host priority. These
       three direct calls test only the wrapped raw pointer's live hand guard. */
    NimbusCPU cpu;fresh(&cpu,0x80001000u,0);nimbus_test_hand_hits=0;
    nimbus_replacement_enabled_flags[1]=0;held(&cpu);
    assert(!nimbus_test_hand_hits && cpu.gpr[3]==1 && cpu.downcount==98);++cases;
    fresh(&cpu,0x80001000u,0);nimbus_replacement_enabled_flags[1]=1;held(&cpu);
    assert(nimbus_test_hand_hits==1 && cpu.gpr[3]==1 && cpu.downcount==98);++cases;
    fresh(&cpu,0x80001004u,0);nimbus_test_hand_hits=0;held(&cpu);
    assert(!nimbus_test_hand_hits && cpu.gpr[3]==77 && cpu.downcount==100);++cases;
    nimbus_control_disable_address(0x80001000u);
    assert(!nimbus_replacement_enabled_flags[0] && !nimbus_replacement_enabled_flags[1]);
    printf("actual hybrid suffix routing: PASS cases=%u\n",cases);
}
extern int sagas_bridge_run(void (*loop)(void));
int main(int argc,char **argv) {
    (void)argv;
    if(argc>1)assert(sagas_bridge_run(run_contract));else run_contract();
    return 0;
}
'''


class HandAttachmentCompiledTests(unittest.TestCase):
    def run_command(self, command, *, env=None, success=True):
        result = subprocess.run(command, cwd=ROOT, env=env, text=True, capture_output=True)
        if success:
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        else:
            self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
        return result

    def test_real_emit_build_and_routing_with_pending_qualification(self):
        cc = os.environ.get('CC', 'clang-20')
        self.assertIsNotNone(shutil.which(cc), 'remote compiler required for compiled contract')
        with tempfile.TemporaryDirectory(prefix='nimbus-hand-overlay-') as temporary:
            root = Path(temporary); stage = root / 'preflight'; stage.mkdir()
            unit = root / 'unit.c'; write(unit, UNIT)
            image = dol_load(image_bytes()); function_range = FunctionRange(START, START + len(GUEST))
            function = build(image, function_range); verify(function, runtime_table('nimbus-r2'))
            base, mapping = cprint.emit(function, 'synthetic-E3', function_range.symbol + '_base')
            entry = Entry(START, 'hand', function_range.symbol, True, False, 'same', {}, (str(unit),), GUEST)
            source, _ = hand.attach(base, mapping, entry, 0)
            write(stage / 'generated.h', header.emit([function_range], START, 'synthetic-E3',
                (function_range.symbol,), 'extern unsigned char nimbus_replacement_enabled_flags[];'))
            write(stage / 'funcs/function.c', source); write(stage / 'preflight.c', PREFLIGHT)
            self.run_command([cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                '-DNIMBUS_NO_LEGACY_NAMES', '-DNIMBUS_NO_FASTMEM', '-ffp-contract=off', '-fno-fast-math',
                '-I' + str(RUNTIME / 'include'), '-I' + str(PACKAGE_ROOT / 'hand'), '-I' + str(stage),
                str(stage / 'funcs/function.c'), str(stage / 'preflight.c'), str(RUNTIME / 'src/nimbus_cpu.c'),
                '-lm', '-o', str(stage / 'preflight')])
            preflight = self.run_command([str(stage / 'preflight')])
            self.assertIn('PASS cases=4 accepted=2 fallback=2', preflight.stdout)
            receipt = {'schema': 1, 'gate': 'E3', 'pass': True, 'symbol': function_range.symbol,
                       'guest_sha256': digest(GUEST), 'emitter_version': VERSION,
                       'source_sha256': {'unit.c': digest(unit.read_bytes())},
                       'forced_fallback': True, 'fp_available': True, 'fp_unavailable': True,
                       'synthetic_only': True, 'qualified': False, 'observed_output': preflight.stdout}
            receipt_path = root / 'e3.json'; write(receipt_path, json.dumps(receipt))
            support = root / 'support.c'; write(support, SUPPORT)
            row = attachment(str(unit), gate_evidence={'E3': {'path': str(receipt_path),
                'sha256': digest(receipt_path.read_bytes())}, 'E2': None, 'C9': None})
            primary = {'address': START, 'kind': 'native', 'wrapper': 'synthetic_provider',
                       'default_enabled': True, 'has_calls': False, 'cycle_rule': 'synthetic seven cycles',
                       'sources': [str(support)]}
            data = {'schema': 1, 'replacements': [primary], 'hand_attachments': [row],
                    'external_sources': [{'path': str(path), 'sha256': digest(path.read_bytes()),
                        'role': role, 'ownership': 'owner'} for path, role in ((unit, 'hand'), (support, 'support'))]}
            spec = root / 'registry.json'; write(spec, json.dumps(data))
            # The real loader checks actual receipts before the CLI emission.
            self.assertEqual(load(spec, VERSION, validation_overlay=True).hand_control_index(START), 1)
            with self.assertRaisesRegex(ValueError, 'passing E2'):
                load(spec, VERSION)
            dol_path = root / 'synthetic.dol'; write(dol_path, image_bytes())
            ranges_path = root / 'ranges.tsv'
            write(ranges_path, 'addr\tend\tname\tkind\n80001000\t80001008\tsynthetic_addi_return\tmap\n')
            tree = root / 'tree'
            command = [sys.executable, '-m', 'recomp', 'emit', '--dol', str(dol_path),
                       '--replacements', str(spec), '--ranges', str(ranges_path),
                       '--out', str(tree), '--validation-overlay']
            self.run_command(command)
            manifest = json.loads((tree / 'manifest.json').read_text())
            self.assertFalse(manifest['hand_validation']['qualified'])
            self.assertEqual(manifest['hand_validation']['pending'], {'func_80001000': ['E2', 'C9']})
            self.assertEqual(len(manifest['replacements']), 1)
            self.assertEqual(len(manifest['hand_attachments']), 1)
            self.assertEqual(manifest['functions'][0]['hand'], 'func_80001000')
            build_out = root / 'build'
            build_command = [sys.executable, '-m', 'recomp.build_core', '--tree', str(tree),
                             '--out', str(build_out), '--game', 'TEST00', '--cc', cc, '--jobs', '1']
            refused = self.run_command(build_command, success=False)
            self.assertIn('passing E2', refused.stderr)
            self.run_command(build_command + ['--validation-overlay'])
            report = json.loads((build_out / 'BUILD.json').read_text())
            self.assertFalse(report['qualified'])
            self.assertEqual(report['hand_validation'], manifest['hand_validation'])
            self.assertNotIn(str(unit), report['sources'])  # included once; no standalone duplicate TU
            self.assertIn(str(unit), report['dependency_sha256'])
            self.assertIn(str(receipt_path), report['dependency_sha256'])
            for mask in (None, 'all', '80001000'):
                environment = dict(os.environ)
                if mask is None: environment.pop('HY_DISABLE', None)
                else: environment['HY_DISABLE'] = mask
                result = self.run_command([sys.executable, '-c',
                    'import ctypes,sys; m=ctypes.CDLL(sys.argv[1]); assert m.nimbus_test_routing()==11',
                    str(build_out / 'TEST00.so')], env=environment)
                self.assertIn('owned overlay routing: PASS cases=11', result.stdout)
            # An unattached hand C source must never become a standalone TU.
            orphan = root / 'orphan.c'; write(orphan, '#error orphan must never compile\n')
            orphan_manifest = copy.deepcopy(manifest)
            orphan_manifest['external_sources'].append({'path': str(orphan),
                'sha256': digest(orphan.read_bytes()), 'role': 'hand', 'ownership': 'owner'})
            original_manifest = (tree / 'manifest.json').read_text()
            write(tree / 'manifest.json', json.dumps(orphan_manifest))
            rejected = self.run_command(build_command + ['--validation-overlay'], success=False)
            self.assertIn('orphan hand source', rejected.stderr)
            write(tree / 'manifest.json', original_manifest)
            # A real receipt modification is rejected by the actual builder.
            write(receipt_path, '{}')
            rejected = self.run_command(build_command + ['--validation-overlay'], success=False)
            self.assertIn('E3 evidence SHA-256 mismatch', rejected.stderr)


    def test_actual_hybrid_bridge_with_suffix_hand_and_legacy_prefix(self):
        cc = os.environ.get('CC', 'clang-20')
        cxx = os.environ.get('CXX', 'clang++-20')
        self.assertIsNotNone(shutil.which(cc), 'remote C compiler required')
        self.assertIsNotNone(shutil.which(cxx), 'remote C++ compiler required')
        pinned = load(BRIDGE_BASE, VERSION)
        pinned.verify_external_libraries(BRIDGE_BASE.parent, 'x86_64-linux')
        yield_header = pinned.context['bridge_yield_header']
        yield_records = [source for source in pinned.external_sources if source.path == yield_header]
        self.assertEqual(len(yield_records), 1)
        with tempfile.TemporaryDirectory(prefix='nimbus-hybrid-hand-overlay-') as temporary:
            root = Path(temporary); bridge = root / 'bridge'; bridge.mkdir()
            unit = root / 'unit.c'; write(unit, UNIT)
            primary = Entry(START, 'matched_c', 'hy_80001000', True, True, 'synthetic', {})
            attachment_entry = Entry(START, 'hand', 'func_80001000', True, False,
                                     'same two guest cycles', {}, (str(unit),), GUEST)
            registry = Registry((primary,),
                external_sources=(*yield_records, ExternalSource(str(unit), digest(unit.read_bytes()), 'hand', 'owner')),
                context=pinned.context, hand_attachments=(attachment_entry,), validation_overlay=True)
            self.assertEqual(registry.hand_control_index(START), 1)
            function_range = FunctionRange(START, START + len(GUEST))
            function = build(dol_load(image_bytes()), function_range)
            verify(function, runtime_table('nimbus-r2'))
            base, mapping = cprint.emit(function, 'synthetic-hybrid-hand', function_range.symbol + '_base')
            attached, _ = hand.attach(base, mapping, attachment_entry, 1)
            write(root / 'funcs/function.c', attached)
            write(root / 'generated.h', header.emit([function_range], START, 'synthetic-hybrid-hand',
                (function_range.symbol,), replacement_c.declarations()))
            write(root / 'replacements.c', replacement_c.emit(registry, (START,)))
            write(root / 'dispatch.c', dispatch.emit([function_range], replacements_enabled=True, hybrid_bridge=True))
            write(root / 'module.c', module.emit({'cpu_namespace': 'nimbus-r2', 'entry': START,
                'functions': [{'start': START, 'end': START + len(GUEST)}]}, 'TEST00'))
            write(root / 'driver.c', HYBRID_DRIVER)
            for name, content in emit_support_from_registry(registry, root).items():
                write(bridge / name, content)
            sources = [root / name for name in ('replacements.c', 'dispatch.c', 'module.c', 'driver.c')]
            sources += [root / 'funcs/function.c', *sorted(bridge.glob('*.c')), RUNTIME / 'src/nimbus_cpu.c']
            strict = {'replacements.c', 'dispatch.c', 'module.c', 'driver.c', 'function.c', 'nimbus_cpu.c'}
            objects = []
            for index, source in enumerate(sources):
                obj = root / f'object-{index}.o'
                flags = ['-DNIMBUS_NO_LEGACY_NAMES'] if source.name in strict else []
                self.run_command([cc, '-std=c11', '-O2', '-fPIC', '-Wall', '-Wextra', '-Werror',
                    '-ffp-contract=off', '-fno-fast-math', '-DNIMBUS_NO_FASTMEM',
                    '-iquote', str(RUNTIME / 'include'), '-iquote', str(RUNTIME / 'src'),
                    '-I' + str(root), '-I' + str(RUNTIME / 'include'), '-I' + str(PACKAGE_ROOT / 'hand'),
                    '-I' + str(bridge), *flags, '-c', str(source), '-o', str(obj)])
                objects.append(obj)
            fiber = next(source for source in pinned.external_sources if source.role == 'fiber')
            self.assertEqual(digest(Path(fiber.path).read_bytes()), fiber.sha256)
            fiber_obj = root / 'context_boost.o'
            self.run_command([cxx, '-std=c++17', '-O2', '-fPIC', '-fno-exceptions', '-fno-rtti',
                              '-c', fiber.path, '-o', str(fiber_obj)])
            binary = root / 'driver'
            self.run_command([cxx, *map(str, objects), str(fiber_obj), pinned.external_libraries[0].path,
                              '-lm', '-o', str(binary)])
            for mask in (None, 'all', '80001000'):
                environment = dict(os.environ)
                if mask is None: environment.pop('HY_DISABLE', None)
                else: environment['HY_DISABLE'] = mask
                for mode in ([], ['--strand']):
                    result = self.run_command([str(binary), *mode], env=environment)
                    self.assertIn('actual hybrid suffix routing: PASS cases=17', result.stdout)


if __name__ == '__main__':
    unittest.main()
