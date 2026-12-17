# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compile Nimbus-emitted C, its runtime, and explicitly recorded replacement inputs.

Run on the desktop through rrun.py. No direct-LLVM, prebuilt guest-function
objects, generated reference headers, or GPL sources enter this build. A hybrid
bridge may use its recorded permissive fiber archive with pinned license data.
"""
import argparse
from concurrent.futures import FIRST_COMPLETED, ThreadPoolExecutor, wait
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import time
from .backend.module import emit
from .backend.bridge_adapter import emit_support_from_registry
from .backend.include_overlay import IncludePlan,preflight_registry,prepare_depfile_verifier
from . import replacements
from .source_paths import source_suffix
from .runtime_identity import select_runtime,runtime_snapshot
from .build_report import object_sizes,batch_sizes,build_identity


def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()


def owned_first_include_flags(runtime_include, tree, hand, bridge=None, legacy_include_dirs=(),
                              quoted_include_dirs=()):
    """Keep owned compiler interfaces ahead of every legacy replacement -I."""
    paths = [runtime_include, tree, hand]
    if bridge is not None:
        paths.append(bridge)
    paths.extend(legacy_include_dirs)
    return [flag for path in quoted_include_dirs for flag in ('-iquote',str(path))]+ \
           ['-I'+str(path) for path in paths]


def load_wrapper_warning_review(path, external):
    """Accept only explicitly reviewed diagnostics on unchanged wrapper inputs."""
    if path is None:
        return {}, None
    path = Path(path).resolve()
    content = path.read_bytes()
    review = json.loads(content)
    if review.get('schema') != 1 or not isinstance(review.get('sources'), list):
        raise ValueError('invalid wrapper warning review')
    wrappers = {row['path']:row for row in external if row['role']=='wrapper'}
    policies = {}
    for row in review['sources']:
        source = row['path']
        warnings = row.get('warnings')
        if (source in policies or source not in wrappers or
                row.get('sha256') != wrappers[source]['sha256'] or
                not isinstance(warnings,list) or not warnings or
                any(w not in ('sign-compare','tautological-bitwise-compare') for w in warnings) or
                not row.get('reason')):
            raise ValueError('wrapper warning review lacks an exact accepted source binding')
        policies[source] = tuple('-Wno-error='+warning for warning in sorted(set(warnings)))
    return policies, {'path':str(path),'sha256':hashlib.sha256(content).hexdigest(),
                      'sources':review['sources']}


def source_compile_flags(flags, source, *, replacement_wrapper=False, reviewed_warnings=()):
    """Keep strict diagnostics except wrappers' generated unused constructs."""
    source = Path(source)
    compile_flags = list(flags)
    if source_suffix(source) == '.cpp':
        compile_flags[0] = '-std=c++17'
        compile_flags += ['-fno-exceptions', '-fno-rtti']
    elif source_suffix(source) in ('.s', '.S'):
        compile_flags = [flag for flag in flags if not flag.startswith(
            ('-std=', '-ffp-', '-fno-fast-math', '-fno-strict-aliasing'))]
    if replacement_wrapper:
        if source_suffix(source) not in ('.c', '.cpp'):
            raise ValueError('replacement wrapper must be C or C++ source')
        # Clang's -Wunused group excludes -Wunused-parameter from -Wextra.
        compile_flags.extend(['-Wno-unused','-Wno-unused-parameter','-Wno-parentheses-equality'])
        compile_flags.extend(reviewed_warnings)
    elif reviewed_warnings:
        raise ValueError('reviewed warnings apply only to replacement wrappers')
    return compile_flags


def namespace_compile_flags(flags, *, canonical, compatibility=False, prelude=None):
    """Keep canonical owned output strict and scope old ABI aliases to the compatibility island."""
    result = [*flags, *(['-DNIMBUS_NO_LEGACY_NAMES'] if canonical and not compatibility else [])]
    if canonical and compatibility:
        if prelude is None:
            raise ValueError('canonical compatibility sources need the owned Nimbus prelude')
        result.extend(['-include', str(prelude),
                       '-Ddolrecomp_f32_from_bits=nimbus_f64_from_f32_bits',
                       '-Ddolrecomp_f32_to_bits=nimbus_f32_bits_from_f64'])
    return result


def verify_canonical_dependencies(depfile, runtime, mapped_targets=None):
    legacy = {runtime / 'include' / path for path in
              ('cpu/cpu.h', 'cpu/nimbus_types.h', 'common/types.h')}
    text=Path(depfile).read_text().replace('\\\n',' ').replace('\\\r\n',' ')
    if ':' not in text:
        raise ValueError('compiler depfile has no target separator')
    mappings=mapped_targets or {}
    observed={Path(os.path.abspath(path)) for path in shlex.split(text.split(':',1)[1])}
    reached={mappings[path] if path in mappings else path.resolve(strict=True) for path in observed}
    reached.update(path for path in observed if path in legacy)
    if reached & legacy:
        raise ValueError('canonical translation unit reached a legacy runtime shim: ' +
                         ', '.join(map(str, sorted(reached & legacy))))


def compile_bounded(jobs, worker, max_workers, progress=None):
    """Compile with at most max_workers jobs submitted; return original order.

    A failed future stops new submissions before draining already-running work.
    The executor never holds a backlog of thousands of queued compiler jobs.
    """
    if max_workers < 1:
        raise ValueError('compile jobs must be positive')
    results = [None] * len(jobs)
    pending = {}
    next_index = 0
    completed = 0
    pool = ThreadPoolExecutor(max_workers=max_workers)
    try:
        while next_index < len(jobs) and len(pending) < max_workers:
            pending[pool.submit(worker, jobs[next_index])] = next_index
            next_index += 1
        while pending:
            done, _ = wait(pending, return_when=FIRST_COMPLETED)
            ordered_done = sorted(done, key=pending.__getitem__)
            failure = None
            for future in ordered_done:
                failure = future.exception()
                if failure is not None:
                    break
            if failure is not None:
                raise failure
            for future in ordered_done:
                index = pending.pop(future)
                results[index] = future.result()
                completed += 1
                if progress is not None:
                    progress(completed, len(jobs))
            while next_index < len(jobs) and len(pending) < max_workers:
                pending[pool.submit(worker, jobs[next_index])] = next_index
                next_index += 1
    except BaseException:
        for future in pending:
            future.cancel()
        pool.shutdown(wait=True, cancel_futures=True)
        raise
    else:
        pool.shutdown(wait=True)
    return results


def compile_priority_first(jobs, worker, max_workers, priority_indices=(), progress=None):
    """Launch priority sources first, then restore original link/object order."""
    priority = tuple(priority_indices)
    if len(set(priority)) != len(priority) or any(index < 0 or index >= len(jobs) for index in priority):
        raise ValueError('invalid priority compilation indices')
    prioritized = set(priority)
    schedule = [*priority, *(index for index in range(len(jobs)) if index not in prioritized)]
    compiled = compile_bounded(schedule, lambda index: (index, worker(jobs[index])),
                              max_workers, progress)
    objects = [None] * len(jobs)
    for index, obj in compiled:
        objects[index] = obj
    return objects


def main(argv=None):
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tree',required=True);parser.add_argument('--out',required=True)
    parser.add_argument('--runtime-root',
                        help='owned CPU runtime; selected from the emitted namespace by default')
    parser.add_argument('--game',required=True);parser.add_argument('--jobs',type=int,default=8)
    parser.add_argument('--cc',default='clang-20');parser.add_argument('--fastmem',action='store_true')
    parser.add_argument('--cxx',default='clang++-20')
    parser.add_argument('--size-tool',default='size',help='size executable; use the NDK llvm-size for Android builds')
    parser.add_argument('--opt',choices=('O0','O1','O2','O3'),default='O2')
    parser.add_argument('--expected-functions',type=int)
    parser.add_argument('--wrapper-warning-review',type=Path)
    parser.add_argument('--validation-overlay',action='store_true',
                        help='explicitly build an unqualified hand overlay with pending E2/C9')
    parser.add_argument('--allocator-trace',action='store_true',
                        help='diagnostic allocator trace in owned hybrid support only')
    args=parser.parse_args(argv)
    tree=Path(args.tree).resolve();out=Path(args.out).resolve()
    manifest_bytes=(tree/'manifest.json').read_bytes()
    manifest_sha256=hashlib.sha256(manifest_bytes).hexdigest()
    manifest=json.loads(manifest_bytes)
    runtime,runtime_flavor=select_runtime(manifest,args.runtime_root)
    runtime_before=runtime_snapshot(runtime)
    canonical=manifest.get('cpu_namespace')=='nimbus-r2'
    if args.expected_functions is not None and manifest['function_count']!=args.expected_functions:
        raise ValueError('function coverage differs from requested game configuration')
    if manifest['ir_backend']!='clang':raise ValueError('only emitted C is accepted')
    specification={key:manifest.get(key,[] if key!='context' else {}) for key in
                   ('replacements','external_sources','external_libraries','context','hand_attachments')}
    specification['schema']=1
    specification['replacements']=[row|(row.get('qualification') or {}) for row in specification['replacements']]
    specification['hand_attachments']=[row|(row.get('qualification') or {})
                                       for row in specification['hand_attachments']]
    if 'hand_validation' in manifest:specification['hand_validation']=manifest['hand_validation']
    registry=replacements.parse(specification,manifest['version'],validation_overlay=args.validation_overlay)
    registry.verify_hand_evidence(tree,runtime_manifest_sha256=runtime_before["manifest_sha256"])
    if args.allocator_trace and not registry.context.get('bridge_inputs'):
        raise ValueError('allocator trace requires the owned hybrid bridge')
    triple=subprocess.check_output([args.cc,'-dumpmachine'],text=True).strip()
    target='x86_64-linux' if triple.startswith('x86_64') and 'linux' in triple else triple
    registry.verify_external_libraries(tree,target)
    external=manifest.get('external_sources',[])
    warning_policies,warning_review=load_wrapper_warning_review(args.wrapper_warning_review,external)
    for row in external:
        source=Path(row['path'])
        if not source.is_absolute():raise ValueError('replacement build input must be an absolute path')
        if source_suffix(source) not in ('.c','.cpp','.S','.s','.h','.inc'):raise ValueError('replacement input must be source code or a header')
        if row.get('ownership') not in ('owner','game_derived','permissive'):
            raise ValueError('replacement source ownership is not accepted')
        if sha(source)!=row['sha256']:raise ValueError('replacement source changed after emission: '+str(source))
    for row in manifest['functions']:
        source=tree/'funcs'/(row['symbol']+'.c')
        if sha(source)!=row['sha256']:raise ValueError('emitted source was edited after emission: '+str(source))
    for relative,expected in manifest.get('support_sha256',{}).items():
        path=(tree/relative).resolve()
        if not path.is_relative_to(tree):raise ValueError('source path escapes emitted tree')
        if sha(path)!=expected:raise ValueError('support source was edited after emission: '+str(path))
    out.mkdir(parents=True,exist_ok=True);(out/'objects').mkdir(exist_ok=True)
    (out/'module.c').write_text(emit(manifest,args.game))
    support=[];include_plan=IncludePlan({}, {'sources':[],'mapped_interfaces':[],'includes':[]})
    overlay_flags=[];bridge_include=None;legacy_include_dirs=[]
    if registry.context.get('bridge_inputs'):
        bridge=out/'bridge';bridge.mkdir(exist_ok=True)
        for name,source in emit_support_from_registry(registry,tree).items():
            path=bridge/name;path.write_text(source);support.append(path)
        include_plan=preflight_registry(registry,stage_dir=bridge,generated_header=tree/'generated.h',
                                        runtime_root=runtime,
                                        include_dirs=registry.context.get('include_dirs',[]))
        overlay=bridge/'includes.json';overlay.write_text(include_plan.overlay_json())
        (bridge/'include-audit.json').write_text(include_plan.audit_json())
        overlay_flags=['-ivfsoverlay',str(overlay)]
        bridge_include=bridge
        legacy_include_dirs=registry.context.get('include_dirs',[])
    elif registry.legacy_count:
        raise ValueError('legacy replacement wrappers require their recorded callback bridge')
    quote_dirs=(runtime/'include',runtime/'src') if runtime_flavor=='nimbus-cpu-r2' else ()
    flags=['-std=c11','-'+args.opt,'-g1','-fPIC','-Wall','-Wextra','-Werror','-ffp-contract=off','-fno-fast-math',
           '-fno-strict-aliasing','-ffunction-sections','-fdata-sections',
           *overlay_flags,*owned_first_include_flags(runtime/'include',tree,
                                                      Path(__file__).parent/'hand',
                                                      bridge_include,legacy_include_dirs,
                                                      quoted_include_dirs=quote_dirs)]
    if not args.fastmem:flags.append('-DNIMBUS_NO_FASTMEM')
    if args.allocator_trace:flags.append('-DNIMBUS_ALLOCATOR_TRACE')
    jobs=[(tree/'unity'/b['file'],b['file']) for b in manifest['batches']]
    jobs.extend([(tree/'dispatch.c','dispatch.c'),(out/'module.c','module.c'),(runtime/'src/nimbus_cpu.c','nimbus_cpu.c')])
    if 'replacements.c' in manifest.get('support_sha256',{}):
        jobs.append((tree/'replacements.c','replacements.c'))
    hand_sources={path for entry in registry.raw_hands for path in entry.sources}
    if any(row['role']=='hand' and row['path'] not in hand_sources for row in external):
        raise ValueError('orphan hand source cannot become a standalone translation unit')
    external_job_indices=[];wrapper_job_names=set()
    for index,row in enumerate(external):
        source=Path(row['path'])
        if str(source) not in hand_sources and row['role'] not in ('header','include') and source_suffix(source) in ('.c','.cpp','.S','.s'):
            name=f'external_{index:05d}_{source.name}'
            external_job_indices.append(len(jobs))
            if row['role']=='wrapper':wrapper_job_names.add(name)
            jobs.append((source,name))
    jobs.extend((path,path.name) for path in support if source_suffix(path)=='.c')
    compatibility_names={jobs[index][1] for index in external_job_indices}
    compatibility_names.update(path.name for path in support if source_suffix(path)=='.c')
    compatibility_prelude=(runtime/'include'/'nimbus_prelude.h'
                           if canonical and compatibility_names else None)
    dependency_sources={str(path.resolve()):sha(path) for path in runtime.joinpath('include').rglob('*') if path.is_file()}
    dependency_sources.update({str((runtime/'src/nimbus_estimates.inc').resolve()):sha(runtime/'src/nimbus_estimates.inc')})
    dependency_sources.update({str(path.resolve()):sha(path) for path in Path(__file__).parent.joinpath('hand').glob('*.h')})
    dependency_sources.update({str(path.resolve()):sha(path) for path in support})
    dependency_sources.update({str((tree/'funcs'/(row['symbol']+'.c')).resolve()):row['sha256'] for row in manifest['functions']})
    dependency_sources.update({str((tree/path).resolve()):expected for path,expected in manifest.get('support_sha256',{}).items()})
    dependency_sources.update({str(path.resolve()):sha(path) for path,_ in jobs})
    dependency_sources.update({str(Path(row['path']).resolve()):row['sha256'] for row in external})
    for entry in registry.raw_hands:
        for record in entry.qualification['gate_evidence'].values():
            if record is not None:
                evidence_path=Path(record['path'])
                if not evidence_path.is_absolute():evidence_path=tree/evidence_path
                dependency_sources[str(evidence_path.resolve())]=record['sha256']
    dependency_records=[{'path':path,'sha256':expected} for path,expected in dependency_sources.items()]
    dependency_verifier=prepare_depfile_verifier(include_plan,dependency_records)
    mapped_targets={path:pinned.resolved for path,pinned in dependency_verifier.mapped.items()}
    start=time.monotonic()
    def compile(job):
        source,name=job;obj=out/'objects'/(name+'.o');log=obj.with_suffix('.log')
        depfile=obj.with_suffix('.d');compiler=args.cxx if source_suffix(source)=='.cpp' else args.cc
        compile_flags=source_compile_flags(flags, source, replacement_wrapper=name in wrapper_job_names,
                                          reviewed_warnings=warning_policies.get(str(source),()))
        is_compatibility=name in compatibility_names
        compile_flags=namespace_compile_flags(compile_flags,canonical=canonical,
                                              compatibility=is_compatibility,
                                              prelude=compatibility_prelude)
        with log.open('w') as stream:
            result=subprocess.run([compiler,*compile_flags,'-MMD','-MF',str(depfile),'-c',str(source),'-o',str(obj)],
                                  stdout=stream,stderr=subprocess.STDOUT)
        if result.returncode:raise RuntimeError(f'compile failed: {source}\n'+log.read_text()[-5000:])
        dependency_verifier.verify(depfile)
        if canonical and name not in compatibility_names:
            verify_canonical_dependencies(depfile,runtime,mapped_targets)
        return obj
    def progress(i, total):
        if i%25==0 or i==total:
            print(f'Compiled {i}/{total} ({time.monotonic()-start:.1f}s)',flush=True)
    objects=compile_priority_first(jobs, compile, args.jobs, external_job_indices, progress)
    module=out/(args.game+'.so')
    with (out/'link.log').open('w') as log:
        linked=subprocess.run([args.cc,'-shared','-fuse-ld=lld','-Wl,-z,defs','-Wl,-Bsymbolic','-Wl,--gc-sections',
                        '-o',str(module),*map(str,objects),*(lib.path for lib in registry.external_libraries),'-lm'],
                       stdout=log,stderr=subprocess.STDOUT,check=False)
    if linked.returncode:
        raise RuntimeError('link failed; see '+str(out/'link.log')+'\n'+
                           (out/'link.log').read_text()[-8000:])
    runtime_after=runtime_snapshot(runtime)
    if runtime_after!=runtime_before:
        raise ValueError('owned CPU runtime changed during core build')
    report={'schema':1,'module':str(module),'module_sha256':sha(module),'qualified':False,
            'builder_sha256':sha(Path(__file__)),
            'include_verifier_sha256':sha(Path(__file__).parent/'backend/include_overlay.py'),
            'module_emitter_sha256':sha(Path(__file__).parent/'backend/module.py'),
            'bridge_adapter_sha256':sha(Path(__file__).parent/'backend/bridge_adapter.py'),
            'raw_llvm':'clang','generated_function_overrides':[r['symbol'] for r in manifest['functions']],
            'compiler_version':manifest['version'],'options_hash':manifest['options_hash'],
            'tree':str(tree),'manifest_sha256':manifest_sha256,
            'runtime_root':str(runtime),'runtime_kind':runtime_flavor,
            'runtime_identity':runtime_before,'runtime_interfaces':runtime_before['interfaces'],
            'compiler':subprocess.check_output([args.cc,'--version'],text=True).splitlines()[0],
            'compile_flags':flags,'fastmem':args.fastmem,'allocator_trace':args.allocator_trace,
            'cpu_namespace':manifest.get('cpu_namespace'),
            'canonical_extra_flags':['-DNIMBUS_NO_LEGACY_NAMES'] if canonical else [],
            'canonical_sources':[str(source) for source,name in jobs
                                 if canonical and name not in compatibility_names],
            'legacy_compatibility_sources':[str(source) for source,name in jobs
                                          if canonical and name in compatibility_names],
            'legacy_compatibility_flags':(namespace_compile_flags([],canonical=True,
                                                                    compatibility=True,
                                                                    prelude=compatibility_prelude)
                                           if compatibility_prelude is not None else []),
            'batches':len(manifest['batches']),
            'replacement_wrapper_extra_flags':['-Wno-unused','-Wno-unused-parameter','-Wno-parentheses-equality'] if wrapper_job_names else [],
            'wrapper_warning_review':warning_review,
            'replacement_wrapper_sources':[str(source) for source,name in jobs if name in wrapper_job_names],
            'compile_schedule':'external sources first; manifest link order preserved',
            'replacements':manifest.get('replacements',[]),'external_sources':external,
            **({'hand_attachments':manifest['hand_attachments'],
                'hand_validation':registry.attachment_validation()} if registry.hand_attachments else {}),
            'external_libraries':[vars(lib) for lib in registry.external_libraries],
            'include_audit':include_plan.audit,'target':target,
            'dependency_sha256':dependency_sources,
            'generated_support_sha256':{path.name:sha(path) for path in support},
            'runtime_source_sha256':sha(runtime/'src/nimbus_cpu.c'),
            'sources':[str(s) for s,_ in jobs],'elapsed_seconds':round(time.monotonic()-start,3)}
    report['object_sizes']=object_sizes(objects,args.size_tool)
    size_report=batch_sizes(manifest,report['object_sizes'])
    size_report.update(module_sha256=report['module_sha256'],manifest_sha256=manifest_sha256)
    size_path=out/'SIZE.json'
    size_path.write_text(json.dumps(size_report,indent=2)+'\n')
    report['batch_size_report']={'path':str(size_path),'sha256':sha(size_path)}
    report['build_identity']=build_identity(manifest,report['compiler'],flags,target,
                                            runtime_before,report['builder_sha256'],dependency_sources)
    (out/'BUILD.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({'built':str(module),'sha256':report['module_sha256'],'qualified':False}),flush=True)


if __name__=='__main__':main()
