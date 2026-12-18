# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""C5/C6/C7 gate: verify emitted coverage and compare complete emission bytes.

Run remotely against two fresh emissions made with different worker counts.
The golden file records source hashes, not a claim of semantic correctness.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re

from recomp.profile import LineTable
from recomp.tree import validate_sources


def hashes(root):
    return {path.relative_to(root).as_posix(): hashlib.sha256(path.read_bytes()).hexdigest()
            for path in sorted(root.rglob('*')) if path.is_file()}


def audit(root, expected_functions=None, expected_batches=None):
    root = Path(root)
    manifest = json.loads((root / 'manifest.json').read_text())
    rows = manifest['functions']
    symbols = [row['symbol'] for row in rows]
    if len(set(symbols)) != len(symbols) or len(rows) != manifest['function_count']:
        raise ValueError('invalid function roster')
    if expected_functions is not None and len(rows) != expected_functions:
        raise ValueError('function count differs from requested coverage')
    batches = manifest['batches']
    partition = [symbol for batch in batches for symbol in batch['functions']]
    if len(partition) != len(symbols) or set(partition) != set(symbols):
        raise ValueError('batch partition does not cover every function exactly once')
    if expected_batches is not None and len(batches) != expected_batches:
        raise ValueError('batch count differs from requested partition')
    if manifest['ir_backend'] != 'clang':
        raise ValueError('only the owned C emission is accepted')
    validate_sources(root, manifest)
    table = LineTable.load(root)
    instructions = spans = 0
    marker = re.compile(r'/\* @nimbus pc=([0-9A-F]{8}) word=[0-9A-F]{8} op=\S+ \*/')
    for row in rows:
        relative = 'funcs/' + row['symbol'] + '.c'
        seen = []
        for number, line in enumerate((root / relative).read_text().splitlines(), 1):
            match = marker.search(line)
            if not match:
                continue
            address = int(match[1], 16)
            attribution = table.lookup(relative, number)
            if attribution is None or attribution.get('address') != match[1]:
                raise ValueError('instruction marker has no matching source attribution: ' + relative)
            if attribution.get('function') != row['symbol']:
                raise ValueError('instruction attribution refers to another function')
            seen.append(address)
        if seen != list(range(row['start'], row['end'], 4)):
            raise ValueError('guest instruction marker coverage differs: ' + relative)
        instructions += len(seen)
    for _, records in table.iter_files():
        spans += len(records)
    return {'functions': len(rows), 'batches': len(batches), 'instructions': instructions,
            'line_spans': spans, 'emitter_version': manifest['version'],
            'options_hash': manifest['options_hash'],
            'compiler_sha256': manifest['options']['compiler_sha256'],
            'function_hashes': {row['symbol']: row['sha256'] for row in rows}}


def compare(first, second, expected_functions=None, expected_batches=None):
    left = audit(first, expected_functions, expected_batches)
    right = audit(second, expected_functions, expected_batches)
    if left != right:
        raise ValueError('emission identities or source attribution differ')
    a, b = hashes(Path(first)), hashes(Path(second))
    different = [name for name in sorted(a.keys() | b.keys()) if a.get(name) != b.get(name)]
    return {'schema': 1, 'gate': 'C5_C6_C7', 'pass': not different,
            'semantics_qualified': False, 'first': str(Path(first).resolve()),
            'second': str(Path(second).resolve()), 'file_count': len(a),
            'different_files': different, 'coverage': left, 'golden_files': a}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--first', required=True, type=Path)
    parser.add_argument('--second', required=True, type=Path)
    parser.add_argument('--out', required=True, type=Path)
    parser.add_argument('--expected-functions', type=int, default=9969)
    parser.add_argument('--expected-batches', type=int, default=309)
    args = parser.parse_args()
    report = compare(args.first, args.second, args.expected_functions, args.expected_batches)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    with args.out.open('x') as stream:
        json.dump(report, stream, indent=2, sort_keys=True)
        stream.write('\n')
    print(json.dumps({key: value for key, value in report.items() if key not in ('golden_files', 'coverage')}))
    raise SystemExit(not report['pass'])


if __name__ == '__main__':
    main()
