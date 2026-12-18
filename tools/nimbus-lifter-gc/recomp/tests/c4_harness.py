# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Stage the owned production harness with directive C4 log comparison.

Only downcount equality at explicitly non-observing helper entries is relaxed.
The recorded values, helper order/arguments, state and RAM hashes, and final
CPU-state comparison are retained. Original harness files are never edited.
Unknown effects fail staging; unknown event kinds/IDs retain strict comparison.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re

from recomp.ir.effects import runtime_table


def adapt_runtime(source, effects):
    names = re.search(r'static const char\* helper_names\[H_COUNT\] = \{(.*?)\};',
                      source, re.S)
    if names is None:
        raise ValueError('production helper roster missing')
    helpers = re.findall(r'"([A-Za-z_][A-Za-z_0-9]*)"', names[1])
    if not helpers or len(helpers) != len(set(helpers)):
        raise ValueError('invalid production helper roster')
    relaxed = []
    policy = []
    for index, name in enumerate(helpers):
        canonical = 'nimbus_' + name if name.startswith('ppc_') else name
        effect = effects.lookup(canonical)
        # This is the helper-entry log, before its effects. A potential FP
        # exception does not make that entry observe downcount (C4 names fres
        # explicitly). Actual exception events and final CPU state stay strict.
        ignore = not effect.observes_downcount
        relaxed.append('1' if ignore else '0')
        policy.append({'id': index, 'helper': name, 'effect_name': canonical,
                       'compare_downcount': not ignore})
    marker = 'static int ent_equal(const Ent* a, const Ent* b) {'
    comparison = 'a->dc == b->dc'
    if source.count(marker) != 1 or source.count(comparison) != 1:
        raise ValueError('production entry comparator changed; review required')
    start = source.index(marker)
    end = source.find('\n}', start)
    if end < 0 or comparison not in source[start:end]:
        raise ValueError('downcount comparison is outside the entry comparator')
    predicate = (
        '/* Directive C4: preserve logs; compare downcount at observers. */\n'
        'static int nimbus_dt_c4_nonobserver(u32 kind, u32 id) {\n'
        '    static const unsigned char flags[] = {' + ','.join(relaxed) + '};\n'
        '    return kind == K_HELPER && id < sizeof(flags) && flags[id];\n'
        '}\n\n')
    replacement = '(nimbus_dt_c4_nonobserver(a->kind, a->id) || a->dc == b->dc)'
    output = source[:start] + predicate + source[start:]
    return output.replace(comparison, replacement, 1), policy


def stage(source, destination, effects=None):
    source, destination = Path(source), Path(destination)
    effects = runtime_table() if effects is None else effects
    files = {name: (source / name).read_bytes()
             for name in ('difftest.py', 'runtime/dt_rt.c', 'runtime/dt.h')}
    adjusted, policy = adapt_runtime(files['runtime/dt_rt.c'].decode(), effects)
    destination.mkdir(parents=True, exist_ok=False)
    (destination / 'runtime').mkdir()
    for name, data in files.items():
        (destination / name).write_bytes(adjusted.encode() if name == 'runtime/dt_rt.c' else data)
    digest = lambda data: hashlib.sha256(data).hexdigest()
    report = {'schema': 1, 'rule': 'C4', 'qualified': False,
              'runtime_effects_sha256': effects.sha256,
              'source': str(source.resolve()), 'policy': policy,
              'before': {name: digest(data) for name, data in files.items()},
              'after': {name: digest((destination / name).read_bytes()) for name in files}}
    (destination / 'C4.json').write_text(json.dumps(report, indent=2, sort_keys=True) + '\n')
    return report


def validate_stage(source, destination, effects=None):
    """Require the exact C4-only derivative of the canonical owned harness."""
    source, destination = Path(source), Path(destination)
    effects = runtime_table() if effects is None else effects
    report = json.loads((destination / 'C4.json').read_text())
    original = (source / 'runtime/dt_rt.c').read_text()
    adjusted, policy = adapt_runtime(original, effects)
    if (report.get('source') != str(source.resolve()) or
            report.get('runtime_effects_sha256') != effects.sha256 or
            report.get('policy') != policy):
        raise ValueError('C4 source/effect policy changed')
    for name in ('difftest.py', 'runtime/dt_rt.c', 'runtime/dt.h'):
        before = (source / name).read_bytes()
        after = (destination / name).read_bytes()
        expected = adjusted.encode() if name == 'runtime/dt_rt.c' else before
        if (after != expected or
                report['before'][name] != hashlib.sha256(before).hexdigest() or
                report['after'][name] != hashlib.sha256(after).hexdigest()):
            raise ValueError('C4 harness contains an unapproved change: ' + name)
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', required=True, type=Path)
    parser.add_argument('--out', required=True, type=Path)
    args = parser.parse_args()
    report = stage(args.source, args.out)
    print(json.dumps({'out': str(args.out), 'helpers': len(report['policy']),
                      'nonobservers': sum(not row['compare_downcount'] for row in report['policy'])}))


if __name__ == '__main__':
    main()
