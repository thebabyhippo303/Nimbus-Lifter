# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Section-G inventory, selection, and fresh hand/base validation.

All emission, compilation and tests run on a permitted remote machine. The
catalog remains unchanged: passing E3 is not permission to activate a unit.
"""
from recomp.workspace import SOURCE_ROOT
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

from recomp import VERSION, config, passes
from recomp.backend import cprint, hand, header
from recomp.frontend.dol import load as load_dol
from recomp.frontend.ranges import FunctionRange, read_ranges
from recomp.ir.build import build
from recomp.ir.effects import runtime_table
from recomp.ir.verify import verify
from recomp.replacements import Entry
from recomp.runtime_identity import runtime_snapshot
from .catalog import Catalog, ROOT, address, file_path


def sha(data):
    return hashlib.sha256(data).hexdigest()


def write_json(path, data):
    Path(path).write_text(json.dumps(data, sort_keys=True, indent=2) + '\n')


def prepare(catalog, unit, args, out):
    game = config.load(args.game or catalog.data['game'])
    dol_path = Path(game.input('dol'))
    data = dol_path.read_bytes()
    if sha(data) != unit.get('bound_dol_sha256'):
        raise ValueError('hand unit DOL identity differs')
    image = load_dol(data)
    start, end = address(unit['address']), address(unit['end'])
    guest = image.read(start, end - start)
    if guest != bytes.fromhex(''.join(unit['expected_guest_words'])):
        raise ValueError('hand unit complete guest bytes differ')
    function_range = FunctionRange(start, end, unit['name'], 'map')
    policy = game.options(function_range.symbol)
    function = build(image, function_range, policy.budget)
    effects = runtime_table()
    applied = [*policy.passes, *args.candidate_pass]
    passes.validate_candidates(applied)
    for name in applied:
        function = passes.apply_candidate(name, function, effects)
    verify(function, effects)
    return function, image.entry, guest, effects, applied


def stage(catalog, unit, function, entry_pc, guest, effects, destination, role):
    """Regenerate from IR; never rewrite the emitted base's C text."""
    destination.mkdir(parents=True, exist_ok=False)
    (destination / 'funcs').mkdir()
    (destination / 'hand').mkdir()
    symbol = function.range.symbol
    options = {'version': VERSION, 'runtime_effects_sha256': effects.sha256,
               'hand_test_role': role, 'unit': unit['address'],
               'guest_sha256': sha(guest), 'sources': catalog.snapshot(unit),
               'functions': {symbol: {'budget': function.budget}}}
    option_hash = sha(json.dumps(options, sort_keys=True, separators=(',', ':')).encode())
    sources = []
    for name in unit['sources']:
        target = destination / 'hand' / Path(name).name
        target.write_bytes(file_path(catalog.root, name).read_bytes())
        sources.append(str(target.resolve()))
    (destination / 'hand/nimbus_hand.h').write_bytes((ROOT / 'nimbus_hand.h').read_bytes())
    attached = role != 'base'
    text, mapping = cprint.emit(function, option_hash, symbol + '_base' if attached else symbol)
    if attached:
        record = Entry(function.range.start, 'hand', symbol, True, False,
                       unit['cycle_rule'], {'candidate_test_only': True}, tuple(sources), guest,
                       qualification={'entries': unit['entries']})
        hand.validate_sources(record)
        text, mapping = hand.attach(text, mapping, record, 0)
    path = destination / 'funcs' / (symbol + '.c'); path.write_text(text)
    # Each production object is a separate TU. This local enable cell needs no
    # provider/host bridge, and a source-side unused cell is explicitly marked.
    declarations = ('static unsigned char nimbus_replacement_enabled_flags[1] '
                    '__attribute__((unused)) = {1};')
    prefix = '#define NIMBUS_HAND_FORCE_FALLBACK ' + ('1' if role == 'fallback' else '0') + '\n'
    (destination / 'generated.h').write_text(prefix + header.emit(
        [function.range], entry_pc, option_hash, (symbol,) if attached else (), declarations))
    (destination / 'lines.json').write_text(json.dumps(mapping) + '\n')
    support = {str(p.relative_to(destination)): sha(p.read_bytes())
               for p in destination.rglob('*') if p.is_file() and p != path}
    manifest = {'schema': 1, 'version': VERSION, 'options_hash': option_hash,
                'options': options, 'cpu_namespace': 'nimbus-r2',
                'runtime_effects_sha256': effects.sha256, 'entry': entry_pc,
                'function_count': 1, 'batches': [], 'ir_backend': 'clang',
                'functions': [{'symbol': symbol, 'start': function.range.start,
                               'end': function.range.end, 'sha256': sha(text.encode()),
                               'name': unit['name'], 'kind': 'map', 'mutable': False}],
                'support_sha256': support, 'validation': {'status': 'hand_test_only'},
                'replacements': [], 'external_sources': [], 'context': {}}
    write_json(destination / 'manifest.json', manifest)
    return manifest


def process(command, log, *, env=None, cwd=None):
    receipt = {'command': command, 'cwd': str(Path(cwd or os.getcwd()).resolve()),
               'log': str(Path(log).resolve()), 'exit': None}
    write_json(Path(log).with_suffix('.command.json'), receipt)
    with Path(log).open('w') as stream:
        result = subprocess.run(command, stdout=stream, stderr=subprocess.STDOUT, env=env, cwd=cwd)
    receipt['exit'] = result.returncode
    write_json(Path(log).with_suffix('.command.json'), receipt)
    if result.returncode:
        raise RuntimeError('hand validation command failed; see ' + str(log))
    return receipt


def targeted(catalog, unit, function, entry_pc, guest, effects, out, compiler):
    """Actual accepted and forced-fallback vectors with full CPU/RAM/GP/FEnv."""
    import re
    runtime = SOURCE_ROOT / 'runtime/nimbus-cpu-r2'
    report = []
    for forced in (False, True):
        folder = out / ('targeted-forced' if forced else 'targeted')
        stage(catalog, unit, function, entry_pc, guest, effects, folder, 'candidate')
        symbol = function.range.symbol
        declarations = 'extern unsigned char nimbus_replacement_enabled_flags[1];'
        if unit['tests'].get('audit_kind') == 'transaction':
            declarations += ('\nvoid nimbus_hand_tx_audit(NimbusCPU *, int);\n'
                             '#define NIMBUS_HAND_TX_AUDIT(cpu, accepted) nimbus_hand_tx_audit(cpu, accepted)\n')
        (folder / 'generated.h').write_text(header.emit(
            [function.range], entry_pc, 'targeted-hand-test', (symbol,), declarations))
        driver = file_path(catalog.root, unit['tests']['driver'])
        binary = folder / 'e3'
        command = [compiler, '-D_GNU_SOURCE', '-DNIMBUS_NO_FASTMEM=1', '-DNIMBUS_NO_LEGACY_NAMES=1',
                   '-D' + unit['tests']['audit_define'] + '=1',
                   '-DNIMBUS_HAND_FORCE_FALLBACK=' + str(int(forced)),
                   '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                   '-ffp-contract=off', '-fno-fast-math', '-frounding-math',
                   '-I' + str(runtime / 'include'), '-I' + str(folder),
                   str(folder / 'funcs' / (symbol + '.c')), str(driver),
                   str(runtime / 'src/nimbus_cpu.c'), '-lm', '-o', str(binary)]
        if unit['tests'].get('audit_kind') == 'transaction':
            command[1:1] = ['-DNIMBUS_HAND_TEST_SYMBOL=' + symbol,
                            '-DNIMBUS_HAND_TEST_BASE=' + symbol + '_base',
                            '-DNIMBUS_HAND_TEST_START=0x%08Xu' % function.range.start,
                            '-DNIMBUS_HAND_TEST_END=0x%08Xu' % function.range.end]
            if unit['tests'].get('requires_psq'):
                command.insert(1, '-DNIMBUS_HAND_TEST_PSQ=1')
            if unit['tests'].get('octree_vectors'):
                command.insert(1, '-DNIMBUS_HAND_TEST_OCTREE=1')
            if unit['tests'].get('tex_filter_vectors'):
                command.insert(1, '-DNIMBUS_HAND_TEST_TEX_FILTER=1')
            if unit['tests'].get('geometry_vectors'):
                command.insert(1, '-DNIMBUS_HAND_TEST_GEOMETRY=1')
            if unit['tests'].get('unavailable_vectors'):
                command.insert(1, '-DNIMBUS_HAND_TEST_UNAVAILABLE={' + ','.join(unit['entries']) + '}')
        compile_record = process(command, folder / 'compile.log')
        run_record = process([str(binary)], folder / 'run.log')
        run_record['executable_sha256'] = sha(binary.read_bytes())
        output = (folder / 'run.log').read_text()
        match = re.search(r'PASS total=(\d+) accepted=(\d+) semantic_fallback=(\d+) outer_fallback=(\d+) callbacks=(\d+)', output)
        if not match:
            raise ValueError('targeted driver omitted actual coverage')
        counts = dict(zip(('total', 'accepted', 'fallback', 'outer', 'callbacks'), map(int, match.groups())))
        exact_accepted = unit['tests'].get('accepted_cases')
        if ((forced and counts['accepted'] != 0) or
                (not forced and exact_accepted is not None and counts['accepted'] != exact_accepted) or
                (not forced and counts['accepted'] < unit['tests'].get('minimum_accepted_cases', 1))):
            raise ValueError('targeted accepted-case coverage differs')
        if min(counts['fallback'], counts['outer']) <= 0 or unit['tests'].get('require_callbacks', True) and counts['callbacks'] <= 0:
            raise ValueError('targeted fallback/callback coverage missing')
        if 'FP-status=fast' not in output or 'FP-status=exact' not in output:
            raise ValueError('targeted FP mode coverage missing')
        if not forced and unit['tests'].get('audit_kind') == 'transaction':
            values = dict(re.findall(r'PASS FP-status=(fast|exact) accepted=(\d+)', output))
            required = unit['tests'].get('accepted_modes', ['fast', 'exact'])
            if len(values) != 2 or any(int(values.get(mode, '0')) <= 0 for mode in required):
                raise ValueError('generated unit lacks accepted coverage in an FP mode')
        report.append({'forced_preconditions_false': forced, 'coverage': counts,
                       'generated_sha256': {str(path.relative_to(folder)): sha(path.read_bytes())
                                            for path in folder.rglob('*') if path.suffix in ('.c', '.h')},
                       'compile': compile_record, 'run': run_record})
    return report


def test_unit(catalog, unit, args, out):
    if unit['status'] not in ('candidate', 'active'):
        raise ValueError('hand unit has no implemented candidate: ' + unit['address'])
    out.mkdir(parents=True, exist_ok=False)
    before = catalog.snapshot(unit)
    function, entry_pc, guest, effects, applied = prepare(catalog, unit, args, out)
    report = {'schema': 1, 'gate': 'E3', 'pass': False, 'qualified': False,
              'symbol': function.range.symbol, 'guest_sha256': sha(guest),
              'emitter_version': VERSION, 'runtime_effects_sha256': effects.sha256,
              'runtime_effects_source': str(getattr(effects, 'source_path', '')),
              'runtime_effects_source_sha256': getattr(effects, 'source_sha256', effects.sha256),
              'source_sha256': {name: sha(file_path(catalog.root, name).read_bytes()) for name in unit['sources']},
              'support_sha256': {'nimbus_hand.h': sha((ROOT / 'nimbus_hand.h').read_bytes())},
              'applied_passes': applied, 'budget': function.budget,
              'handled_entries': [address(value) for value in unit['entries']],
              'commands': [], 'pending': ['E2', 'C9', 'E5', 'E7']}
    runtime = SOURCE_ROOT / 'runtime/nimbus-cpu-r2'
    report['runtime'] = runtime_snapshot(runtime)
    write_json(out / 'E3.json', report)
    try:
        report['targeted'] = targeted(catalog, unit, function, entry_pc, guest, effects, out, args.compiler)
        for role in ('base', 'candidate', 'fallback'):
            stage(catalog, unit, function, entry_pc, guest, effects, out / role, role)
        base_bytes = (out / 'base/funcs' / (function.range.symbol + '.c')).read_bytes()
        report['base_body_sha256'] = sha(base_bytes.split(b'\n', 1)[1])
        report['base_manifest_sha256'] = sha((out / 'base/manifest.json').read_bytes())
        environment = os.environ.copy()
        if args.gate_module_root:
            environment['PYTHONPATH'] = str(Path(args.gate_module_root).resolve())
        for role in ('candidate', 'fallback'):
            gate_out = out / ('production-' + role)
            command = [sys.executable, '-m', 'recomp.tests.run_gate', '--tree', str(out / role),
                       '--oracle', str(out / 'base/funcs'), '--out', str(gate_out),
                       '--functions', function.range.symbol, '--cases', '2000', '--seeds', '101,202',
                       '--jobs', str(args.jobs), '--cpu-object', args.cpu_object]
            report['commands'].append(process(command, out / ('production-' + role + '.log'),
                                              env=environment, cwd=args.gate_module_root))
            evidence = json.loads((gate_out / 'evidence.json').read_text())
            if not evidence.get('complete') or not evidence.get('pass'):
                raise ValueError('production E3 incomplete or failed')
        if catalog.snapshot(unit) != before:
            raise ValueError('hand sources changed during validation')
        report.update(pass_=True, forced_fallback=True, fp_available=True, fp_unavailable=True,
                      fp_modes=['fast', 'exact'], test_source_sha256=before)
        report['pass'] = report.pop('pass_')
    except Exception as error:
        report['error'] = str(error)
        write_json(out / 'E3.json', report)
        raise
    write_json(out / 'E3.json', report)
    return report


def test_e2(catalog, unit, args, out):
    """Use the same production adapter with c18p's required owned prelude."""
    from recomp.tests.run_gate import assess_summary
    symbol = 'func_%08X' % address(unit['address'])
    e3_root = args.e3_root / symbol
    e3 = json.loads((e3_root / 'E3.json').read_text())
    source_hashes = {name: sha(file_path(catalog.root, name).read_bytes()) for name in unit['sources']}
    support_hashes = {'nimbus_hand.h': sha((ROOT / 'nimbus_hand.h').read_bytes())}
    if (e3.get('pass') is not True or e3.get('symbol') != symbol or
            e3.get('source_sha256') != source_hashes or e3.get('support_sha256') != support_hashes or
            e3.get('emitter_version') != VERSION):
        raise ValueError('E2 requires the current unit/header E3 receipt')
    production = json.loads((e3_root / 'production-candidate/evidence.json').read_text())
    if not production.get('complete') or not production.get('pass'):
        raise ValueError('E3 production evidence is incomplete')
    out.mkdir(parents=True, exist_ok=False)
    template = production['commands'][0]
    report = {'schema': 1, 'gate': 'E2', 'pass': False, 'qualified': False, 'symbol': symbol,
              'guest_sha256': e3['guest_sha256'], 'emitter_version': VERSION,
              'source_sha256': source_hashes, 'support_sha256': support_hashes,
              'E3_sha256': sha((e3_root / 'E3.json').read_bytes()), 'runs': []}
    report.update({key: e3[key] for key in ('base_body_sha256', 'applied_passes', 'budget')})
    report['handled_entries'] = e3.get('handled_entries', [address(unit['address'])])
    write_json(out / 'E2.json', report)
    for seed, cases in ((1, 300), (7, 1000)):
        command = list(template)
        for key in ('--checkpoint-dir', '--checkpoint-context'):
            index = command.index(key); del command[index:index+2]
        for key, value in (('--src', str(args.oracle)), ('--seed', str(seed)),
                           ('--cases', str(cases)), ('--out', str(out / ('seed' + str(seed)))),
                           ('--cache', str(out / 'cache')), ('--funcs', symbol)):
            command[command.index(key) + 1] = value
        # Locate the published prelude beside the actual E3 --cpu-header, whose
        # path remains unchanged; only the required forced include is added.
        include = Path(command[command.index('--cpu-header') + 1]).parent.parent
        prelude = include / 'nimbus_prelude.h'
        index = next(i for i, value in enumerate(command) if value.startswith('--extra-cflags='))
        command[index] += ' -include ' + str(prelude)
        row = process(command, out / ('seed' + str(seed) + '.log'), cwd=args.gate_module_root)
        result = json.loads((out / ('seed' + str(seed)) / 'summary.json').read_text())
        errors = assess_summary(result, [symbol], seed=seed, cases=cases, exit_status=row['exit'])
        if errors:
            raise ValueError('E2 report incomplete: ' + '; '.join(errors))
        row.update(seed=seed, cases=cases, summary_sha256=sha(
            (out / ('seed' + str(seed)) / 'summary.json').read_bytes()))
        report['runs'].append(row)
    if source_hashes != {name: sha(file_path(catalog.root, name).read_bytes()) for name in unit['sources']}:
        raise ValueError('unit source changed during E2')
    if support_hashes != {'nimbus_hand.h': sha((ROOT / 'nimbus_hand.h').read_bytes())}:
        raise ValueError('hand support changed during E2')
    report['pass'] = True
    write_json(out / 'E2.json', report)
    return report


def generate_units(catalog, args):
    """Produce inactive, byte-bound units from the owned DOL/IR pipeline."""
    from recomp.hand.gen.gen_br import permitted_call
    if args.generator == 'gen_br':
        from recomp.hand.gen.gen_br import generate
    elif args.generator == 'gen_inv2':
        from recomp.hand.gen.gen_inv2 import generate
    elif args.generator == 'psmtx':
        from recomp.hand.gen.psmtx import generate
    elif args.generator == 'octree':
        from recomp.hand.gen.octree import generate
    elif args.generator == 'tex_filter':
        from recomp.hand.gen.tex_filter import generate
    elif args.generator == 'geometry':
        from recomp.hand.gen.geometry import generate
    elif args.generator == 'fp_unavailable':
        from recomp.hand.gen.fp_unavailable import generate
    else:
        raise ValueError('unsupported hand generator')
    generator_version = args.generator_version
    from recomp.passes.promote import _walk
    from recomp.ir.ops import Node
    game = config.load(args.game or catalog.data['game'])
    raw = Path(game.input('dol')).read_bytes()
    known = {row.get('bound_dol_sha256') for row in catalog.units if row.get('bound_dol_sha256')}
    if known and sha(raw) not in known:
        raise ValueError('DOL differs from the catalog-bound image')
    image = load_dol(raw)
    ranges = {row.start: row for row in read_ranges(Path(game.input('ranges')).read_text())}
    selected = catalog.selected(args.units) if args.units else [row for row in catalog.units if row.get('generator') == args.generator]
    if not selected:
        raise ValueError('no units selected for this generator')
    args.out.mkdir(parents=True, exist_ok=False)
    (args.out / 'units').mkdir(); (args.out / 'drivers').mkdir()
    (args.out / 'nimbus_hand.h').write_bytes((ROOT / 'nimbus_hand.h').read_bytes())
    (args.out / 'drivers/gen_br_e3.c').write_bytes((ROOT / 'drivers/gen_br_e3.c').read_bytes())
    effects = runtime_table()
    rows, failures = [], []
    for original in selected:
        if original.get('generator') != args.generator:
            raise ValueError('selected unit belongs to a different generator')
        at = address(original['address']); function_range = ranges[at]
        guest = image.read(at, function_range.end - at)
        function = build(image, function_range, game.options(function_range.symbol).budget)
        identity = sha(json.dumps({'generator': args.generator, 'version': generator_version,
                                  'guest': sha(guest), 'budget': function.budget,
                                  'effects': effects.sha256}, sort_keys=True).encode())
        try:
            source, mapping = generate(function, identity, effects, version=generator_version)
        except ValueError as error:
            failures.append({'address': original['address'], 'reason': str(error)})
            continue
        name = 'units/' + function_range.symbol + '_' + args.generator + '.c'
        (args.out / name).write_text(source)
        (args.out / ('units/' + function_range.symbol + '.lines.json')).write_text(json.dumps(mapping) + '\n')
        writes = {'pc', 'downcount', 'RAM', 'reserve_valid', 'host_fp_environment'}
        for instruction in function.instructions:
            for node in _walk(instruction.nodes):
                if isinstance(node, Node) and node.op in ('write', 'array_write'):
                    writes.add(node.args[0])
                elif isinstance(node, Node) and node.op == 'call' and permitted_call(node.args[0], effects):
                    writes.update(effects.lookup(node.args[0]).writes)
        row = dict(original)
        row.update(name=function_range.name or original['name'], status='candidate', kind='generated',
                   generator_version=generator_version, sources=[name], end='0x%08X' % function_range.end,
                   bound_dol_sha256=sha(raw), expected_guest_words=[guest[i:i+4].hex().upper() for i in range(0, len(guest), 4)],
                   preconditions='nimbus_hand_tx_begin: exact entry, main RAM, FP available, no exception/journal/counter; dynamic aligned main-RAM spans, bounded store log, no unmodeled call',
                   state_written=sorted(writes),
                   cycle_rule='Owned IR charges and budget; C4 at accepted exits; rejected attempt leaves original downcount untouched before base',
                   exactness='Owned typed IR on a temporary CPU; ordered buffered stores with alias forwarding; runtime accessors; pristine CPU/RAM/GP and restored host FP environment on refusal',
                   tests={'driver': 'drivers/gen_br_e3.c', 'audit_kind': 'transaction',
                          'audit_define': 'NIMBUS_HAND_GENERATOR_AUDIT', 'minimum_accepted_cases': 2,
                          'require_callbacks': False},
                   gates={'E3': 'pending', 'E2': 'pending', 'C9': 'pending'}, gain=None,
                   provenance={'generator': args.generator, 'version': generator_version,
                               'IR_source': 'own DOL decoder/lifter; no generated C parsing',
                               'unit_sha256': sha(source.encode())})
        if args.generator == 'gen_inv2':
            row['tests']['accepted_modes'] = ['fast']
            row['implementation'] = {'scalar_value_fma': True, 'simd': False,
                                     'F5': 'No explicit SIMD variant; scalar reference only'}
            row['preconditions'] += '; play mode, FPSCR NI+nearest, host nearest; value FMA rejects ties/range edges'
        if args.generator == 'psmtx':
            row['tests']['requires_psq'] = True
            row['preconditions'] += '; HID2 PSE+LSQE and GQR0 float mode; scalar status calls retained'
        if args.generator == 'octree':
            row['tests']['octree_vectors'] = True
        if args.generator == 'tex_filter':
            from recomp.hand.gen.tex_filter import ENTRIES
            row['entries'] = ['0x%08X' % at for at in ENTRIES]
            row['tests']['tex_filter_vectors'] = True
            row['preconditions'] = row['preconditions'].replace('exact entry', 'existing resume 0x8024F648')
        if args.generator == 'geometry':
            row['tests']['geometry_vectors'] = True
            row['implementation'] = {'scalar_reference': True, 'simd': False,
                                     'F5': 'No explicit SIMD variant; scalar reference only'}
        if args.generator == 'fp_unavailable':
            from recomp.hand.gen.fp_unavailable import selected_rows
            row['entries'] = ['0x%08X' % r.instruction.address for r in selected_rows(function)]
            row['tests']['unavailable_vectors'] = True
            row['preconditions'] = 'Listed immediate FP-check entries only; MSR FP clear, no exception/journal/counter'
            row['exactness'] = 'Owned IR prefix, same PC/block charge and real runtime FP-unavailable exception; all other cases run base'
            row['state_written'] = ['pc', 'downcount', 'msr', 'srr0', 'srr1', 'exception']
        rows.append(row)
    write_json(args.out / 'registry.yaml', {'schema': 1, 'game': catalog.data['game'], 'units': rows})
    write_json(args.out / 'GENERATION.json', {'schema': 1, 'generator': args.generator,
                                            'prepared': len(rows), 'qualified': False,
                                            'active': 0, 'failures': failures, 'dol_sha256': sha(raw)})
    print(json.dumps({'prepared': len(rows), 'active': 0, 'failures': failures, 'out': str(args.out)}))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--registry', default=str(ROOT / 'registry.yaml'))
    commands = parser.add_subparsers(dest='command', required=True)
    commands.add_parser('list')
    export = commands.add_parser('export')
    export.add_argument('--base'); export.add_argument('--out', required=True, type=Path)
    export.add_argument('--validation-overlay', action='store_true')
    selection = commands.add_parser('select')
    selection.add_argument('units', nargs='+'); selection.add_argument('--out', required=True, type=Path)
    generation = commands.add_parser('generate')
    generation.add_argument('generator', choices=('gen_br', 'gen_inv2', 'psmtx', 'octree', 'tex_filter', 'geometry', 'fp_unavailable'))
    generation.add_argument('--generator-version', type=int, choices=(1, 2), default=1)
    generation.add_argument('units', nargs='*'); generation.add_argument('--game')
    generation.add_argument('--out', required=True, type=Path)
    e2 = commands.add_parser('e2')
    e2.add_argument('units', nargs='+'); e2.add_argument('--out', required=True, type=Path)
    e2.add_argument('--e3-root', required=True, type=Path)
    e2.add_argument('--oracle', required=True, type=Path)
    e2.add_argument('--gate-module-root')
    for name in ('test', 'revalidate'):
        sub = commands.add_parser(name)
        sub.add_argument('units', nargs='*')
        sub.add_argument('--out', required=True, type=Path)
        sub.add_argument('--game'); sub.add_argument('--cpu-object', required=True)
        sub.add_argument('--compiler', default='clang-20'); sub.add_argument('--jobs', type=int, default=1)
        sub.add_argument('--gate-module-root')
        sub.add_argument('--candidate-pass', action='append', default=[], choices=passes.CANDIDATE_NAMES)
    args = parser.parse_args(argv)
    catalog = Catalog(args.registry)
    if args.command == 'generate':
        generate_units(catalog, args)
        return
    if args.command == 'export':
        from recomp.hand_export import export_catalog
        result = export_catalog(catalog, args.base, validation_overlay=args.validation_overlay)
        with args.out.open('x') as stream:
            json.dump(result, stream, indent=2, sort_keys=True); stream.write('\n')
        print(json.dumps({'out': str(args.out), 'hand_attachments': len(result.get('hand_attachments', [])),
                          'qualified': False}))
        return
    if args.command == 'list':
        print(json.dumps([{'address': row['address'], 'name': row['name'], 'status': row['status'],
                           'generator': row.get('generator'), 'gates': row['gates']} for row in catalog.units], indent=2))
        return
    if args.command == 'select':
        keys = []
        for value in args.units:
            keys.extend(Path(value[1:]).read_text().split() if value.startswith('@') else [value])
        write_json(args.out, {**catalog.data, 'source_root': str(catalog.root),
                             'evidence_root': str(catalog.data.get('evidence_root', catalog.path.parent)),
                             'units': catalog.selected(keys)})
        return
    if args.command == 'e2':
        for unit in catalog.selected(args.units):
            result = test_e2(catalog, unit, args, args.out / ('func_%08X' % address(unit['address'])))
            print(json.dumps({'symbol': result['symbol'], 'E2': result['pass'], 'qualified': False}), flush=True)
        return
    passes.validate_candidates(args.candidate_pass)
    rows = catalog.selected(args.units) if args.units else [row for row in catalog.units if row['status'] == 'active']
    if not rows:
        raise ValueError('no selected implemented hand units; nothing was validated')
    for unit in rows:
        result = test_unit(catalog, unit, args, args.out / ('func_%08X' % address(unit['address'])))
        print(json.dumps({'symbol': result['symbol'], 'E3': result['pass'], 'qualified': False}), flush=True)


if __name__ == '__main__':
    main()
