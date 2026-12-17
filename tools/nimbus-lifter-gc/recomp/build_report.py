# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""H5 pre-link batch sizes and version-bound build identity."""
import hashlib
import json
from pathlib import Path
import subprocess


def object_sizes(objects, tool='size'):
    output = subprocess.check_output([tool, *map(str, objects)], text=True)
    rows = []
    for line in output.splitlines():
        fields = line.split(None, 5)
        if len(fields) != 6 or not all(value.isdecimal() for value in fields[:3]):
            continue
        rows.append({'object': Path(fields[5]).name, 'text': int(fields[0]),
                     'data': int(fields[1]), 'bss': int(fields[2])})
    expected = [Path(path).name for path in objects]
    if [row['object'] for row in rows] != expected or len(set(expected)) != len(expected):
        raise ValueError('size tool did not report every object exactly once in build order')
    return rows


def batch_sizes(manifest, sizes):
    by_name = {row['object']: row for row in sizes}
    if len(by_name) != len(sizes):
        raise ValueError('duplicate object size')
    rows = []
    for batch in manifest['batches']:
        name = batch['file'] + '.o'
        if name not in by_name:
            raise ValueError('batch object size missing: ' + name)
        rows.append({'batch': batch['file'], 'function_count': len(batch['functions']),
                     'functions': batch['functions'], **by_name[name]})
    batches = {row['object'] for row in rows}
    return {'schema': 1, 'scope': 'pre-link section sizes; not final layout or I-cache performance',
            'emitter_version': manifest['version'], 'options_hash': manifest['options_hash'],
            'batch_count': len(rows), 'function_count': sum(row['function_count'] for row in rows),
            'batches': rows, 'support_objects': [row for row in sizes if row['object'] not in batches],
            'batch_totals': {key: sum(row[key] for row in rows) for key in ('text', 'data', 'bss')}}


def build_identity(manifest, compiler, flags, target, runtime_identity, builder_sha256, dependencies=None):
    closure = json.dumps(dependencies or {}, sort_keys=True, separators=(',', ':')).encode()
    inputs = {'emitter_version': manifest['version'], 'options_hash': manifest['options_hash'],
              'emitter_source_sha256': manifest['options']['compiler_sha256'],
              'builder_sha256': builder_sha256, 'compiler': compiler,
              'flags': flags, 'target': target, 'runtime': runtime_identity,
              'dependency_sha256': hashlib.sha256(closure).hexdigest()}
    data = json.dumps(inputs, sort_keys=True, separators=(',', ':')).encode()
    return {'sha256': hashlib.sha256(data).hexdigest(), 'inputs': inputs}
