# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

_SPEC=importlib.util.spec_from_file_location('e1_merge_under_test',Path(__file__).with_name('merge_e1_shards.py'))
_MODULE=importlib.util.module_from_spec(_SPEC);_SPEC.loader.exec_module(_MODULE)
merge,digest=_MODULE.merge,_MODULE.digest


class MergeE1Tests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name);self.names=['func_80001000','func_80002000']
        self.manifest=self.root/'manifest.json';self.build=self.root/'BUILD.json';self.core=self.root/'core.so'
        self.core.write_bytes(b'owned synthetic unit-test core')
        self.write(self.manifest,{'functions':[{'symbol':n} for n in self.names],
                   'function_count':2,'options_hash':'options'})
        self.write(self.build,{'manifest_sha256':digest(self.manifest),'options_hash':'options',
                   'generated_function_overrides':self.names,'raw_llvm':'clang',
                   'module_sha256':digest(self.core),'runtime_identity':{'pin':'same-runtime'}})
        self.receipts=[self.shard('desk101',101,self.names,'desk'),
                       self.shard('desk202',202,self.names[:1],'desk'),
                       self.shard('mom202',202,self.names[1:],'mom')]

    def write(self,path,data):
        path.parent.mkdir(parents=True,exist_ok=True)
        path.write_text(json.dumps(data))

    def shard(self,label,seed,names,host):
        root=self.root/label;root.mkdir()
        summary=root/f'seed{seed}/summary.json'
        self.write(summary,{'config':{'seed':seed,'cases':2000,'modes':'both','real_callees':True,
                                     'callee_abi':False,'no_fp_enables':False},
                            'functions':{n:{'func':n,'status':'pass','failed':0,'cases':2000} for n in names},
                            'totals':{'pass':len(names)}})
        before={'runtime_identity':{'pin':'same-runtime'},'test_harness_inputs':{
            f'/{host}/difftest.py':'owned-driver',f'/{host}/runtime/dt_rt.c':'owned-c4-recorder'}}
        command=['python3','adapter.py','--cases','2000','--seed',str(seed),'--modes','both',
                 '--real-callees','--dispatcher-model','--no-skip-identical']
        row={'gate':'E1','complete':True,'pass':True,'exit_status':0,'seeds':[seed],'functions':names,
             'manifest_sha256':digest(self.manifest),'options_hash':'options',
             'cases_per_seed_per_function':2000,'modes':'both','real_callees':True,
             'dispatcher_model':True,'fastmem_adapter':True,'input_hashes_before':before,
             'input_hashes_after':before,'function_sources_sha256':'sources','support_files_sha256':'support',
             'runtime_headers_sha256':'headers','runtime_header_hashes':{'cpu.h':'same'},
             'cpu_object_sha256':'object','cpu_object_provenance':'owned','oracle':'same-oracle',
             'coverage':[{'errors':[],'expected':len(names),'observed':len(names),'pass':True,'seed':seed}],
             'totals':[{'pass':len(names)}],'commands':[command],'summary_sha256':digest(summary)}
        receipt=root/f'seed{seed}-evidence.json';self.write(receipt,row)
        (root/f'seed{seed}.log').write_text('synthetic unit fixture, not actual gate evidence\n')
        return receipt

    def run_merge(self,receipts=None,recoveries=()):
        return merge(self.manifest,self.build,self.core,receipts or self.receipts,
                     expected_count=2,recoveries=recoveries)

    def recovery_fixture(self):
        original=self.receipts[0];prior=json.loads(original.read_text())
        prior['complete']=False
        prior['pass']=False;prior['exit_status']=None;prior['commands']=[]
        self.write(original,prior)
        selection=original.parent/'selection.txt';selection.write_text('\n'.join(self.names)+'\n')
        context={'role':'E1_BATCH_PROGRESS_CONTEXT','seed':101,'cases':2000,
                 'input_identity':prior['input_hashes_before'],'selected_count':2,
                 'selected_names_sha256':digest(selection)}
        context_path=original.parent/'seed101-checkpoint-context.json';self.write(context_path,context)
        names=self.names[:1]
        batch={'status':'completed_batch_unqualified','seed':101,'cases':2000,
               'checkpoint_context_sha256':digest(context_path),'checkpoint_context':context,
               'batch_names':names,'batch_names_sha256':_MODULE._compact_hash(names),
               'results':{names[0]:{'func':names[0],'status':'pass','failed':0,'cases':2000}}}
        batch_path=original.parent/'seed101-batches/batch.json';self.write(batch_path,batch)
        successor=self.shard('restart101',101,self.names[1:],'desk')
        runner=self.root/'runner.py';runner.write_text('# synthetic fixture runner\n')
        interruption=self.root/'interruption.json';self.write(interruption,{'reason':'synthetic termination'})
        spec={'original_dir':str(original.parent),'seed':101,'successor_receipt':str(successor),
              'interruption_record':str(interruption),'runner_source':str(runner),
              'original_invocation':['python3','-m','recomp.tests.run_gate','--cases','2000','--seeds','101'],
              'command_provenance':'synthetic unit fixture'}
        return [successor,*self.receipts[1:]],spec,batch_path

    def test_nested_recovery_chain_closes_only_against_complete_leaves(self):
        self.names.append('func_80003000')
        manifest=json.loads(self.manifest.read_text())
        manifest.update(function_count=3,functions=[{'symbol':n} for n in self.names])
        self.write(self.manifest,manifest)
        build=json.loads(self.build.read_text())
        build.update(manifest_sha256=digest(self.manifest),generated_function_overrides=self.names)
        self.write(self.build,build)
        final=self.shard('final101',101,self.names[2:],'desk')
        full202=self.shard('full202',202,self.names,'desk')
        runner=self.root/'runner.py';runner.write_text('# synthetic chain fixture\n')
        interruption=self.root/'stops.json';self.write(interruption,{'reason':'synthetic planned split'})
        def node(label,selection,completed):
            path=self.shard(label,101,selection,'desk');prior=json.loads(path.read_text())
            prior.update(complete=False,exit_status=None,commands=[]);prior['pass']=False;self.write(path,prior)
            namesfile=path.parent/'selection.txt';namesfile.write_text('\n'.join(selection)+'\n')
            context={'role':'E1_BATCH_PROGRESS_CONTEXT','seed':101,'cases':2000,
                     'input_identity':prior['input_hashes_before'],'selected_count':len(selection),
                     'selected_names_sha256':digest(namesfile)}
            cp=path.parent/'seed101-checkpoint-context.json';self.write(cp,context)
            self.write(path.parent/'seed101-batches/batch.json',{
                'status':'completed_batch_unqualified','seed':101,'cases':2000,
                'checkpoint_context_sha256':digest(cp),'checkpoint_context':context,
                'batch_names':completed,'batch_names_sha256':_MODULE._compact_hash(completed),
                'results':{n:{'func':n,'status':'pass','failed':0,'cases':2000} for n in completed}})
            return {'original_dir':str(path.parent),'seed':101,'interruption_record':str(interruption),
                    'runner_source':str(runner),'original_invocation':['python3','--cases','2000','--seeds','101'],
                    'command_provenance':'synthetic chain fixture'}
        middle=node('middle101',self.names[1:],self.names[1:2]);middle['successor_receipts']=[str(final)]
        outer=node('outer101',self.names,self.names[:1]);outer['successor_recoveries']=[middle]
        result=merge(self.manifest,self.build,self.core,[final,full202],expected_count=3,recoveries=[outer])
        self.assertEqual([r['observed'] for r in result['coverage']],[3,3])
        self.assertEqual([s['functions'] for s in result['sources'][-2:]],
                         [self.names[1:2],self.names[:1]])
        outer['successor_recoveries']=[outer]
        with self.assertRaisesRegex(ValueError,'cyclic'):
            merge(self.manifest,self.build,self.core,[final,full202],expected_count=3,recoveries=[outer])

    def test_recovery_requires_closed_identical_input_restart(self):
        receipts,spec,_=self.recovery_fixture()
        result=self.run_merge(receipts,[spec])
        self.assertTrue(result['pass'])
        recovered=result['sources'][-1]
        self.assertEqual(recovered['kind'],'recovered_completed_batches')
        self.assertFalse(recovered['original_outer_complete'])
        self.assertIsNone(recovered['original_outer_exit'])
        self.assertEqual(recovered['functions'],self.names[:1])

    def test_recovery_refuses_tampered_or_failing_batch(self):
        receipts,spec,path=self.recovery_fixture();data=json.loads(path.read_text())
        data['checkpoint_context_sha256']='changed';self.write(path,data)
        with self.assertRaisesRegex(ValueError,'batch context'):self.run_merge(receipts,[spec])
        data['checkpoint_context_sha256']=digest(path.parent.parent/'seed101-checkpoint-context.json')
        data['results'][self.names[0]]['failed']=1;self.write(path,data)
        with self.assertRaisesRegex(ValueError,'incomplete or failing'):self.run_merge(receipts,[spec])

    def test_recovery_refuses_changed_harness_or_missing_successor(self):
        receipts,spec,_=self.recovery_fixture()
        with self.assertRaisesRegex(ValueError,'successor was not validated'):
            self.run_merge(receipts[1:],[spec])
        path=self.receipts[0];prior=json.loads(path.read_text())
        prior['input_hashes_before']['test_harness_inputs']['/desk/runtime/dt_rt.c']='old-version'
        self.write(path,prior)
        with self.assertRaisesRegex(ValueError,'recovery input identity differs'):
            self.run_merge(receipts,[spec])

    def test_disjoint_actual_summary_coverage_bound_to_core(self):
        result=self.run_merge();self.assertTrue(result['pass'])
        self.assertEqual([(r['seed'],r['observed']) for r in result['coverage']],[(101,2),(202,2)])
        self.assertTrue(result['full_tree']);self.assertFalse(result['qualified'])
        self.assertEqual(result['core_sha256'],digest(self.core));self.assertEqual(len(result['sources']),3)

    def test_helper_log_omission_requires_exact_explicit_policy(self):
        for p in self.receipts:
            data=json.loads(p.read_text());data['nolog_helpers']=['ppc_frsp']
            data['commands'][0] += ['--nolog','ppc_frsp'];self.write(p,data)
        with self.assertRaisesRegex(ValueError,'not explicitly selected'):self.run_merge()
        result=merge(self.manifest,self.build,self.core,self.receipts,expected_count=2,
                     expected_nolog=('ppc_frsp',))
        self.assertEqual(result['nolog_helpers'],['ppc_frsp'])
        p=self.receipts[-1];data=json.loads(p.read_text());data['commands'][0][-1]='ppc_fres';self.write(p,data)
        with self.assertRaisesRegex(ValueError,'command helper log policy differs'):
            merge(self.manifest,self.build,self.core,self.receipts,expected_count=2,
                  expected_nolog=('ppc_frsp',))
        with self.assertRaisesRegex(ValueError,'distinct exact'):
            merge(self.manifest,self.build,self.core,self.receipts,expected_count=2,
                  expected_nolog=('ppc_*',))

    def test_missing_or_duplicate_function_coverage_fails(self):
        with self.assertRaisesRegex(ValueError,'missing full-tree'):
            self.run_merge(self.receipts[:-1])
        with self.assertRaisesRegex(ValueError,'overlapping'):
            self.run_merge(self.receipts+[self.receipts[1]])

    def test_changed_summary_even_with_rebound_hash_fails(self):
        p=self.receipts[-1];row=json.loads(p.read_text());summary=p.parent/'seed202/summary.json'
        data=json.loads(summary.read_text());data['functions'][self.names[1]]['cases']=1999
        self.write(summary,data);row['summary_sha256']=digest(summary);self.write(p,row)
        with self.assertRaisesRegex(ValueError,'incomplete or failing function'):self.run_merge()

    def test_runtime_or_harness_drift_fails(self):
        p=self.receipts[-1];row=json.loads(p.read_text())
        row['input_hashes_after']['test_harness_inputs']['/mom/runtime/dt_rt.c']='different'
        self.write(p,row)
        with self.assertRaisesRegex(ValueError,'inputs changed'):self.run_merge()

    def test_private_compiler_code_is_bound_across_shards(self):
        for index,p in enumerate(self.receipts):
            data=json.loads(p.read_text())
            key=f'/private-{index}/compiler/recomp/tests/run_gate.py'
            for phase in ('input_hashes_before','input_hashes_after'):
                data[phase]['test_harness_inputs'][key]='same-code'
            self.write(p,data)
        self.assertTrue(self.run_merge()['pass'])
        p=self.receipts[-1];data=json.loads(p.read_text())
        for phase in ('input_hashes_before','input_hashes_after'):
            data[phase]['test_harness_inputs']['/private-2/compiler/recomp/tests/run_gate.py']='different-code'
        self.write(p,data)
        with self.assertRaisesRegex(ValueError,'different source/runtime/harness'):
            self.run_merge()

    def test_wrong_core_or_cpp_backend_fails(self):
        self.core.write_bytes(b'different core')
        with self.assertRaisesRegex(ValueError,'binary differs'):self.run_merge()
        build=json.loads(self.build.read_text());build['raw_llvm']='direct';self.write(self.build,build)
        with self.assertRaisesRegex(ValueError,'emitted C'):self.run_merge()

    def test_incomplete_receipt_or_omitted_dispatcher_mode_fails(self):
        p=self.receipts[-1];row=json.loads(p.read_text());row['complete']=False;self.write(p,row)
        with self.assertRaisesRegex(ValueError,'incomplete or failing seed'):self.run_merge()
        row['complete']=True;row['commands'][0].remove('--dispatcher-model');self.write(p,row)
        with self.assertRaisesRegex(ValueError,'required E1 coverage flags'):self.run_merge()


if __name__=='__main__':unittest.main()
