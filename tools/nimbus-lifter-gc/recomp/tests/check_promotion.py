# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Inspect remaining promote opportunities through Nimbus IR, without a DOL.

Only our complete @nimbus instruction annotations are consumed. Rebuilding the
recorded policy must reproduce every function body before it is recognized.
This is module-IR inspection evidence, separate from the old regex scan and
from E1 exactness, game, performance, or pass-qualification evidence.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import sys

from recomp import VERSION
from recomp.__main__ import guest_hash
from recomp.backend.cprint import emit
from recomp.frontend.decode import decode
from recomp.frontend.dol import Image, Section
from recomp.frontend.ranges import FunctionRange, validate
from recomp.ir.build import build
from recomp.ir.effects import runtime_table
from recomp.ir.ops import Expr
from recomp.ir.verify import verify
from recomp.passes import apply_candidate, CANDIDATE_NAMES, validate_candidates
from recomp.passes.promote import _gpr_reference, _walk
from recomp.tests.compare_raw import _IDENTITY, _load_tree


ROLE = 'NIMBUS_MODULE_IR_PROMOTION_INSPECTION'
ANNOTATION = re.compile(rb'^[ \t]*/\* @nimbus pc=([0-9A-F]{8}) word=([0-9A-F]{8}) '
                        rb'op=([A-Za-z0-9_.]+) \*/[ \t]*$', re.M)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def body_bytes(text):
    """Ignore exactly the first-line identity comment used by compare_raw."""
    data = text.encode() if isinstance(text, str) else text
    identity = _IDENTITY.match(data)
    if identity is None:
        raise ValueError('missing known first-line Nimbus identity comment')
    return data[identity.end():]


def reconstruct(row, budget):
    """Lift guest words recorded by our printer; never parse C statements."""
    start, end = row['start'], row['end']
    validate((FunctionRange(start, end),))
    annotations = list(ANNOTATION.finditer(row['_body']))
    addresses = [int(match[1], 16) for match in annotations]
    if addresses != list(range(start, end, 4)):
        raise ValueError('instruction annotations must cover every range word exactly once in order')
    if row['_body'].count(b'@nimbus') != len(annotations):
        raise ValueError('malformed or extra Nimbus instruction annotation')
    words = []
    for match in annotations:
        address, word = int(match[1], 16), int(match[2], 16)
        if decode(word, address).name != match[3].decode('ascii'):
            raise ValueError('instruction annotation opcode differs from its word')
        words.append(word)
    data = struct.pack('>' + str(len(words)) + 'I', *words)
    if 'guest_hash' in row and row['guest_hash'] != guest_hash(data):
        raise ValueError('annotation guest-byte hash differs from the manifest')
    image = Image((Section(0, start, data, True),), start)
    return build(image, FunctionRange(start, end, row.get('name', ''), row.get('kind', 'map')), budget)


def candidate_choice(raw, effects, *, mutable=False, candidate='promote'):
    """Replay one explicitly recorded candidate and expose selective decisions."""
    if candidate not in CANDIDATE_NAMES: raise ValueError('unsupported candidate policy')
    if mutable: return raw, 'decline_mutable_policy', None
    ledger = None
    if candidate == 'promote-selective':
        from recomp.passes.promote_selective import select
        promoted, ledger = select(raw, effects)
    else:
        promoted = apply_candidate(candidate, raw, effects)
    if promoted.promoted_slots: return promoted, candidate, ledger
    for row in raw.instructions:
        if any(isinstance(item, Expr) and item.op == 'address' and
               _gpr_reference(item.args[0]) for item in _walk(row.nodes)):
            return promoted, 'decline_escaped_gpr_address', ledger
    reason = ('decline_no_profitable_gpr_subset' if ledger and ledger['all_promoted_slots'] else
              'decline_no_static_gpr_state')
    return promoted, reason, ledger


def promotion_choice(raw, effects, *, mutable=False):
    """Preserve the original promote-only inspector interface."""
    promoted, reason, _ = candidate_choice(raw, effects, mutable=mutable)
    return promoted, reason


def candidate_pipeline(raw, effects, candidates, *, mutable=False):
    """Replay the exact ordered candidate pipeline recorded by the emitter."""
    validate_candidates(candidates)
    if mutable:
        return raw, ['decline_mutable_policy'], None
    current=raw;decisions=[];ledger=None
    for candidate in candidates:
        if candidate=='promote-selective':
            from recomp.passes.promote_selective import select
            current,ledger=select(current,effects)
        else:
            current=apply_candidate(candidate,current,effects)
        decisions.append(candidate)
    return current,decisions,ledger


def policies(manifest, loaded):
    """Accept raw or an explicitly recorded, ordered candidate pipeline."""
    options = manifest.get('options')
    if not isinstance(options, dict):
        raise ValueError('manifest options must be an object')
    option_hash = sha(json.dumps(options, sort_keys=True, separators=(',', ':')).encode())
    if manifest.get('options_hash') != option_hash:
        raise ValueError('manifest options_hash differs from its recorded options')
    if manifest.get('schema') != 1 or manifest.get('ir_backend') != 'clang':
        raise ValueError('inspection requires a Nimbus schema-1 emitted-C manifest')
    if manifest.get('version') != VERSION or options.get('version') != VERSION:
        raise ValueError('recorded emitter version differs from this inspector')
    candidates = options.get('candidate_passes', [])
    if not isinstance(candidates,list) or any(candidate not in CANDIDATE_NAMES for candidate in candidates):
        raise ValueError('unsupported recorded candidate passes')
    validate_candidates(candidates)
    validation = manifest.get('validation', {})
    if not isinstance(validation, dict) or validation.get('passes', []) != []:
        raise ValueError('unsupported recorded qualified passes')
    if validation.get('candidate_passes', []) != candidates:
        raise ValueError('validation candidate policy differs from recorded options')
    if validation.get('hand_units', []) != []:
        raise ValueError('hand attachments are unsupported by module-IR inspection')
    for container in (manifest, options):
        replacements = container.get('replacements', [])
        if not isinstance(replacements, list) or any(
                not isinstance(row, dict) or row.get('kind') == 'hand' for row in replacements):
            raise ValueError('hand or malformed replacement attachments are unsupported')
    result = options.get('functions')
    if not isinstance(result, dict) or set(result) != set(loaded['functions']):
        raise ValueError('recorded function policies must cover every manifest function exactly')
    for symbol, policy in result.items():
        if not isinstance(policy, dict) or set(policy) - {'budget', 'passes', 'mutable', 'hand', 'candidate_passes'}:
            raise ValueError('unsupported recorded function policy: ' + symbol)
        budget = policy.get('budget')
        if type(budget) is not int or budget <= 0:
            raise ValueError('invalid recorded function budget: ' + symbol)
        if policy.get('passes') != []:
            raise ValueError('unsupported recorded function passes: ' + symbol)
        mutable = policy.get('mutable')
        if type(mutable) is not bool or loaded['functions'][symbol].get('mutable', False) != mutable:
            raise ValueError('inconsistent recorded mutable policy: ' + symbol)
        if policy.get('hand') is not None or loaded['functions'][symbol].get('hand') is not None:
            raise ValueError('hand attachments are unsupported: ' + symbol)
        expected_candidates = [] if mutable else candidates
        if policy.get('candidate_passes', []) != expected_candidates:
            raise ValueError('function candidate policy differs from tree policy: ' + symbol)
        identity = loaded['functions'][symbol].get('_identity')
        if identity != {'version': VERSION, 'options_hash': option_hash}:
            raise ValueError('function identity differs from the manifest: ' + symbol)
    return result


def check_tree(root):
    report = {'schema': 1, 'role': ROLE, 'scope': 'Nimbus module IR and function C bodies',
              'claim_limit': 'Separate from old-regex coverage; does not establish E1, game correctness, performance, or P1 qualification.',
              'qualified': False, 'tree': str(Path(root).resolve()), 'function_count': 0,
              'recognized': 0, 'raw_opportunity_functions': 0, 'remaining_changes': 0,
              'changed_functions': [], 'functions': {}, 'validation_errors': [], 'pass': False}
    try:
        loaded = _load_tree(root)
        report.update(manifest_sha256=loaded['manifest_sha256'], options_hash=loaded['options_hash'],
                      function_count=loaded['function_count'])
        if loaded['errors']:
            raise ValueError('; '.join(loaded['errors']))
        manifest_bytes = (Path(loaded['root']) / 'manifest.json').read_bytes()
        if sha(manifest_bytes) != loaded['manifest_sha256']:
            raise ValueError('manifest changed during inspection')
        manifest = json.loads(manifest_bytes)
        policy_by_function = policies(manifest, loaded)
        effects = runtime_table()
        candidates=list(manifest['options'].get('candidate_passes', ()))
        report['inspection_candidates'] = candidates
        for symbol, row in sorted(loaded['functions'].items()):
            try:
                policy = policy_by_function[symbol]
                raw = reconstruct(row, policy['budget'])
                verify(raw, effects)
                if candidates:
                    target,decision,ledger=candidate_pipeline(raw,effects,candidates,mutable=policy['mutable'])
                else:
                    target,reason,ledger=candidate_choice(raw,effects,mutable=policy['mutable'])
                    decision=[reason]
                enabled=policy.get('candidate_passes',[])==candidates and bool(candidates)
                current = target if enabled else raw
                reproduced = body_bytes(emit(current, loaded['options_hash'])[0])
                if reproduced != row['_body']:
                    raise ValueError('replayed recorded policy does not reproduce current C body bytes')
                raw_body = body_bytes(emit(raw, loaded['options_hash'])[0])
                target_body = body_bytes(emit(target, loaded['options_hash'])[0])
                changed = target_body != reproduced
                opportunity = target_body != raw_body
                report['recognized'] += 1
                report['raw_opportunity_functions'] += int(opportunity)
                report['remaining_changes'] += int(changed)
                if changed:
                    report['changed_functions'].append(symbol)
                report['functions'][symbol] = {
                    'recognized': True, 'instructions': len(raw.instructions), 'budget': policy['budget'],
                    'source_sha256': row['sha256'],
                    'recorded_candidate_enabled': enabled, 'decisions': decision,
                    'promoted_slots': list(target.promoted_slots),
                    'raw_body_changes_with_promote': opportunity, 'changes_remaining': changed,
                    'current_body_sha256': sha(row['_body']), 'reproduced_body_sha256': sha(reproduced),
                    'raw_body_sha256': sha(raw_body), 'with_promote_body_sha256': sha(target_body)}
                if candidates == ['promote-selective']:
                    result = report['functions'][symbol]
                    result['raw_body_changes_with_candidate'] = result.pop('raw_body_changes_with_promote')
                    result['with_candidate_body_sha256'] = result.pop('with_promote_body_sha256')
                    result['candidate_pass'] = candidates[0]
                    result['selection_ledger'] = ledger

            except (ValueError, KeyError, TypeError, UnicodeError, struct.error) as error:
                report['functions'][symbol] = {'recognized': False, 'error': str(error)}
                report['validation_errors'].append(symbol + ': ' + str(error))
    except (OSError, ValueError, KeyError, TypeError, UnicodeError) as error:
        report['validation_errors'].append(str(error))
    count = report['function_count']
    complete = type(count) is int and count > 0 and report['recognized'] == count
    report['pass'] = complete and not report['validation_errors'] and report['remaining_changes'] == 0
    report['status'] = ('invalid_or_unrecognized' if report['validation_errors'] or not complete else
                        'remaining_promote_opportunities' if report['remaining_changes'] else
                        'no_remaining_promote_changes')
    if report.get('inspection_candidates') and complete and not report['validation_errors']:
        report['status'] = ('remaining_candidate_changes' if report['remaining_changes'] else
                            'no_remaining_candidate_changes')
    if report.get('inspection_candidates') == ['promote-selective'] and complete and not report['validation_errors']:
        report['status'] = ('remaining_selective_candidate_changes' if report['remaining_changes'] else
                            'no_remaining_selective_candidate_changes')
    return report


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tree', required=True)
    parser.add_argument('--out', required=True, help='private module-IR inspection receipt')
    args = parser.parse_args(argv)
    tree, out = Path(args.tree).resolve(), Path(args.out).resolve()
    if out.is_relative_to(tree):
        parser.error('inspection receipt must be outside the candidate tree')
    report = check_tree(tree)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2, sort_keys=True) + '\n')
    print(json.dumps({key: report[key] for key in
                      ('role', 'status', 'function_count', 'recognized', 'remaining_changes', 'pass')}))
    return 0 if report['pass'] else 1


if __name__ == '__main__':
    sys.exit(main())
