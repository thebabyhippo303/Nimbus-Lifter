# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from recomp import VERSION, replacements
from recomp.backend.cprint import emit
from recomp.frontend.dol import load as load_dol
from recomp.frontend.ranges import FunctionRange
from recomp.hand.catalog import Catalog
from recomp.hand_export import export_catalog
from recomp.ir.build import build
from recomp.tests.test_frontend import image_bytes


def sha(data):
    return hashlib.sha256(data).hexdigest()


class HandExportTests(unittest.TestCase):
    def fixture(self, root, status='active', gates=None):
        hand=root/'hand';(hand/'units').mkdir(parents=True);(hand/'evidence').mkdir()
        header=Path(replacements.__file__).parent/'hand/nimbus_hand.h'
        (hand/'nimbus_hand.h').write_bytes(header.read_bytes())
        source=b'#include "nimbus_hand.h"\nvoid func_80001000(NimbusCPU *cpu) { func_80001000_base(cpu); }\n'
        (hand/'units/unit.c').write_bytes(source)
        image=image_bytes((0x38600001,0x4E800020))
        (root/'main.dol').write_bytes(image);(root/'main.map').write_text('80001000 8 sample\n')
        fn=build(load_dol(image),FunctionRange(0x80001000,0x80001008))
        normal=emit(fn,'fixture')[0]
        row={'address':'0x80001000','end':'0x80001008','name':'sample','kind':'guard','status':status,
             'sources':['units/unit.c'],'entries':['0x80001000'],'preconditions':'synthetic metadata fixture',
             'state_written':['pc'],'cycle_rule':'emitted base','exactness':'test-only metadata fixture',
             'tests':{'fixture':True},'gain':{'fixture':True},'validated_emitter':VERSION,
             'expected_guest_words':['38600001','4E800020'],
             'base_body_sha256':sha(normal.split('\n',1)[1].encode()),'applied_passes':[],'budget':256,
             'support_sha256':{'nimbus_hand.h':sha(header.read_bytes())},
             'gates':gates or {'E3':'pass','E2':'pass','C9':'pass'},'gate_evidence':{}}
        for gate,state in row['gates'].items():
            if state=='pending':
                row['gate_evidence'][gate]=None
                continue
            receipt={'schema':1,'gate':gate,'pass':True,'symbol':'func_80001000',
                     'guest_sha256':sha(bytes.fromhex('386000014E800020')),'emitter_version':VERSION,
                     'source_sha256':{'units/unit.c':sha(source)},
                     **{key:row[key] for key in ('support_sha256','base_body_sha256','applied_passes','budget')}}
            if gate=='E3':receipt.update(forced_fallback=True,fp_available=True,fp_unavailable=True)
            data=json.dumps(receipt).encode();(hand/'evidence'/f'{gate}.json').write_bytes(data)
            row['gate_evidence'][gate]={'path':f'evidence/{gate}.json','sha256':sha(data)}
        path=hand/'registry.yaml';path.write_text(json.dumps({'schema':1,'game':'GZEE70','units':[row]}))
        return path,row,normal

    def test_export_relocates_receipts_and_emitter_rejects_stale_base(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);path,row,normal=self.fixture(root)
            doc=export_catalog(Catalog(path))
            output=root/'export';output.mkdir();registry=output/'registry.json'
            registry.write_text(json.dumps(doc))
            loaded=replacements.load(registry,VERSION)
            loaded.verify_hand_base(0x80001000,normal,[],256)
            with self.assertRaisesRegex(ValueError,'revalidate'):
                loaded.verify_hand_base(0x80001000,normal,[],4096)
            command=[sys.executable,'-m','recomp','emit','--dol',str(root/'main.dol'),
                     '--map',str(root/'main.map'),'--replacements',str(registry)]
            good=subprocess.run([*command,'--out',str(root/'good')],capture_output=True,text=True)
            self.assertEqual(good.returncode,0,good.stderr)
            text=(root/'good/funcs/func_80001000.c').read_text()
            self.assertIn('func_80001000_base',text)
            stale=subprocess.run([*command,'--out',str(root/'stale'),'--candidate-pass','dcpromote'],
                                 capture_output=True,text=True)
            self.assertNotEqual(stale.returncode,0)
            self.assertIn('revalidate',stale.stderr)

    def test_overlay_retains_provider_priority_and_truthful_gate_progress(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);path,row,_=self.fixture(root,'candidate',{'E3':'pass','E2':'pass','C9':'pending'})
            provider=root/'provider.c';provider.write_bytes(b'/* synthetic owned provider metadata */\n')
            base={'schema':1,'replacements':[{'address':'0x80001000','kind':'native',
                  'wrapper':'native_80001000','default_enabled':True,'has_calls':False,
                  'cycle_rule':'test fixture','legacy_index':0,'sources':[str(provider)]}],
                  'external_sources':[{'path':str(provider),'sha256':sha(provider.read_bytes()),
                                       'role':'wrapper','ownership':'owner'}]}
            base_path=root/'base.json';base_path.write_text(json.dumps(base))
            before=base_path.read_bytes()
            doc=export_catalog(Catalog(path),base_path,validation_overlay=True)
            merged=replacements.parse(doc,VERSION,validation_overlay=True)
            self.assertEqual(merged.entries[0].kind,'native')
            self.assertEqual(merged.entries[0].legacy_index,0)
            self.assertEqual(merged.hand_control_index(0x80001000),1)
            self.assertEqual(merged.direct_kind(0x80001000),'leaf')
            self.assertEqual(merged.attachment_validation()['pending'],{'func_80001000':['C9']})
            self.assertEqual(base_path.read_bytes(),before)
            with self.assertRaises(ValueError):replacements.parse(doc,VERSION)

    def test_support_and_base_receipt_changes_cannot_activate(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);path,row,_=self.fixture(root)
            helper=path.parent/'nimbus_hand.h';helper.write_bytes(helper.read_bytes()+b'/* changed */\n')
            with self.assertRaisesRegex(ValueError,'support changed'):
                export_catalog(Catalog(path))
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);path,row,_=self.fixture(root)
            data=json.loads(path.read_text());data['units'][0]['base_body_sha256']='0'*64
            path.write_text(json.dumps(data))
            with self.assertRaisesRegex(ValueError,'base/policy binding differs'):
                export_catalog(Catalog(path))
