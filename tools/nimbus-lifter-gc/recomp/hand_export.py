# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""H6: export section-G units into the existing single replacement registry.

No status flag grants activation. Production exports require source-bound
E3/E2/C9 receipts. Explicit validation overlays retain E2/C9 pending and never
replace primary provider rows or legacy indices.
"""
import argparse
import copy
import hashlib
import json
from pathlib import Path

from . import VERSION, replacements
from .hand.catalog import Catalog, address, file_path


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def _absolute(base, name):
    path = Path(name)
    return str((base / path).resolve())


def document(registry, base):
    """Preserve the primary ordering/policy while making relocation explicit."""
    result = {'schema': 1, **registry.manifest()}
    result.pop('hand_validation', None)
    for row in (*result['replacements'], *result.get('hand_attachments', [])):
        qualification = row.pop('qualification', None)
        if qualification:
            row.update(qualification)
        row['sources'] = [_absolute(base, name) for name in row['sources']]
        if row['kind'] == 'hand':
            row.setdefault('evidence_base', str(base.resolve()))
            row['support_sha256'] = {_absolute(base, name): value
                                     for name, value in row.get('support_sha256', {}).items()}
    for row in result['external_sources']:
        row['path'] = _absolute(base, row['path'])
    for row in result.get('external_libraries', []):
        for field in ('path', 'license_file'):
            row[field] = _absolute(base, row[field])
    return result


def export_catalog(catalog, base_path=None, *, validation_overlay=False):
    base_path = Path(base_path) if base_path else Path(__file__).with_name('replacements.yaml')
    base = replacements.load(base_path, VERSION, validation_overlay=validation_overlay)
    base.verify_external_sources(base_path.parent)
    if base.context.get('native_provider_support') and not validation_overlay:
        raise ValueError('native-provider activation remains blocked on E5 and continuation authority; use a validation overlay')
    result = document(base, base_path.parent)
    external = {row['path']: row for row in result['external_sources']}
    primary = {row['address']: row for row in result['replacements']}
    attached = {row['address'] for row in result.get('hand_attachments', [])}
    for unit in catalog.units:
        if unit['status'] != 'active' and not (validation_overlay and unit['status'] == 'candidate'):
            continue
        at = address(unit['address'])
        if at in attached or at in primary and primary[at]['kind'] == 'hand':
            raise ValueError('hand address is already registered: %08X' % at)
        if unit['kind'] == 'kernel':
            raise ValueError('kernel units require block-hook lowering before export')
        row = copy.deepcopy(unit)
        if any(field not in unit for field in ('base_body_sha256', 'applied_passes', 'budget')):
            raise ValueError('hand catalog requires current emitted-base/policy binding')
        sources = [str(file_path(catalog.root, name)) for name in unit['sources']]
        guest = ''.join(unit.get('expected_guest_words', [])) or unit.get('guest_bytes', '')
        row.update(address=at, kind='hand', wrapper='func_%08X' % at,
                   default_enabled=True, has_calls=bool(unit.get('has_calls', False)),
                   sources=sources, guest_bytes=guest,
                   guest_sha256=hashlib.sha256(bytes.fromhex(guest)).hexdigest(),
                   evidence_base=str(catalog.root.resolve()))
        support = unit.get('support_sha256')
        if not isinstance(support, dict) or 'nimbus_hand.h' not in support:
            raise ValueError('hand catalog needs source-bound nimbus_hand.h support hashes')
        row['support_sha256'] = {str(file_path(catalog.root, name)): value for name, value in support.items()}
        for name, source in zip(unit['sources'], sources):
            record = {'path': source, 'sha256': digest(source), 'role': 'hand', 'ownership': 'owner'}
            if source in external and external[source] != record:
                raise ValueError('conflicting hand source metadata: ' + name)
            external[source] = record
        for name, expected in support.items():
            path = str(file_path(catalog.root, name))
            if digest(path) != expected:
                raise ValueError('hand support changed after its gate: ' + name)
            record = {'path': path, 'sha256': expected, 'role': 'header', 'ownership': 'owner',
                      'ownership_evidence': {'basis': 'green_map',
                                             'reference': 'Emitter license map section G owned hand helpers'}}
            if path in external and external[path] != record:
                raise ValueError('conflicting support metadata: ' + name)
            external[path] = record
        for record in row.get('gate_evidence', {}).values():
            if isinstance(record, dict) and isinstance(record.get('path'), str):
                record['path'] = _absolute(Path(catalog.data.get('evidence_root', catalog.root)), record['path'])
        row['provenance'] = {**row.get('provenance', {}), 'section_g_kind': unit['kind'],
                             'catalog_sha256': digest(catalog.path)}
        if validation_overlay and unit['status'] == 'candidate':
            row['gain'] = row.get('gain') or {'status': 'pending', 'qualified': False}
            result.setdefault('hand_attachments', []).append(row)
            attached.add(at)
        elif at in primary:
            result.setdefault('hand_attachments', []).append(row)
            attached.add(at)
        else:
            result['replacements'].append(row)
            primary[at] = row
    result['external_sources'] = list(external.values())
    merged = replacements.parse(result, VERSION, validation_overlay=validation_overlay)
    merged.verify_hand_evidence(catalog.root)
    merged.verify_external_sources(catalog.root)
    # Registry construction is the only ordering authority for all consumers.
    return document(merged, catalog.root)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--catalog', default=str(Path(__file__).parent/'hand/registry.yaml'))
    parser.add_argument('--base', help='existing unified registry; canonical empty registry by default')
    parser.add_argument('--out', required=True, type=Path)
    parser.add_argument('--validation-overlay', action='store_true')
    args = parser.parse_args(argv)
    result = export_catalog(Catalog(args.catalog), args.base, validation_overlay=args.validation_overlay)
    with args.out.open('x') as stream:
        json.dump(result, stream, indent=2, sort_keys=True)
        stream.write('\n')
    print(json.dumps({'replacements': len(result['replacements']),
                      'hand_attachments': len(result.get('hand_attachments', [])),
                      'qualified': False, 'out': str(args.out)}))


if __name__ == '__main__':
    main()
