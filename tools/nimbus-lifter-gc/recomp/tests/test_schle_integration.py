# Copyright (c) 2026 The Nimbus Project. All rights reserved.
from pathlib import Path
import unittest

from recomp import VERSION
from recomp.backend.header import sc_hle_declarations
from recomp.backend.module import emit as emit_module
from recomp.ir.effects import runtime_table
from recomp.replacements import load


class ScHleIntegrationTests(unittest.TestCase):
    def test_default_h6_registry_binds_owner_contract(self):
        root=Path(__file__).resolve().parents[1]
        registry=load(root/'replacements.yaml',VERSION)
        row=registry.sc_hle_policy(0x80169970)
        self.assertEqual(row['symbol'],'sagas_sc_hle')
        self.assertEqual(row['abi'],'host-n5-tristate-v1')
        self.assertTrue(row['default_enabled'])
        self.assertEqual(row['host_binary_sha256'],
                         '11f6c74cee77089f736a4900b45bc3780d71d50374ae06f0b0abda92dab7b0ac')
        self.assertIsNone(registry.sc_hle_policy(0x80001000))

    def test_hook_effect_is_candidate_only_and_conservative(self):
        with self.assertRaises(ValueError):runtime_table().lookup('nimbus_sc_hle_try')
        effect=runtime_table(sc_hle=True).lookup('nimbus_sc_hle_try')
        self.assertEqual(effect.reads,frozenset(('*',)))
        self.assertEqual(effect.writes,frozenset(('*',)))
        self.assertTrue(effect.may_raise and effect.may_dispatch)

    def test_header_and_module_export_one_null_hook_pointer(self):
        declarations=sc_hle_declarations()
        self.assertIn('extern int (*sagas_sc_hle)',declarations)
        self.assertIn('sagas_sc_hle ? sagas_sc_hle(cpu, cia) : 0',declarations)
        manifest={'cpu_namespace':'nimbus-r2','functions':[], 'entry':0x80001000,
                  'options':{'candidate_passes':['schle']},'context':{},'replacements':[],
                  'external_sources':[],'external_libraries':[],'hand_attachments':[]}
        text=emit_module(manifest,'GZEE70')
        self.assertEqual(text.count('(*sagas_sc_hle)(NimbusCPU *, u32)'),1)
        manifest['options']['candidate_passes']=[]
        self.assertNotIn('(*sagas_sc_hle)',emit_module(manifest,'GZEE70'))
