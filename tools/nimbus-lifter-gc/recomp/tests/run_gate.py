# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""E1 production gate, with isolated caches and unmodified recording semantics."""
import argparse
import ast
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import random
import re
import shutil
import subprocess
import sys


_CPU_OBJECT_BUILDER_PATH=Path(__file__).with_name('build_cpu_object.py')
_CPU_OBJECT_BUILDER_SPEC=importlib.util.spec_from_file_location('nimbus_cpu_object_builder',_CPU_OBJECT_BUILDER_PATH)
_CPU_OBJECT_BUILDER=importlib.util.module_from_spec(_CPU_OBJECT_BUILDER_SPEC)
_CPU_OBJECT_BUILDER_SPEC.loader.exec_module(_CPU_OBJECT_BUILDER)
from recomp.backend import module as module_backend


def sha_bytes(data):return hashlib.sha256(data).hexdigest()


def inventory_sha256(mapping):
    data=json.dumps(mapping,sort_keys=True,separators=(',',':')).encode('utf-8')
    return sha_bytes(data)


def atomic_json(path,value):
    path=Path(path)
    temporary=path.with_name(path.name+f'.tmp-{os.getpid()}')
    temporary.write_text(json.dumps(value,sort_keys=True,indent=2)+'\n',encoding='utf-8')
    os.replace(temporary,path)


def tree_input_snapshot(tree,manifest_bytes,identity):
    tree=Path(tree).resolve();manifest=tree/'manifest.json'
    if manifest.read_bytes()!=manifest_bytes:raise ValueError('manifest changed during the gate')
    rows=identity.get('functions')
    if not isinstance(rows,list):raise ValueError('manifest function rows are invalid')
    sources={}
    for row in rows:
        symbol=row.get('symbol') if isinstance(row,dict) else None
        if not isinstance(symbol,str):raise ValueError('manifest function symbol is invalid')
        relative=f'funcs/{symbol}.c';path=(tree/relative).resolve()
        if not path.is_relative_to(tree) or not path.is_file():raise ValueError(f'function source is missing or unsafe: {relative}')
        digest=sha_bytes(path.read_bytes())
        if digest!=row.get('sha256'):raise ValueError(f'function source differs from manifest: {relative}')
        sources[relative]=digest
    actual={path.stem for path in (tree/'funcs').glob('*.c') if path.is_file()}
    if actual!={Path(name).stem for name in sources}:raise ValueError('function source roster changed during the gate')
    support_rows=identity.get('support_sha256')
    if not isinstance(support_rows,dict):raise ValueError('manifest support hashes are invalid')
    support={}
    for relative,digest in sorted(support_rows.items()):
        item=Path(relative)
        if item.is_absolute() or '..' in item.parts:raise ValueError('manifest support path is unsafe')
        path=(tree/item).resolve()
        if not path.is_relative_to(tree) or not path.is_file():raise ValueError(f'support file is missing or unsafe: {relative}')
        actual_digest=sha_bytes(path.read_bytes())
        if actual_digest!=digest:raise ValueError(f'support file differs from manifest: {relative}')
        support[relative]=actual_digest
    return {'manifest_sha256':sha_bytes(manifest_bytes),
            'function_sources_sha256':inventory_sha256(sources),
            'support_files_sha256':inventory_sha256(support)}


def runtime_header_snapshot(include_root):
    root=Path(include_root).resolve(strict=True);headers={}
    for path in sorted(root.rglob('*.h')):
        if not path.is_file():continue
        resolved=path.resolve(strict=True)
        if not resolved.is_relative_to(root):raise ValueError('runtime include header escapes owned include root')
        headers[path.relative_to(root).as_posix()]=sha_bytes(resolved.read_bytes())
    return headers


def movie_observer_support_source(manifest, generated_header):
    """Return the actual owned sidecar only for a valid opted-in hybrid tree."""
    context=manifest.get('context',{})
    if context.get('native_provider_support') is None:
        return None
    if manifest.get('cpu_namespace')!='nimbus-r2':
        raise ValueError('movie observer support requires the canonical Nimbus CPU namespace')
    if not module_backend.validate_native_provider_support(manifest):
        raise ValueError('movie observer support requires a validated native-provider marker')
    header=Path(generated_header)
    if not header.is_file():raise ValueError('movie observer generated.h is missing')
    return b'#include "generated.h"\n'+module_backend._emit_provider_independent_support().encode()


def build_movie_observer_support(manifest, tree, out, runtime_root, runtime_include):
    """Compile the emitted module's real sidecar for function-level E1 links."""
    source=movie_observer_support_source(manifest,Path(tree)/'generated.h')
    if source is None:return None
    source_path=Path(out)/'movie_observer_support.c'
    object_path=Path(out)/'movie_observer_support.o'
    log_path=Path(out)/'movie_observer_support.compile.log'
    if source_path.exists() or object_path.exists() or log_path.exists():
        raise ValueError('movie observer E1 support outputs must be fresh')
    temporary_source=source_path.with_name(source_path.name+f'.new-{os.getpid()}')
    temporary_object=object_path.with_name(object_path.name+f'.new-{os.getpid()}')
    temporary_source.write_bytes(source);os.replace(temporary_source,source_path)
    cc=shutil.which(os.environ.get('CC','gcc'))
    if not cc:raise ValueError('E1 support compiler is unavailable')
    cc=Path(cc).resolve(strict=True)
    flags=['-O2','-std=c11','-fPIC','-fno-strict-aliasing','-ffp-contract=off',
           '-fno-fast-math','-Wall','-Wextra','-Werror','-DNDEBUG',
           '-DNIMBUS_NO_FASTMEM=1','-DNIMBUS_NO_LEGACY_NAMES=1',
           '-DNIMBUS_TEST_INDIRECT=dt_icall_mark',
           '-I'+str(Path(runtime_include).resolve(strict=True)),
           '-I'+str(Path(tree).resolve(strict=True)),
           '-include',str(Path(__file__).with_name('observe.h').resolve(strict=True)),
           '-c',str(source_path),'-o',str(temporary_object)]
    command=[str(cc),*flags]
    completed=subprocess.run(command,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                             text=True,check=False)
    log_path.write_text(completed.stdout,encoding='utf-8')
    if completed.returncode:
        temporary_object.unlink(missing_ok=True)
        raise RuntimeError('movie observer support compilation failed; see '+str(log_path))
    os.replace(temporary_object,object_path)
    version=subprocess.run([str(cc),'--version'],stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT,text=True,check=False)
    if version.returncode:
        raise RuntimeError('movie observer compiler identity could not be recorded')
    sha=lambda path:sha_bytes(Path(path).read_bytes())
    return {'policy_sha256':inventory_sha256(manifest['context']['movie_interval_observer']),
            'source_path':str(source_path),'source_sha256':sha(source_path),
            'object_path':str(object_path),'object_sha256':sha(object_path),
            'compile_log_path':str(log_path),'compile_log_sha256':sha(log_path),
            'compiler_path':str(cc),'compiler_sha256':sha(cc),
            'compiler_version':version.stdout.splitlines()[0] if version.stdout else '',
            'compile_flags':flags,'compile_command':command,
            'runtime_root':str(Path(runtime_root).resolve(strict=True)),
            'generated_header_sha256':sha(Path(tree)/'generated.h'),
            'e1_observer_mode':'disabled_for_oracle_parity',
            'e1_environment':{'SAGAS_STATIC_MOVIE_RATE_FIX':'0'}}


def seed_evidence(base,seed,coverage,totals,command,*,complete=True,process_started=True,
                  exit_status=None,summary_sha256=None,input_hashes_after=None):
    row=dict(coverage)
    passed=complete and row.get('pass') is True
    return {**base,'schema':1,'gate':'E1','pass':passed,'complete':complete,
            'status':'complete' if complete else 'incomplete','seeds':[seed],
            'coverage':[row],'totals':[totals] if process_started else [],
            'commands':[command],'process_started':process_started,
            'exit_status':exit_status,'summary_sha256':summary_sha256,
            'input_hashes_after':input_hashes_after}


def selected_symbols(manifest, *, functions=None, preset=None, batch_index=None, sample=None, harness=None):
    """Resolve the intended coverage before starting the external harness."""
    available={row['symbol'] for row in manifest['functions']}
    if len(available)!=manifest['function_count'] or not available:
        raise ValueError('manifest function coverage is invalid')
    if preset:
        # The production harness owns this profile selection. Read only its
        # literal metadata instead of duplicating addresses or executing it.
        assignments=[node.value for node in ast.parse(Path(harness).read_text()).body
                     if isinstance(node,ast.Assign) and any(isinstance(target,ast.Name) and target.id=='HOT'
                                                           for target in node.targets)]
        if len(assignments)!=1:raise ValueError('production hot preset is missing or ambiguous')
        names=ast.literal_eval(assignments[0])
    elif batch_index is not None:
        if not 0<=batch_index<len(manifest['batches']):raise ValueError('batch index is outside the manifest')
        names=manifest['batches'][batch_index]['functions']
    elif sample is not None:
        if not 1<=sample<=len(available):raise ValueError('sample size is outside the manifest coverage')
        names=random.Random(101).sample(sorted(available),sample)
    elif functions:
        value=Path(functions[1:]).read_text() if functions.startswith('@') else functions
        names=[token for token in re.split(r'[\s,]+',value) if token]
    else:names=sorted(available)
    if not isinstance(names,(tuple,list)) or not all(isinstance(name,str) for name in names):
        raise ValueError('function selection must contain symbol names')
    names=sorted({'func_'+name.removeprefix('func_').upper() for name in names})
    if not names or any(not re.fullmatch(r'func_[0-9A-F]{8}',name) for name in names):
        raise ValueError('invalid or empty function selection')
    missing=set(names)-available
    if missing:raise ValueError('selected function missing from manifest: '+','.join(sorted(missing)))
    return names


def assess_summary(result, expected, *, seed, cases, exit_status):
    """A passing receipt requires every selected function and all requested cases."""
    errors=[]
    if exit_status!=0:errors.append(f'harness exit status {exit_status}')
    rows=result.get('functions',{})
    if not isinstance(rows,dict):return errors+['summary functions is not an object']
    missing=set(expected)-rows.keys();extra=rows.keys()-set(expected)
    if missing:errors.append(f'missing {len(missing)} selected functions')
    if extra:errors.append(f'unexpected {len(extra)} functions')
    invalid=[name for name,row in rows.items() if not isinstance(row,dict) or
             row.get('func')!=name or row.get('status')!='pass' or row.get('failed')!=0 or row.get('cases')!=cases]
    if invalid:errors.append(f'incomplete or failing case coverage for {len(invalid)} functions')
    totals=result.get('totals',{})
    if totals!={'pass':len(expected)}:errors.append('summary totals do not cover the selected functions exactly')
    configuration=result.get('config',{})
    required={'seed':seed,'cases':cases,'modes':'both','real_callees':True,'callee_abi':False,'no_fp_enables':False}
    if not isinstance(configuration,dict) or any(configuration.get(key)!=value for key,value in required.items()):
        errors.append('summary configuration differs from the requested gate')
    return errors


def summarize_failures(function_rows,limit=8):
    """Return a small stable set of unique console diagnostics and its total count."""
    if not isinstance(function_rows,dict):return [],0
    grouped={}
    for name,row in function_rows.items():
        if not isinstance(row,dict) or row.get('status')=='pass':continue
        raw_detail=row.get('detail','')
        if not isinstance(raw_detail,str):raw_detail=json.dumps(raw_detail,sort_keys=True)
        detail=' '.join(' '.join(raw_detail.splitlines()[:2]).split())
        if len(detail)>240:detail=detail[:237]+'...'
        key=(row.get('status'),row.get('failed'),detail)
        group=grouped.setdefault(key,{'status':key[0],'failed':key[1],'detail':detail,
                                      'count':0,'example_function':name})
        group['count']+=1
    return list(grouped.values())[:limit],len(grouped)


def main(argv=None):
    p=argparse.ArgumentParser()
    p.add_argument('--tree',required=True);p.add_argument('--out',required=True)
    p.add_argument('--oracle');p.add_argument('--cases',type=int,default=2000)
    p.add_argument('--seeds',default='101,202');p.add_argument('--jobs',type=int,default=8)
    p.add_argument('--schedule-from',help='summary JSON whose per-function stats.ms orders complete test batches')
    p.add_argument('--cpu-object',help='optional object built from the selected owned Nimbus CPU runtime')
    p.add_argument('--cpu-object-receipt',help='build receipt; defaults to the object path with .receipt.json suffix')
    p.add_argument('--runtime-root',
                   help='owned CPU runtime; selected from the emitted namespace by default')
    p.add_argument('--nolog',default='',
                   help='exact comma-separated production helpers whose entry log a proven inline may bypass')
    selection=p.add_mutually_exclusive_group()
    selection.add_argument('--functions');selection.add_argument('--preset',choices=('hot',))
    selection.add_argument('--batch-index',type=int);selection.add_argument('--sample',type=int)
    a=p.parse_args(argv);home=Path.home()
    if a.cases<1 or a.jobs<1:p.error('cases and jobs must be positive')
    try:seeds=list(map(int,a.seeds.split(',')))
    except ValueError:p.error('seeds must be a comma-separated list of integers')
    if not seeds or len(set(seeds))!=len(seeds):p.error('seeds must be nonempty and distinct')
    nolog_helpers=tuple(a.nolog.split(',')) if a.nolog else ()
    if (any(not re.fullmatch(r'ppc_[A-Za-z0-9_]+',name) for name in nolog_helpers) or
            len(set(nolog_helpers))!=len(nolog_helpers)):
        p.error('--nolog must be distinct exact ppc_* names separated by commas')
    x=home/'agentlab/luna-01-disk/workspace/dbzsagas/experiments/core-opt-20261021'
    tree=Path(a.tree)
    manifest=tree/'manifest.json';manifest_bytes=manifest.read_bytes();identity=json.loads(manifest_bytes)
    runtime_root,runtime_kind=_CPU_OBJECT_BUILDER._IDENTITY.select_runtime(identity,a.runtime_root)
    runtime=runtime_root/'include'
    runtime_identity=_CPU_OBJECT_BUILDER._IDENTITY.runtime_snapshot(runtime_root)
    out=Path(a.out);out.mkdir(parents=True,exist_ok=True)
    atomic_json(out/'evidence.json',{'schema':1,'gate':'E1','pass':False,'complete':False,
                                    'status':'initializing','requested_seeds':seeds,
                                    'seeds':[],'coverage':[],'totals':[],'commands':[]})
    for seed in seeds:
        atomic_json(out/f'seed{seed}-evidence.json',
                    {'schema':1,'gate':'E1','pass':False,'complete':False,'status':'pending',
                     'seeds':[seed],'coverage':[],'totals':[],'commands':[]})
    atomic_json(out/'gate.json',[])
    if a.cpu_object_receipt and not a.cpu_object:p.error('--cpu-object-receipt requires --cpu-object')
    try:
        selected_cpu_object=(Path(a.cpu_object).expanduser() if a.cpu_object
                             else x/'cpuobj/cpu_v3.o').resolve(strict=True)
    except OSError as error:p.error(f'CPU object is unavailable: {error}')
    cpu_object_sha256_before=hashlib.sha256(selected_cpu_object.read_bytes()).hexdigest()
    cpu_object_receipt_path=None;cpu_object_receipt=None;cpu_object_receipt_sha256=None
    if a.cpu_object:
        cpu_object_receipt_path=(Path(a.cpu_object_receipt).expanduser().resolve(strict=True)
                                 if a.cpu_object_receipt else selected_cpu_object.with_suffix('.receipt.json'))
        try:
            cpu_object_receipt=_CPU_OBJECT_BUILDER.validate_receipt(selected_cpu_object,cpu_object_receipt_path)
        except (OSError,ValueError,json.JSONDecodeError) as error:
            p.error(f'invalid owned-runtime CPU object receipt: {error}')
        if Path(cpu_object_receipt['runtime_root']).resolve()!=runtime_root:
            p.error('owned CPU object receipt runtime root differs from the gate CPU header root')
        cpu_object_receipt_sha256=hashlib.sha256(cpu_object_receipt_path.read_bytes()).hexdigest()
    elif runtime_kind=='nimbus-cpu-r2':
        p.error('--runtime-root nimbus-cpu-r2 requires a receipt-validated --cpu-object built from that tree')
    schedule_path=None;schedule_bytes=None;schedule_sha256=None
    if a.schedule_from:
        schedule_path=Path(a.schedule_from).expanduser().resolve(strict=True)
        schedule_bytes=schedule_path.read_bytes()
        json.loads(schedule_bytes)
        schedule_sha256=hashlib.sha256(schedule_bytes).hexdigest()
    harness=Path(os.environ.get('NIMBUS_PRODUCTION_DIFFTEST',str(x/'cgwp/callproto/difftest/difftest.py')))
    harness_cpu_object=selected_cpu_object
    symbol_adaptation=None
    harness_paths=[Path(__file__),Path(__file__).with_name('production_adapter.py'),
                   _CPU_OBJECT_BUILDER_PATH,harness,
                   Path(module_backend.__file__),
                   Path(__file__).resolve().parents[1]/'runtime_identity.py',
                   Path(__file__).resolve().parents[1]/'source_paths.py',
                   harness.parent/'runtime/dt_rt.c',harness.parent/'runtime/dt.h',
                   x/'cgwp/fastmem_test.o']
    oracle_generated=home/'agentlab/luna-01-disk/workspace/dbzsagas/experiments/dolrecomp_hybrid_20261019/store/dolrecomp_static/pf-20261019T0702-492c899d/generated/generated.h'
    oracle_types=home/'agentlab/luna-01-disk/workspace/dbzsagas/experiments/sagas_port_20261019/port/core/cpu/common/types.h'
    harness_paths.extend([oracle_generated,oracle_types])
    if runtime_kind=='nimbus-cpu-r2':
        adapter_path=Path(__file__).with_name('cpu_symbol_adapter.py')
        spec=importlib.util.spec_from_file_location('nimbus_test_cpu_symbol_adapter',adapter_path)
        adapter=importlib.util.module_from_spec(spec);spec.loader.exec_module(adapter)
        metadata=harness.parent/'runtime/dt_rt.c'
        canonical_metadata=Path(adapter.DEFAULT_RUNTIME_METADATA)
        if metadata.resolve()!=canonical_metadata.resolve():
            from recomp.tests.c4_harness import validate_stage
            from recomp.ir.effects import runtime_table
            effects=runtime_table()
            if effects.sha256!=identity['options']['runtime_effects_sha256']:
                raise ValueError('C4 effect table differs from emitted tree')
            validate_stage(canonical_metadata.parent.parent,harness.parent,effects)
            harness_paths.extend([canonical_metadata,harness.parent/'C4.json',
                                  Path(__file__).with_name('c4_harness.py')])
            # Symbol adaptation still uses the canonical wrapper roster.
            # Validation above permits only the C4 comparison change.
            metadata=canonical_metadata
        symbol_adaptation=adapter.adapt(selected_cpu_object,metadata,
                                        out/'test-only-cpu-symbols')
        harness_cpu_object=Path(symbol_adaptation['derived_object']['path'])
        harness_paths.extend([adapter_path,harness_cpu_object,
                              Path(symbol_adaptation['symbol_map_file']['path']),
                              Path(symbol_adaptation['receipt_path'])])
        harness_paths.extend(Path(row['path']) for row in symbol_adaptation['tools'].values())
    harness_inputs={str(path.resolve(strict=True)):sha_bytes(path.read_bytes()) for path in harness_paths}
    names=selected_symbols(identity,functions=a.functions,preset=a.preset,batch_index=a.batch_index,
                           sample=a.sample,harness=harness)
    tree_inputs=tree_input_snapshot(tree,manifest_bytes,identity)
    runtime_headers=runtime_header_snapshot(runtime)
    movie_support=None
    if 'func_801D9420' in names:
        try:
            movie_support=build_movie_observer_support(identity,tree,out,runtime_root,runtime)
        except (OSError,ValueError,RuntimeError) as error:
            p.error(str(error))
    if movie_support:
        for key in ('source_path','object_path','compile_log_path','compiler_path'):
            path=Path(movie_support[key]).resolve(strict=True)
            harness_inputs[str(path)]=sha_bytes(path.read_bytes())
    cpu_object_inputs={'cpu_object_sha256':cpu_object_sha256_before,
                       'cpu_object_path':str(selected_cpu_object),
                       'cpu_object_provenance':'owned_nimbus_runtime' if cpu_object_receipt else 'default_prebuilt_test_object',
                       'cpu_object_receipt_path':str(cpu_object_receipt_path) if cpu_object_receipt_path else None,
                       'cpu_object_receipt_sha256':cpu_object_receipt_sha256,
                       'cpu_object_runtime_inputs':cpu_object_receipt.get('dependencies') if cpu_object_receipt else None}
    baseline_inputs={**tree_inputs,'runtime_identity':runtime_identity,
                     'runtime_header_hashes':runtime_headers,
                     'runtime_headers_sha256':inventory_sha256(runtime_headers),**cpu_object_inputs,
                     'test_harness_inputs':harness_inputs,
                     'movie_observer_support':movie_support}
    if schedule_path:
        baseline_inputs['schedule_from']={'path':str(schedule_path),'sha256':schedule_sha256,
                                          'unit':'complete consecutive batches','batch_size':32}

    def input_drift_errors():
        errors=[];current={}
        try:
            current['test_harness_inputs']={path:sha_bytes(Path(path).read_bytes()) for path in harness_inputs}
        except OSError as error:
            errors.append('test harness input became unavailable: '+str(error))
        current['movie_observer_support']=movie_support
        try:current.update(tree_input_snapshot(tree,manifest_bytes,identity))
        except (OSError,ValueError) as error:errors.append(str(error))
        try:
            current['runtime_identity']=_CPU_OBJECT_BUILDER._IDENTITY.runtime_snapshot(runtime_root)
        except (OSError,ValueError) as error:
            errors.append(str(error))
        try:
            headers=runtime_header_snapshot(runtime)
            current['runtime_header_hashes']=headers
            current['runtime_headers_sha256']=inventory_sha256(headers)
        except (OSError,ValueError) as error:errors.append(str(error))
        try:
            object_sha=hashlib.sha256(selected_cpu_object.read_bytes()).hexdigest()
            current['cpu_object_sha256']=object_sha
            current['cpu_object_path']=str(selected_cpu_object)
            current['cpu_object_provenance']='owned_nimbus_runtime' if cpu_object_receipt else 'default_prebuilt_test_object'
            current['cpu_object_receipt_path']=str(cpu_object_receipt_path) if cpu_object_receipt_path else None
            current['cpu_object_receipt_sha256']=(hashlib.sha256(cpu_object_receipt_path.read_bytes()).hexdigest()
                                                   if cpu_object_receipt_path else None)
            if cpu_object_receipt_path:
                receipt=_CPU_OBJECT_BUILDER.validate_receipt(selected_cpu_object,cpu_object_receipt_path)
                current['cpu_object_runtime_inputs']=receipt.get('dependencies')
            else:current['cpu_object_runtime_inputs']=None
        except (OSError,ValueError,json.JSONDecodeError) as error:errors.append(str(error))
        if schedule_path:
            try:
                schedule_digest=sha_bytes(schedule_path.read_bytes())
                current['schedule_from']={'path':str(schedule_path),'sha256':schedule_digest,
                                          'unit':'complete consecutive batches','batch_size':32}
            except OSError as error:errors.append('scheduling input became unavailable: '+str(error))
        for key in baseline_inputs:
            if key in current and current[key]!=baseline_inputs[key]:errors.append(key+' changed during the gate')
        if schedule_path and current.get('schedule_from')!=common_evidence.get('schedule_from'):
            errors.append('scheduling input changed during the gate')
        return errors,current
    cpu_object_compatibility_flags=[]
    if cpu_object_receipt:
        # Historical harness objects refer to this old spelling; keep the alias
        # confined to E1 links using the receipt-validated Nimbus runtime object.
        cpu_object_compatibility_flags=['-Wl,--defsym,dolrecomp_call_depth=nimbus_call_depth']
    common_evidence={'options_hash':identity['options_hash'],
                     'cpu_namespace':identity.get('cpu_namespace'),
                     'test_only_cpu_symbol_adaptation':symbol_adaptation,
                     'harness_cpu_object_path':str(harness_cpu_object),
                     'manifest_sha256':tree_inputs['manifest_sha256'],
                     'cases_per_seed_per_function':a.cases,'modes':'both',
                     'real_callees':True,'dispatcher_model':True,'fastmem_adapter':True,
                     'nolog_helpers':list(nolog_helpers),
                     'functions':names,'full_tree':len(names)==identity['function_count'],
                     'oracle':a.oracle or str(x/'tree-opt5/funcs'),
                     'runtime_header_sha256':runtime_headers.get('cpu/cpu.h'),
                     **baseline_inputs,
                     'input_hashes_before':baseline_inputs,
                     'cpu_object_compatibility_flags':cpu_object_compatibility_flags,
                     'movie_observer_support':movie_support}
    if schedule_path:
        common_evidence['schedule_from']={'path':str(schedule_path),'sha256':schedule_sha256,
                                         'unit':'complete consecutive batches','batch_size':32}
    atomic_json(out/'evidence.json',{'schema':1,'gate':'E1','pass':False,'complete':False,
                'status':'running','requested_seeds':seeds,'seeds':[],'coverage':[],'totals':[],'commands':[],
                **common_evidence})
    atomic_json(out/'gate.json',[])
    for seed in seeds:
        atomic_json(out/f'seed{seed}-evidence.json',
                    {'schema':1,'gate':'E1','pass':False,'complete':False,'status':'pending',
                     'seeds':[seed],'coverage':[],'totals':[],'commands':[],**common_evidence})
    (out/'selection.txt').write_text('\n'.join(names)+'\n')
    stub=out/'stubs.c'
    stub_text=('unsigned short sagas_dc_hy[1 << 22];\n'
               'int sagas_dc_hy_call(void *cpu, unsigned target, unsigned h, unsigned ret) '
               '{(void)cpu;(void)target;(void)h;(void)ret;return 0;}\n')
    if 'schle' in identity.get('options',{}).get('candidate_passes',[]):
        stub_text+='int (*sagas_sc_hle)(void *cpu, unsigned cia);\n'
    stub.write_text(stub_text)
    subprocess.run(['gcc','-O2','-fPIC','-c',str(stub),'-o',str(out/'stubs.o')],check=True)
    support_objects=[movie_support['object_path']] if movie_support else []
    ld=' '.join([str(out/'stubs.o'),str(x/'cgwp/fastmem_test.o'),*support_objects,
                 '-Wl,--wrap=fork','-Wl,--wrap=mmap','-Wl,--wrap=mprotect','-Wl,--wrap=sigaction',
                 *cpu_object_compatibility_flags])
    results=[];coverage=[];commands=[];drift_abort=False;last_input_state=baseline_inputs
    harness_environment=os.environ.copy()
    if movie_support:
        harness_environment['SAGAS_STATIC_MOVIE_RATE_FIX']='0'
    for seed in seeds:
        destination=out/f'seed{seed}'
        checkpoint_context=out/f'seed{seed}-checkpoint-context.json'
        atomic_json(checkpoint_context,{
            'schema':1,'role':'E1_BATCH_PROGRESS_CONTEXT','seed':seed,'cases':a.cases,
            'full_tree':len(names)==identity['function_count'],'selected_count':len(names),
            'selected_names_sha256':sha_bytes(('\n'.join(names)+'\n').encode()),
            'input_identity':baseline_inputs,'qualified':False,
        })
        command=[sys.executable,str(Path(__file__).with_name('production_adapter.py')),
                 '--src',a.oracle or str(x/'tree-opt5/funcs'),'--dst',str(tree/'funcs'),
                 '--cases',str(a.cases),'--seed',str(seed),'--modes','both','--real-callees','--dispatcher-model',
                 '--cpu-header',str(runtime/'cpu/cpu.h'),'--cpu-obj',str(harness_cpu_object),
                 '--extra-cflags=-I'+str(runtime)+' -include '+str(Path(__file__).with_name('observe.h'))+' -DNIMBUS_TEST_INDIRECT=dt_icall_mark','--extra-ldflags='+ld,
                 '--out',str(destination),'--cache',str(out/'cache'),'--jobs',str(a.jobs),
                 '--compile-jobs',str(a.jobs),'--timeout','600','-q']
        command+=['--checkpoint-dir',str(out/f'seed{seed}-batches'),
                  '--checkpoint-context',str(checkpoint_context)]
        command+=['--funcs','@'+str(out/'selection.txt'),'--no-skip-identical']
        if a.nolog:command+=['--nolog',a.nolog]
        if schedule_path:command+=['--batch','32','--schedule-from',str(schedule_path)]
        commands.append(command)
        before_errors,before_inputs=input_drift_errors()
        if before_errors:
            errors=['input drift before seed execution: '+item for item in before_errors]
            record={'seed':seed,'pass':False,'errors':errors,'expected':len(names),'observed':0}
            coverage.append(record);results.append({'error':'seed skipped after input drift','exit':None,'totals':{}})
            atomic_json(out/'gate.json',results)
            atomic_json(out/f'seed{seed}-evidence.json',
                        seed_evidence(common_evidence,seed,record,{},command,complete=False,
                                      process_started=False,exit_status=None,summary_sha256=None,
                                      input_hashes_after=before_inputs))
            drift_abort=True
            print(json.dumps({'seed':seed,'started':False,'coverage_errors':errors}),flush=True)
            break
        runner_error=None
        with (out/f'seed{seed}.log').open('w') as log:
            try:status=subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,
                                      env=harness_environment).returncode
            except OSError as error:
                status=127;runner_error=str(error);log.write(f'run_gate: could not start adapter: {error}\n')
        summary=destination/'summary.json'
        summary_sha256=None
        try:
            if summary.is_file():
                summary_bytes=summary.read_bytes();summary_sha256=sha_bytes(summary_bytes)
                result=json.loads(summary_bytes.decode('utf-8'))
            else:result={'error':'missing summary','exit':status}
        except (OSError,UnicodeError,json.JSONDecodeError) as error:
            result={'error':'invalid or unreadable summary: '+str(error),'exit':status}
        if not isinstance(result,dict):result={'error':'summary root is not a JSON object','exit':status}
        results.append(result)
        errors=assess_summary(result,names,seed=seed,cases=a.cases,exit_status=status)
        if runner_error:errors.append('production adapter start failed: '+runner_error)
        drift_errors,after_inputs=input_drift_errors()
        last_input_state=after_inputs
        errors.extend('input drift after seed execution: '+item for item in drift_errors)
        function_rows=result.get('functions',{}) if isinstance(result,dict) else {}
        observed=len(function_rows) if isinstance(function_rows,dict) else 0
        record={'seed':seed,'pass':not errors,'errors':errors,'expected':len(names),'observed':observed}
        coverage.append(record)
        totals=result.get('totals',{}) if isinstance(result,dict) else {}
        atomic_json(out/'gate.json',results)
        process_started=runner_error is None
        atomic_json(out/f'seed{seed}-evidence.json',
                    seed_evidence(common_evidence,seed,record,totals,command,
                                  complete=process_started,process_started=process_started,
                                  exit_status=status,summary_sha256=summary_sha256,
                                  input_hashes_after=after_inputs))
        failures,unique_failure_count=summarize_failures(function_rows)
        print(json.dumps({'seed':seed,'exit':status,'totals':totals,'failures':failures,
                          'unique_failure_count':unique_failure_count,'coverage_errors':errors}),flush=True)
        if not summary.exists():
            try:tail=(out/f'seed{seed}.log').read_text()[-1200:]
            except OSError:tail=''
            if tail:print(tail)
        if drift_errors:
            drift_abort=True
            break
    failed=drift_abort or len(coverage)!=len(seeds) or any(not row['pass'] for row in coverage)
    if len(coverage)==len(seeds):
        evidence={'schema':1,'gate':'E1','pass':not failed,'complete':True,'status':'complete',
                  **common_evidence,'seeds':seeds,
                  'totals':[row.get('totals',{}) if isinstance(row,dict) else {} for row in results],
                  'coverage':coverage,'commands':commands,'input_hashes_after':last_input_state}
    else:
        evidence={'schema':1,'gate':'E1','pass':False,'complete':False,
                  'status':'incomplete_after_input_drift','requested_seeds':seeds,
                  **common_evidence,'seeds':[row['seed'] for row in coverage],
                  'totals':[row.get('totals',{}) if isinstance(row,dict) else {} for row in results],
                  'coverage':coverage,'commands':commands,'input_hashes_after':last_input_state}
    atomic_json(out/'evidence.json',evidence)
    raise SystemExit(int(failed))


if __name__=='__main__':main()
