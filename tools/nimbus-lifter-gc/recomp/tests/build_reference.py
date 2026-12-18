# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Assemble a TEST_ONLY_LEGACY_ORACLE core from external raw reference functions.

Run only on the desktop, in a fresh private reference output directory. Oracle
function bodies are never parsed, transformed, or copied: Clang consumes the
external files through unity include directives. Only their paths and hashes
are recorded. All support code and the CPU runtime come from Nimbus-owned code.
The resulting module is an unqualified test oracle and must never be shipped.

Example (desktop coordinator supplies the external raw oracle and metadata):
    python3 -m recomp.tests.build_reference --oracle RAW_GENERATED/funcs \
        --ranges RANGES.tsv --batches GZEE70.batches.json --game GZEE70 \
        --out PRIVATE_REFERENCE_OUTPUT
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import re
import subprocess
import time

from recomp import VERSION
from recomp.workspace import PACKAGE_ROOT, SOURCE_ROOT
from recomp.__main__ import guest_hash
from recomp.backend import dispatch, header, module
from recomp.backend import replacements as replacement_c
from recomp.backend.include_overlay import IncludePlan, verify_depfile
from recomp.config import load as load_game
from recomp.frontend.dol import load as load_dol
from recomp.frontend.ranges import read_ranges
from recomp.replacements import Registry


MARKER = 'TEST_ONLY_LEGACY_ORACLE'

# Interface aliases only: the external oracle calls these historical names.
# All implementations remain in the independently authored Nimbus prelude.
ORACLE_INTERFACES = {
    'dolrecomp_rotl32': 'nimbus_rotl32',
    'dolrecomp_f32_from_bits': 'nimbus_f64_from_f32_bits',
    'dolrecomp_f32_to_bits': 'nimbus_f32_bits_from_f64',
    'dolrecomp_f64_from_bits': 'nimbus_f64_from_bits',
    'dolrecomp_f64_to_bits': 'nimbus_f64_bits',
    'dolrecomp_ps_from_bits': 'nimbus_ps_f64_from_f32_bits',
    'dolrecomp_ps_to_bits': 'nimbus_ps_f32_bits_from_f64',
    'dolrecomp_call_enter': 'nimbus_depth_enter',
    'dolrecomp_call_leave': 'nimbus_depth_leave',
    'dolrecomp_call_depth': 'nimbus_call_depth',
    'DOLRECOMP_C_LOOP_CYCLE_BUDGET': 'NIMBUS_LOOP_BUDGET',
    'DOLRECOMP_C_MAX_CALL_DEPTH': 'NIMBUS_MAX_CALL_DEPTH',
    'DOLRECOMP_CPU_GEKKO': 'NIMBUS_CPU_IS_GEKKO',
    'DOLRECOMP_CPU_NAME': 'NIMBUS_CPU_NAME',
}


def file_hash(path):
    """Hash compiler inputs without decoding or inspecting their source text."""
    digest = hashlib.sha256()
    with path.open('rb') as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b''):
            digest.update(chunk)
    return digest.hexdigest()


def include_path(path):
    value = str(path)
    if any(character in value for character in ('"', '\\', '\n', '\r', '\0')):
        raise ValueError('path cannot be represented in a C include directive')
    return '"' + value + '"'


def partition(path, symbols):
    data = json.loads(path.read_text())
    batches = data['batches']
    if not isinstance(batches, list) or not batches:
        raise ValueError('batch metadata must contain a nonempty partition')
    filenames = set()
    members = []
    for batch in batches:
        name = batch.get('file', '')
        if not isinstance(name, str) or not re.fullmatch(r'[A-Za-z0-9_-]+\.c', name):
            raise ValueError('invalid reference unity filename')
        if name in filenames:
            raise ValueError('duplicate reference unity filename')
        filenames.add(name)
        functions = batch.get('functions')
        if not isinstance(functions, list) or not functions or any(
                not isinstance(symbol, str) or not re.fullmatch(r'func_[0-9A-F]{8}', symbol)
                for symbol in functions):
            raise ValueError('invalid reference unity membership')
        members.extend(functions)
    if len(members) != len(set(members)) or set(members) != symbols:
        raise ValueError('reference partition must cover every range exactly once')
    return batches


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--oracle', required=True, help='external original RAW generated funcs directory')
    parser.add_argument('--ranges', required=True, help='range metadata TSV, never generated C')
    parser.add_argument('--batches', required=True, help='owned explicit unity partition JSON')
    parser.add_argument('--out', required=True, help='fresh private TEST_ONLY reference output directory')
    parser.add_argument('--game', required=True)
    parser.add_argument('--entry', type=lambda value: int(value, 0),
                        help='entry address; otherwise read the game-configured DOL')
    parser.add_argument('--jobs', type=int, default=8)
    parser.add_argument('--cc', default='clang-20')
    args = parser.parse_args(argv)
    if args.jobs < 1:
        parser.error('jobs must be positive')
    if not re.fullmatch(r'[A-Z0-9]{6}', args.game):
        parser.error('game ID must be six uppercase letters/digits')

    repository = SOURCE_ROOT
    runtime = repository / 'runtime/nimbus-cpu'
    oracle = Path(args.oracle).resolve()
    ranges_path = Path(args.ranges).resolve()
    batches_path = Path(args.batches).resolve()
    out = Path(args.out).resolve()
    if not oracle.is_dir():
        raise ValueError('oracle must be the external raw funcs directory')
    if out.is_relative_to(repository) or out.is_relative_to(oracle) or oracle.is_relative_to(out):
        raise ValueError('reference output must be separate from product sources and the oracle')
    if any((ancestor / 'manifest.json').exists() for ancestor in (out, *out.parents)):
        raise ValueError('reference output cannot be inside an emitted product tree')
    if out.exists() and (not out.is_dir() or any(out.iterdir())):
        raise ValueError('reference output must be a fresh empty directory')

    ranges = read_ranges(ranges_path.read_text())
    if not ranges:
        raise ValueError('reference ranges must be nonempty')
    symbols = {row.symbol for row in ranges}
    if args.game == 'GZEE70' and len(ranges) != 9969:
        raise ValueError('GZEE70 raw reference must preserve all 9969 functions')
    batches = partition(batches_path, symbols)
    if args.game == 'GZEE70' and len(batches) != 309:
        raise ValueError('GZEE70 raw reference must use the owned 309-batch partition')
    available = {source.stem for source in oracle.glob('func_*.c') if source.is_file()}
    if available != symbols:
        raise ValueError('external raw oracle function names differ from range coverage')
    sources = {}
    for symbol in sorted(symbols):
        path = oracle / (symbol + '.c')
        if path.is_symlink() or not path.is_file():
            raise ValueError('oracle function must be a regular external source: ' + str(path))
        include_path(path)
        sources[symbol] = path

    dol_path = None
    image = None
    if args.entry is None:
        game = load_game(args.game)
        configured_dol = game.input('dol')
        if configured_dol is None:
            raise ValueError('entry requires --entry or a game-configured DOL')
        dol_path = Path(configured_dol).resolve()
        image = load_dol(dol_path.read_bytes())
        entry = image.entry
    else:
        entry = args.entry
    if not 0 <= entry <= 0xFFFFFFFF or entry & 3 or not any(
            row.start <= entry < row.end for row in ranges):
        raise ValueError('reference entry must lie in the supplied aligned ranges')

    oracle_hashes = {str(path): file_hash(path) for path in sources.values()}
    runtime_sources = [runtime / 'src/nimbus_cpu.c']
    runtime_data = [runtime / 'src/nimbus_estimates.inc']
    owned_inputs = [Path(__file__).resolve(), PACKAGE_ROOT / 'backend/header.py',
                    PACKAGE_ROOT / 'backend/dispatch.py', PACKAGE_ROOT / 'backend/module.py',
                    PACKAGE_ROOT / 'backend/replacements.py', PACKAGE_ROOT / 'replacements.py',
                    PACKAGE_ROOT / 'backend/include_overlay.py', PACKAGE_ROOT / '__main__.py',
                    *runtime_sources, *runtime_data]
    runtime_headers = [path for path in (runtime / 'include').rglob('*') if path.is_file()]
    owned_inputs.extend(runtime_headers)
    owned_hashes = {str(path): file_hash(path) for path in owned_inputs}
    metadata_hashes = {str(path): file_hash(path) for path in (ranges_path, batches_path)}
    if dol_path is not None:
        metadata_hashes[str(dol_path)] = file_hash(dol_path)
    rows = [{'symbol': row.symbol, 'start': row.start, 'end': row.end, 'mutable': False}
            for row in ranges]
    if image is not None:
        for row in rows:
            row['guest_hash'] = guest_hash(image.read(row['start'], row['end'] - row['start']))
    identity = {'role': MARKER, 'game': args.game, 'entry': entry, 'functions': rows,
                'batches': batches, 'oracle_source_sha256': oracle_hashes,
                'owned_source_sha256': owned_hashes, 'metadata_sha256': metadata_hashes}
    options_hash = hashlib.sha256(json.dumps(identity, sort_keys=True).encode()).hexdigest()

    out.mkdir(parents=True, exist_ok=True)
    (out / 'unity').mkdir()
    (out / 'objects').mkdir()
    banner = '/* ' + MARKER + ': unqualified private test oracle; never ship. */\n'
    registry = Registry()
    oracle_declarations = replacement_c.declarations() + '\n' + '\n'.join(
        f'#define {old} {owned}' for old, owned in ORACLE_INTERFACES.items())
    (out / 'generated.h').write_text(banner + header.emit(
        ranges, entry, options_hash, registry.hand_bases(), oracle_declarations))
    (out / 'dispatch.c').write_text(banner + dispatch.emit(ranges, replacements_enabled=False))
    (out / 'replacements.c').write_text(banner + replacement_c.emit(
        registry, (row.start for row in ranges)))
    (out / 'module.c').write_text(banner + module.emit({'functions': rows, 'entry': entry}, args.game))
    for batch in batches:
        includes = ''.join('#include ' + include_path(sources[symbol]) + '\n'
                           for symbol in batch['functions'])
        (out / 'unity' / batch['file']).write_text(banner + includes)
    # Redirect either raw-oracle generated-header spelling without reading the
    # original header. Its implementation never becomes a compiler input.
    virtual_headers = (oracle / 'generated.h', oracle.parent / 'generated.h')
    overlay = {'version': 0, 'use-external-names': False, 'roots': [
        {'type': 'file', 'name': str(path), 'external-contents': str(out / 'generated.h')}
        for path in virtual_headers]}
    overlay_path = out / 'reference-includes.json'
    overlay_path.write_text(json.dumps(overlay, indent=2) + '\n')
    generated_header_hash = file_hash(out / 'generated.h')
    include_plan = IncludePlan(overlay, {
        'sources': [{'path': path, 'sha256': digest, 'ownership': 'test_only_legacy_oracle'}
                    for path, digest in oracle_hashes.items()],
        'mapped_interfaces': [{'virtual': str(path), 'target': str(out / 'generated.h'),
                               'sha256': generated_header_hash} for path in virtual_headers],
        'includes': [],
    })
    (out / 'include-audit.json').write_text(include_plan.audit_json())

    # Keep the raw build's O2/strict-FP policy and owned runtime include path.
    # Suppress diagnostic source excerpts so the private log records interfaces,
    # paths, and errors rather than reproducing oracle function bodies.
    flags = ['-std=c11', '-O2', '-g1', '-fPIC', '-Wall', '-Wextra', '-Werror',
             '-ffp-contract=off', '-fno-fast-math', '-fno-strict-aliasing',
             '-ffunction-sections', '-fdata-sections', '-I' + str(runtime / 'include'),
             '-I' + str(out), '-I' + str(PACKAGE_ROOT / 'hand'), '-DNIMBUS_NO_FASTMEM',
             '-ivfsoverlay', str(overlay_path), '-fno-caret-diagnostics']
    jobs = [(out / 'unity' / batch['file'], batch['file']) for batch in batches]
    jobs.extend([(out / 'dispatch.c', 'dispatch.c'), (out / 'module.c', 'module.c'),
                 (out / 'replacements.c', 'replacements.c'),
                 (runtime_sources[0], 'nimbus_cpu.c')])
    generated_sources = [out / 'generated.h', overlay_path, *(path for path, _ in jobs if path.is_relative_to(out))]
    generated_hashes = {str(path): file_hash(path) for path in generated_sources}
    # A compiler dependency is accepted only as an external oracle function,
    # an explicitly mapped generated-header spelling, or one of these owned
    # runtime/generated inputs. No source scanning of the oracle is needed.
    dependency_hashes = {str(path): owned_hashes[str(path)] for path in (*runtime_sources, *runtime_data, *runtime_headers)}
    dependency_hashes.update(generated_hashes)
    dependency_records = [{'path': path, 'sha256': digest} for path, digest in dependency_hashes.items()]
    report_path = out / 'BUILD.json'
    report = {'schema': 1, 'role': MARKER, 'test_only': True, 'product': False,
              'nimbus_emitted': False, 'qualified': False, 'status': 'prepared',
              'notice': 'External legacy oracle for private tests only; never ship this module.',
              'support_version': VERSION, 'oracle': str(oracle), 'out': str(out),
              'function_count': len(rows), 'batch_count': len(batches), 'entry': entry,
              'game': args.game, 'functions': rows, 'batches': batches,
              'oracle_source_sha256': oracle_hashes, 'owned_source_sha256': owned_hashes,
              'generated_support_sha256': generated_hashes,
              'metadata_sha256': metadata_hashes, 'options_hash': options_hash,
              'runtime_source': str(runtime_sources[0]),
              'runtime_header': str(runtime / 'include/cpu/cpu.h'),
              'compiler': args.cc, 'compile_flags': flags, 'fastmem': False,
              'replacements': [], 'hand_sources': [], 'native_sources': [],
              'header_overlay': overlay, 'include_audit': include_plan.audit,
              'dependencies_verified': False, 'dependencies': {},
              'guest_hashes': image is not None,
              'compiler_inputs': [str(path) for path, _ in jobs]}
    report_path.write_text(json.dumps(report, indent=2) + '\n')
    start = time.monotonic()

    def compile_one(job):
        source, name = job
        obj = out / 'objects' / (name + '.o')
        depfile = obj.with_suffix('.d')
        # Historical raw functions can retain a dispatcher label after their
        # last use disappears. This diagnostic exemption never covers owned TUs.
        oracle_flags = ['-Wno-unused-label'] if source.parent == out / 'unity' else []
        command = [args.cc, *flags, *oracle_flags, '-MMD', '-MF', str(depfile), '-c', str(source), '-o', str(obj)]
        with obj.with_suffix('.log').open('w') as log:
            subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True)
        dependencies = verify_depfile(depfile, include_plan, dependency_records)
        return obj, dependencies

    try:
        report['compiler_version'] = subprocess.check_output([args.cc, '--version'], text=True).splitlines()[0]
        report['oracle_diagnostic_flags'] = ['-Wno-unused-label']
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            objects = []
            for index, (obj, dependencies) in enumerate(pool.map(compile_one, jobs), 1):
                objects.append(obj)
                report['dependencies'][obj.name] = dependencies
                if index % 25 == 0 or index == len(jobs):
                    print(f'{MARKER}: compiled {index}/{len(jobs)}', flush=True)
        # An oracle modified while compiling cannot receive a successful receipt.
        for path, expected in {**oracle_hashes, **owned_hashes, **metadata_hashes, **generated_hashes}.items():
            if file_hash(Path(path)) != expected:
                raise ValueError('compiler input changed during reference assembly: ' + path)
        report['dependencies_verified'] = True
        result = out / (args.game + '.so')
        command = [args.cc, '-shared', '-fuse-ld=lld', '-Wl,-z,defs', '-Wl,-Bsymbolic',
                   '-Wl,--gc-sections', '-o', str(result), *map(str, objects), '-lm']
        report['link_command'] = command
        with (out / 'link.log').open('w') as log:
            subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True)
        report.update(status='built_test_oracle', module=str(result), module_sha256=file_hash(result),
                      object_sha256={str(obj): file_hash(obj) for obj in objects})
    except Exception as error:
        report.update(status='failed', error=str(error))
        raise
    finally:
        report['elapsed_seconds'] = round(time.monotonic() - start, 3)
        report_path.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({'role': MARKER, 'module': report['module'], 'qualified': False,
                      'product': False, 'sha256': report['module_sha256']}), flush=True)


if __name__ == '__main__':
    main()
