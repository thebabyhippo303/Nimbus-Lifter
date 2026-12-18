# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Merge completed E1 shards and explicitly closed, source-bound recoveries."""
import argparse
import hashlib
import json
from pathlib import Path
import re


def digest(path):
    value = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            value.update(block)
    return value.hexdigest()


def read(path):
    return json.loads(Path(path).read_text())


def require(condition, message):
    if not condition:
        raise ValueError(message)


def harness_identity(inputs):
    """Bind canonical Python code and staged runtime code, ignoring host locations."""
    selected = {}
    for name, sha in inputs.items():
        if '/recomp/' in name:
            # Both canonical nimbus/recomp and isolated compiler/recomp
            # snapshots must bind every captured package input.
            selected['recomp/' + name.rsplit('/recomp/', 1)[1]] = sha
        elif name.endswith(('/difftest.py', '/runtime/dt_rt.c', '/runtime/dt.h', '/C4.json')):
            key = '/'.join(Path(name).parts[-2:]) if '/runtime/' in name else Path(name).name
            selected.setdefault(key, []).append(sha)
        elif name.endswith('/cgwp/fastmem_test.o'):
            selected['fastmem_test.o'] = sha
    for key, value in selected.items():
        if isinstance(value, list):
            selected[key] = sorted(value)
    require('difftest.py' in selected and 'runtime/dt_rt.c' in selected,
            'production harness bindings missing')
    return selected


def _compact_hash(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True, separators=(',', ':')).encode()).hexdigest()


def recovery_identity(inputs):
    """Same-host resume binding, excluding only path-bearing adapter receipts."""
    stable = {key: value for key, value in inputs.items()
              if key not in ('test_harness_inputs', 'schedule_from')}
    files = {}
    for path, sha in inputs['test_harness_inputs'].items():
        if '/test-only-cpu-symbols/' in path:
            name = Path(path).name
            if name == 'receipt.json':
                continue  # Its object/map bytes and adapter/tool inputs remain bound.
            files['derived/' + name] = sha
        else:
            files[path] = sha
    stable['test_harness_inputs'] = files
    return stable


def recover_completed_batches(spec, validated_receipts, ancestors=frozenset()):
    """Close sealed batch results against a completed, identical-input restart.

    The interrupted outer run is not relabeled successful. Its original state,
    sealed batch files, context, log and interruption record remain explicit.
    """
    original = Path(spec['original_dir'])
    seed = spec['seed']
    key = (str(original.resolve()), seed)
    require(key not in ancestors, 'cyclic checkpoint recovery')
    direct = spec.get('successor_receipts',
                      [spec['successor_receipt']] if spec.get('successor_receipt') else [])
    successors = {Path(path).resolve() for path in direct}
    future = set()
    descendants = []
    child_refs = []
    for path in successors:
        require(path in validated_receipts, 'recovery successor was not validated')
        require(validated_receipts[path]['seeds'] == [seed], 'recovery seed differs from restart')
        selected = set(validated_receipts[path]['functions'])
        require(not (future & selected), 'overlapping recovery successors')
        future.update(selected)
    for child in spec.get('successor_recoveries', []):
        require(child['seed'] == seed, 'recovery child seed differs')
        source, selection, leaves, earlier = recover_completed_batches(child, validated_receipts,
                                                                      ancestors | {key})
        require(not (future & selection), 'overlapping recovery successors')
        future.update(selection); successors.update(leaves)
        descendants.extend([*earlier, source])
        child_refs.append({'receipt': source['receipt'], 'receipt_sha256': source['receipt_sha256']})
    require(successors, 'recovery has no completed successor')
    receipt_path = original / f'seed{seed}-evidence.json'
    prior = read(receipt_path)
    require(prior.get('gate') == 'E1' and prior.get('seeds') == [seed] and
            prior.get('cases_per_seed_per_function') == 2000 and prior.get('modes') == 'both' and
            all(prior.get(flag) is True for flag in ('real_callees', 'dispatcher_model', 'fastmem_adapter')),
            'interrupted run parameters differ')
    for successor_path in successors:
        successor = validated_receipts[successor_path]
        require(prior.get('manifest_sha256') == successor['manifest_sha256'] and
                prior.get('options_hash') == successor['options_hash'] and
                prior.get('oracle') == successor['oracle'] and
                prior.get('nolog_helpers', []) == successor.get('nolog_helpers', []),
                'recovery tree/oracle/log policy differs')
        require(recovery_identity(prior['input_hashes_before']) ==
                recovery_identity(successor['input_hashes_after']), 'recovery input identity differs')
    context_path = original / f'seed{seed}-checkpoint-context.json'
    context = read(context_path)
    selection = original / 'selection.txt'
    require(context.get('role') == 'E1_BATCH_PROGRESS_CONTEXT' and context.get('seed') == seed and
            context.get('cases') == 2000 and context.get('input_identity') == prior['input_hashes_before'],
            'checkpoint context differs from interrupted run')
    require(context.get('selected_names_sha256') == digest(selection) and
            selection.read_text().splitlines() == prior['functions'] and
            context.get('selected_count') == len(prior['functions']), 'checkpoint selection differs')
    names = set()
    batches = []
    for path in sorted((original / f'seed{seed}-batches').glob('*.json')):
        data = read(path)
        batch_names = data.get('batch_names', [])
        require(data.get('status') == 'completed_batch_unqualified' and data.get('seed') == seed and
                data.get('cases') == 2000 and data.get('checkpoint_context_sha256') == digest(context_path)
                and data.get('checkpoint_context') == context, 'batch context or parameters differ')
        require(batch_names and len(batch_names) == len(set(batch_names)) and
                data.get('batch_names_sha256') == _compact_hash(batch_names) and
                not (names & set(batch_names)), 'duplicate or invalid completed batch names')
        rows = data.get('results', {})
        require(set(rows) == set(batch_names) and all(
            row.get('func') == name and row.get('status') == 'pass' and row.get('failed') == 0 and
            row.get('cases') == 2000 for name, row in rows.items()), 'batch result is incomplete or failing')
        names.update(batch_names)
        batches.append({'path': str(path.resolve()), 'sha256': digest(path), 'functions': batch_names})
    require(names and not (names & future) and names | future == set(prior['functions']),
            'recovery and restart do not exactly partition interrupted selection')
    log = original / f'seed{seed}.log'
    interruption = Path(spec['interruption_record'])
    require(log.is_file() and interruption.is_file(), 'interruption log/record missing')
    invocation = spec['original_invocation']
    for flag, value in (('--cases', '2000'), ('--seeds', str(seed))):
        require(flag in invocation and invocation[invocation.index(flag) + 1] == value,
                'original invocation parameters differ')
    runner = Path(spec['runner_source'])
    require(runner.is_file(), 'original runner source missing')
    source = {'kind': 'recovered_completed_batches', 'seed': seed, 'functions': sorted(names),
            'receipt': str(receipt_path.resolve()), 'receipt_sha256': digest(receipt_path),
            'original_outer_complete': prior.get('complete'), 'original_outer_exit': prior.get('exit_status'),
            'context': str(context_path.resolve()), 'context_sha256': digest(context_path),
            'log': str(log.resolve()), 'log_sha256': digest(log), 'batches': batches,
            'interruption_record': str(interruption.resolve()), 'interruption_sha256': digest(interruption),
            'successor_receipts': [{'path': str(path), 'sha256': digest(path)} for path in sorted(successors)],
            'successor_recoveries': child_refs,
            'runner_source': str(runner.resolve()), 'runner_sha256': digest(runner),
            'command': invocation, 'command_provenance': spec['command_provenance'],
            'qualification_basis': 'Sealed completed batch outputs plus identical-input completed restart; no invented original exit status.'}
    return source, set(prior['functions']), successors, descendants


def merge(manifest_path, build_path, core_path, receipts, expected_count=9969, recoveries=(),
          expected_nolog=()):
    require(len(expected_nolog) == len(set(expected_nolog)) and
            all(re.fullmatch(r'ppc_[A-Za-z_0-9]+', name) for name in expected_nolog),
            'log policy requires distinct exact helper names')
    manifest, build = read(manifest_path), read(build_path)
    rows = manifest['functions']
    expected = {row['symbol'] for row in rows}
    require(len(rows) == len(expected) == expected_count == manifest['function_count'],
            'manifest does not contain exact function coverage')
    manifest_sha = digest(manifest_path)
    require(build['manifest_sha256'] == manifest_sha, 'core build is bound to a different manifest')
    require(build['options_hash'] == manifest['options_hash'], 'core options differ from tree')
    overrides = build['generated_function_overrides']
    require(len(overrides) == len(set(overrides)) == expected_count and set(overrides) == expected,
            'core does not override every emitted function')
    require(build['raw_llvm'] == 'clang', 'core did not use emitted C')
    core_sha = digest(core_path)
    require(core_sha == build['module_sha256'], 'core binary differs from build receipt')
    covered = {101: set(), 202: set()}
    bindings = None
    sources = []
    validated_receipts = {}
    for path in map(Path, receipts):
        data = read(path)
        require(data.get('gate') == 'E1' and data.get('complete') is True and
                data.get('pass') is True and data.get('exit_status') == 0,
                f'incomplete or failing seed receipt: {path}')
        seeds = data.get('seeds')
        require(isinstance(seeds, list) and len(seeds) == 1 and seeds[0] in covered,
                'each shard must be one requested seed')
        seed = seeds[0]
        names = data.get('functions', [])
        require(isinstance(names, list) and names and len(names) == len(set(names)) and set(names) <= expected,
                'invalid shard function selection')
        require(not (covered[seed] & set(names)), 'overlapping shard coverage')
        require(data.get('manifest_sha256') == manifest_sha and
                data.get('options_hash') == manifest['options_hash'], 'shard tree identity differs')
        require(data.get('cases_per_seed_per_function') == 2000 and data.get('modes') == 'both' and
                all(data.get(flag) is True for flag in ('real_callees', 'dispatcher_model', 'fastmem_adapter')),
                'shard uses different E1 parameters')
        require(data.get('nolog_helpers', []) == list(expected_nolog),
                'shard helper log policy was not explicitly selected')
        before, after = data.get('input_hashes_before'), data.get('input_hashes_after')
        require(isinstance(before, dict) and before == after, 'shard inputs changed during execution')
        require(before.get('runtime_identity') == build['runtime_identity'],
                'shard CPU runtime differs from built core')
        this_binding = {key: data.get(key) for key in (
            'function_sources_sha256', 'support_files_sha256', 'runtime_headers_sha256',
            'runtime_header_hashes', 'cpu_object_sha256', 'cpu_object_provenance', 'oracle')}
        require(all(value is not None for value in this_binding.values()), 'incomplete shared input binding')
        this_binding['harness'] = harness_identity(before['test_harness_inputs'])
        if bindings is None:
            bindings = this_binding
        require(bindings == this_binding, 'shards used different source/runtime/harness inputs')
        require(data.get('coverage') == [{'errors': [], 'expected': len(names), 'observed': len(names),
                                         'pass': True, 'seed': seed}] and
                data.get('totals') == [{'pass': len(names)}], 'receipt coverage is incomplete')
        commands = data.get('commands', [])
        require(len(commands) == 1, 'per-seed command missing')
        command = commands[0]
        for key, value in (('--cases', '2000'), ('--seed', str(seed)), ('--modes', 'both')):
            require(key in command and command[command.index(key) + 1] == value,
                    'command does not use exact E1 parameters')
        require(all(flag in command for flag in ('--real-callees', '--dispatcher-model', '--no-skip-identical')),
                'command omitted required E1 coverage flags')
        if expected_nolog:
            require('--nolog' in command and command[command.index('--nolog') + 1] == ','.join(expected_nolog),
                    'command helper log policy differs')
        else:
            require(not any(arg == '--nolog' or arg.startswith('--nolog=') for arg in command),
                    'unexpected command helper log policy')
        nolog=data.get('nolog_helpers',[])
        require(isinstance(nolog,list) and len(nolog)==len(set(nolog)) and
                all(isinstance(name,str) and name.startswith('ppc_') for name in nolog),
                'invalid nolog helper evidence')
        require((not nolog and '--nolog' not in command) or
                ('--nolog' in command and command[command.index('--nolog')+1]==','.join(nolog)),
                'command nolog helpers differ from evidence')
        summary_path = path.parent / f'seed{seed}' / 'summary.json'
        require(digest(summary_path) == data.get('summary_sha256'), 'summary digest differs from receipt')
        summary = read(summary_path)
        config = summary.get('config', {})
        require(all(config.get(k) == v for k, v in {
            'seed': seed, 'cases': 2000, 'modes': 'both', 'real_callees': True,
            'callee_abi': False, 'no_fp_enables': False}.items()), 'summary parameters differ')
        results = summary.get('functions', {})
        require(set(results) == set(names) and summary.get('totals') == {'pass': len(names)},
                'summary does not cover exactly the selected functions')
        require(all(row.get('func') == name and row.get('status') == 'pass' and
                    row.get('failed') == 0 and row.get('cases') == 2000 for name, row in results.items()),
                'summary contains an incomplete or failing function')
        log = path.parent / f'seed{seed}.log'
        require(log.is_file(), 'seed log missing')
        sources.append({'receipt': str(path.resolve()), 'receipt_sha256': digest(path),
                        'summary': str(summary_path.resolve()), 'summary_sha256': digest(summary_path),
                        'log': str(log.resolve()), 'log_sha256': digest(log),
                        'seed': seed, 'functions': sorted(names), 'command': command})
        covered[seed].update(names)
        validated_receipts[path.resolve()] = data
    for spec in recoveries:
        source, _, _, earlier = recover_completed_batches(spec, validated_receipts)
        for part in [*earlier, source]:
            seed, names = part['seed'], set(part['functions'])
            require(names <= expected and not (names & covered[seed]), 'overlapping recovery coverage')
            covered[seed].update(names)
            sources.append(part)
    require(all(names == expected for names in covered.values()), 'missing full-tree seed coverage')
    return {'schema': 1, 'role': 'E1_SHARDED_COVERAGE', 'gate': 'E1', 'complete': True,
            'pass': True, 'qualified': False, 'function_count': expected_count,
            'seeds': [101, 202], 'cases_per_seed_per_function': 2000, 'modes': 'both',
            'real_callees': True, 'dispatcher_model': True, 'fastmem_adapter': True,
            'nolog_helpers': list(expected_nolog),
            'nolog_helpers':next(iter(validated_receipts.values())).get('nolog_helpers',[]) if validated_receipts else [],
            'full_tree': True,
            'coverage': [{'seed': seed, 'expected': expected_count, 'observed': len(names),
                          'pass': True, 'errors': []} for seed, names in covered.items()],
            'totals': [{'pass': len(names)} for names in covered.values()],
            'manifest_sha256': manifest_sha, 'options_hash': manifest['options_hash'],
            'build_sha256': digest(build_path), 'core_sha256': core_sha,
            'function_sources_sha256': bindings['function_sources_sha256'],
            'support_files_sha256': bindings['support_files_sha256'],
            'runtime_headers_sha256': bindings['runtime_headers_sha256'],
            'runtime_header_hashes': bindings['runtime_header_hashes'],
            'cpu_object_sha256': bindings['cpu_object_sha256'],
            'cpu_namespace': manifest.get('cpu_namespace'),
            'oracle': bindings['oracle'], 'runtime_identity': build['runtime_identity'],
            'commands': [source['command'] for source in sources],
            'shared_inputs': bindings, 'sources': sources,
            'limits': ['E1 only, against the oracle named in shared_inputs; other required old-tree comparisons are not implied.',
                       'Performance, hand-unit, Android and game qualification are separate gates.']}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--manifest', required=True)
    parser.add_argument('--build', required=True)
    parser.add_argument('--core', required=True)
    parser.add_argument('--receipt', action='append', required=True)
    parser.add_argument('--recovery', action='append', default=[], help='explicit checkpoint recovery specification JSON')
    parser.add_argument('--expected-nolog', default='',
                        help='explicit exact helper log omissions required in every receipt/command')
    parser.add_argument('--out', required=True)
    args = parser.parse_args()
    result = merge(args.manifest, args.build, args.core, args.receipt,
                   recoveries=[read(path) for path in args.recovery],
                   expected_nolog=tuple(args.expected_nolog.split(',')) if args.expected_nolog else ())
    Path(args.out).write_text(json.dumps(result, indent=2, sort_keys=True) + '\n')
    print(json.dumps({key: result[key] for key in ('pass', 'coverage', 'core_sha256')}))


if __name__ == '__main__':
    main()
