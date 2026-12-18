# Copyright (c) 2026 The Nimbus Project. All rights reserved.
from copy import deepcopy
import hashlib
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from recomp.backend import module as module_backend
from recomp.tests.run_gate import (assess_summary, inventory_sha256, movie_observer_support_source,
                                   runtime_header_snapshot,
                                   selected_symbols, seed_evidence, summarize_failures,
                                   tree_input_snapshot)


class GateEvidenceTests(unittest.TestCase):
    def setUp(self):
        self.names=['func_80001000','func_80002000']
        self.manifest={'function_count':2,'functions':[{'symbol':name} for name in self.names],
                       'batches':[{'functions':self.names}]}
        self.summary={'config':{'seed':101,'cases':2000,'modes':'both','real_callees':True,
                                'callee_abi':False,'no_fp_enables':False},
                      'totals':{'pass':2},'functions':{name:{'func':name,'status':'pass','failed':0,'cases':2000}
                                                     for name in self.names}}

    def errors(self,summary,exit_status=0):
        return assess_summary(summary,self.names,seed=101,cases=2000,exit_status=exit_status)

    def test_complete_coverage_is_required_for_every_seed(self):
        self.assertEqual(self.errors(self.summary),[])
        for mutation in ('missing','extra','short_cases','failed_cases','wrong_seed','wrong_mode','stale_totals'):
            with self.subTest(mutation=mutation):
                report=deepcopy(self.summary)
                if mutation=='missing':
                    del report['functions'][self.names[1]]
                    report['totals']={'pass':1}
                elif mutation=='extra':report['functions']['func_80003000']=dict(report['functions'][self.names[0]])
                elif mutation=='short_cases':report['functions'][self.names[0]]['cases']=0
                elif mutation=='failed_cases':report['functions'][self.names[0]]['failed']=1
                elif mutation=='wrong_seed':report['config']['seed']=202
                elif mutation=='wrong_mode':report['config']['modes']='fast'
                else:report['totals']={'pass':1}
                self.assertTrue(self.errors(report))
        self.assertTrue(self.errors(self.summary,1))

    def test_selection_is_manifest_bound_and_presets_are_literal_data(self):
        self.assertEqual(selected_symbols(self.manifest),self.names)
        self.assertEqual(selected_symbols(self.manifest,functions='80002000'),self.names[1:])
        self.assertEqual(selected_symbols(self.manifest,batch_index=0),self.names)
        for arguments in ({'functions':'80003000'},{'batch_index':-1},{'sample':0},{'sample':3}):
            with self.subTest(arguments=arguments), self.assertRaises(ValueError):
                selected_symbols(self.manifest,**arguments)
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);harness=root/'harness.py';marker=root/'must_not_exist'
            harness.write_text(f'from pathlib import Path\nPath({str(marker)!r}).touch()\nHOT = {self.names!r}\n')
            self.assertEqual(selected_symbols(self.manifest,preset='hot',harness=harness),self.names)
            self.assertFalse(marker.exists())
            selection=root/'functions.txt';selection.write_text('\n'.join(self.names)+'\n')
            self.assertEqual(selected_symbols(self.manifest,functions='@'+str(selection)),self.names)

    def test_console_failure_summary_deduplicates_and_caps_unique_diagnostics(self):
        repeated={f'func_{index:08X}':{'status':'build_error','failed':1,
                    'detail':'undefined reference to nimbus_call_depth\nlink step failed'}
                  for index in range(64)}
        rows,count=summarize_failures(repeated)
        self.assertEqual(count,1)
        self.assertEqual(rows[0]['count'],64)
        distinct={f'func_{index:08X}':{'status':'failed','failed':1,
                   'detail':f'failure {index}'} for index in range(10)}
        rows,count=summarize_failures(distinct)
        self.assertEqual(count,10)
        self.assertEqual(len(rows),8)

    def test_per_seed_receipt_contains_only_that_seed_result(self):
        coverage={'seed':101,'pass':True,'errors':[],'expected':2,'observed':2}
        totals={'pass':2}
        command=['python3','adapter.py','--seed','101']
        before={'runtime_headers_sha256':'a'*64};after={'runtime_headers_sha256':'a'*64}
        receipt=seed_evidence({'input_hashes_before':before},101,coverage,totals,command,
                              exit_status=0,summary_sha256='b'*64,input_hashes_after=after)
        self.assertEqual(receipt['seeds'],[101])
        self.assertEqual(receipt['coverage'],[coverage])
        self.assertEqual(receipt['totals'],[totals])
        self.assertEqual(receipt['commands'],[command])
        self.assertEqual(receipt['exit_status'],0)
        self.assertEqual(receipt['summary_sha256'],'b'*64)
        self.assertEqual(receipt['input_hashes_before'],before)
        self.assertEqual(receipt['input_hashes_after'],after)
        self.assertTrue(receipt['pass'])
        incomplete=seed_evidence({},202,{'seed':202,'pass':False,'errors':['preflight drift'],
                                         'expected':2,'observed':0},{},command,
                                complete=False,process_started=False)
        self.assertFalse(incomplete['pass'])
        self.assertEqual(incomplete['totals'],[])
        self.assertFalse(incomplete['process_started'])

    def test_movie_observer_support_uses_validated_owned_module_source(self):
        manifest={'cpu_namespace':'nimbus-r2','context':{'native_provider_support':{'schema':1}}}
        with tempfile.TemporaryDirectory() as temporary:
            header=Path(temporary)/'generated.h';header.write_text('#include "nimbus_prelude.h"\n')
            with patch.object(module_backend,'validate_native_provider_support',return_value=True) as validate, \
                 patch.object(module_backend,'_emit_provider_independent_support',
                              return_value='void owned_observer_support(void) {}'):
                source=movie_observer_support_source(manifest,header)
        validate.assert_called_once_with(manifest)
        self.assertEqual(source,b'#include "generated.h"\nvoid owned_observer_support(void) {}')

    def test_movie_observer_support_rejects_unproven_marker(self):
        manifest={'cpu_namespace':'nimbus-r2','context':{'native_provider_support':{'schema':1}}}
        with tempfile.TemporaryDirectory() as temporary:
            header=Path(temporary)/'generated.h';header.write_text('')
            with patch.object(module_backend,'validate_native_provider_support',
                              side_effect=ValueError('missing observer proof')):
                with self.assertRaisesRegex(ValueError,'missing observer proof'):
                    movie_observer_support_source(manifest,header)

    def test_input_snapshots_bind_every_support_file_and_runtime_header(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);tree=root/'tree';(tree/'funcs').mkdir(parents=True)
            source=b'void func_80001000(void) {}\n';support=b'{"line_table":true}\n'
            (tree/'funcs/func_80001000.c').write_bytes(source)
            (tree/'lines.json').write_bytes(support)
            identity={'functions':[{'symbol':'func_80001000','sha256':hashlib.sha256(source).hexdigest()}],
                      'support_sha256':{'lines.json':hashlib.sha256(support).hexdigest()}}
            manifest_bytes=b'{"manifest":"fixture"}\n';(tree/'manifest.json').write_bytes(manifest_bytes)
            snapshot=tree_input_snapshot(tree,manifest_bytes,identity)
            self.assertEqual(snapshot['support_files_sha256'],inventory_sha256({'lines.json':identity['support_sha256']['lines.json']}))
            includes=root/'include';(includes/'cpu').mkdir(parents=True);(includes/'cpu/cpu.h').write_text('cpu header')
            (includes/'common.h').write_text('common header')
            before=runtime_header_snapshot(includes)
            (includes/'common.h').write_text('changed common header')
            self.assertNotEqual(before,runtime_header_snapshot(includes))
            (tree/'lines.json').write_bytes(b'changed support\n')
            with self.assertRaisesRegex(ValueError,'support file differs'):
                tree_input_snapshot(tree,manifest_bytes,identity)


if __name__=='__main__':unittest.main()
