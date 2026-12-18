# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import shutil
import subprocess
import tempfile
from pathlib import Path
import unittest

from recomp.ir.effects import Effects
from recomp.tests.c4_harness import adapt_runtime, stage, validate_stage


class EffectsFixture:
    sha256 = 'fixture-effects'
    def lookup(self, name):
        if name not in ('nimbus_ppc_pure', 'nimbus_ppc_observer', 'nimbus_ppc_exception',
                        'nimbus_ppc_raise_only'):
            raise ValueError('unknown runtime helper')
        reads = ('downcount',) if name.endswith(('observer', 'exception')) else ()
        return Effects(frozenset(reads), frozenset(),
                       name.endswith(('exception', 'raise_only')), False, False)


FIXTURE = '''
typedef unsigned u32;
enum { K_HELPER = 3, H_COUNT = 3 };
static const char* helper_names[H_COUNT] = {
    "ppc_pure", "ppc_observer", "ppc_exception"};
typedef struct { u32 kind, id, pc, argument, state, ram; long dc; } Ent;
static int ent_equal(const Ent* a, const Ent* b) {
    if (a->kind != b->kind || a->id != b->id || a->argument != b->argument) return 0;
    if (a->pc != b->pc || a->state != b->state || a->ram != b->ram) return 0;
    return a->dc == b->dc;
}
'''


class C4HarnessTests(unittest.TestCase):
    def test_policy_is_explicit_and_unknown_helpers_fail(self):
        changed, policy = adapt_runtime(FIXTURE, EffectsFixture())
        self.assertEqual([row['compare_downcount'] for row in policy], [False, True, True])
        self.assertIn('a->argument != b->argument', changed)
        self.assertIn('a->state != b->state', changed)
        self.assertIn('a->ram != b->ram', changed)
        with self.assertRaisesRegex(ValueError, 'unknown runtime helper'):
            adapt_runtime(FIXTURE.replace('ppc_pure', 'ppc_unknown'), EffectsFixture())

    def test_potential_fp_exception_does_not_make_entry_an_observer(self):
        _, policy = adapt_runtime(FIXTURE.replace('ppc_pure', 'ppc_raise_only'), EffectsFixture())
        self.assertFalse(policy[0]['compare_downcount'])

    def test_changed_comparator_refuses_adaptation(self):
        for changed in (FIXTURE.replace('a->dc == b->dc', '1'),
                        FIXTURE + '\n/* a->dc == b->dc */'):
            with self.assertRaisesRegex(ValueError, 'comparator changed'):
                adapt_runtime(changed, EffectsFixture())

    def test_stage_preserves_sources_and_refuses_reuse(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp); source = root / 'source'; (source / 'runtime').mkdir(parents=True)
            (source / 'difftest.py').write_text('# owned fixture\n')
            (source / 'runtime/dt.h').write_text('/* fixture */\n')
            (source / 'runtime/dt_rt.c').write_text(FIXTURE)
            report = stage(source, root / 'staged', EffectsFixture())
            self.assertEqual((source / 'runtime/dt_rt.c').read_text(), FIXTURE)
            self.assertEqual(report['before']['difftest.py'], report['after']['difftest.py'])
            self.assertNotEqual(report['before']['runtime/dt_rt.c'], report['after']['runtime/dt_rt.c'])
            self.assertFalse(report['qualified'])
            self.assertEqual(validate_stage(source, root / 'staged', EffectsFixture()), report)
            (root / 'staged/runtime/dt_rt.c').write_text(FIXTURE)
            with self.assertRaisesRegex(ValueError, 'unapproved change'):
                validate_stage(source, root / 'staged', EffectsFixture())
            with self.assertRaises(FileExistsError):
                stage(source, root / 'staged', EffectsFixture())

    @unittest.skipUnless(shutil.which('cc'), 'cc required')
    def test_compiled_comparison_retains_all_other_observations(self):
        source, _ = adapt_runtime(FIXTURE, EffectsFixture())
        driver = '''
#include <assert.h>
int main(void) {
    Ent a = {3, 0, 9, 5, 42, 123, 7}, b = a;
    assert(helper_names[0][0] == 'p');
    b.dc = 8;
    assert(ent_equal(&a, &b));
    for (unsigned id = 1; id < 5; ++id) {
        a.id = b.id = id;
        assert(!ent_equal(&a, &b));
    }
    a.id = b.id = 0;
    a.kind = b.kind = 1; assert(!ent_equal(&a, &b));
    a.kind = b.kind = 3;
    b.pc++; assert(!ent_equal(&a, &b)); b.pc--;
    b.argument++; assert(!ent_equal(&a, &b)); b.argument--;
    b.state++; assert(!ent_equal(&a, &b)); b.state--;
    b.ram++; assert(!ent_equal(&a, &b)); b.ram--;
    b.id++; assert(!ent_equal(&a, &b));
    return 0;
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'comparison.c'; path.write_text(source + driver)
            exe = Path(tmp) / 'comparison'
            subprocess.run(['cc', '-Wall', '-Wextra', '-Werror', str(path), '-o', str(exe)],
                           check=True, capture_output=True, text=True)
            subprocess.run([str(exe)], check=True, capture_output=True, text=True)
