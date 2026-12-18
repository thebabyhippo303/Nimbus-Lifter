# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Validate and aggregate the preserved raw-004 E1 seed summaries.

Each seed is checked independently. An E1 evidence receipt listing one seed is
never promoted into evidence for another seed; a missing per-seed receipt is
identified as such even when that seed's original summary passes validation.
"""

import argparse
import hashlib
import json
from pathlib import Path
import re
import sys


EXPECTED_SEEDS=(101,202)
EXPECTED_CASES=2000
EXPECTED_MODES='both'
_SYMBOL=re.compile(r'func_[0-9A-F]{8}\Z')
_SHA256=re.compile(r'[0-9a-f]{64}\Z')


def _read_json(path):
    raw=path.read_bytes()
    return raw,json.loads(raw)


def _sha(data):
    return hashlib.sha256(data).hexdigest()


def _symbol_digest(names):
    return _sha((''.join(name+'\n' for name in sorted(names))).encode('ascii'))


def _validate_summary(summary, seed, expected_names):
    errors=[]
    if not isinstance(summary,dict):
        return ['summary must be an object']
    config=summary.get('config')
    if not isinstance(config,dict):
        return ['summary config is missing or invalid']
    required={'seed':seed,'cases':EXPECTED_CASES,'modes':EXPECTED_MODES,
              'real_callees':True,'callee_abi':False,'no_fp_enables':False,
              'poison_dst_locals':True,'reentry':2,'selfcheck':False,'strict_mmio':False}
    for key,want in required.items():
        if config.get(key)!=want:
            errors.append(f'summary config {key} does not match the required E1 run')
    rows=summary.get('functions')
    if not isinstance(rows,dict):
        return errors+['summary functions must be an object']
    observed=set(rows)
    if observed!=expected_names:
        errors.append(f'summary function coverage differs: missing={len(expected_names-observed)} extra={len(observed-expected_names)}')
    invalid=[]
    for name,row in rows.items():
        if (not _SYMBOL.fullmatch(name) or not isinstance(row,dict) or
                row.get('func')!=name or row.get('status')!='pass' or
                row.get('failed')!=0 or row.get('cases')!=EXPECTED_CASES):
            invalid.append(name)
    if invalid:
        errors.append(f'{len(invalid)} function result rows are incomplete or failing')
    if summary.get('totals')!={'pass':len(expected_names)}:
        errors.append('summary totals do not pass the full expected function set')
    if summary.get('fail_kinds')!={}:
        errors.append('summary reports failure kinds')
    return errors


def _validate_evidence(evidence, seed, expected_names, options_hash):
    errors=[]
    if not isinstance(evidence,dict):
        return ['evidence must be a JSON object']
    if evidence.get('schema')!=1 or evidence.get('gate')!='E1' or evidence.get('pass') is not True:
        errors.append('evidence is not a passing E1 receipt')
    if evidence.get('seeds')!=[seed]:
        errors.append(f'evidence must cover exactly seed {seed}')
    if evidence.get('cases_per_seed_per_function')!=EXPECTED_CASES:
        errors.append('evidence case count does not match the required gate')
    if evidence.get('modes')!=EXPECTED_MODES or evidence.get('real_callees') is not True:
        errors.append('evidence modes or real-callee setting do not match')
    if evidence.get('dispatcher_model') is not True or evidence.get('fastmem_adapter') is not True:
        errors.append('evidence is missing required dispatcher or fastmem gate settings')
    if evidence.get('full_tree') is not True:
        errors.append('evidence is not marked as full-tree coverage')
    names=evidence.get('functions')
    if not isinstance(names,list) or len(names)!=len(expected_names) or set(names)!=expected_names:
        errors.append('evidence function list does not match the expected full set')
    if evidence.get('options_hash')!=options_hash:
        errors.append('evidence options_hash does not match BUILD.json')
    for key in ('manifest_sha256','runtime_header_sha256','cpu_object_sha256'):
        value=evidence.get(key)
        if not isinstance(value,str) or not _SHA256.fullmatch(value):
            errors.append(f'evidence {key} is missing or invalid')
    coverage=evidence.get('coverage')
    if not isinstance(coverage,list) or len(coverage)!=1:
        errors.append('evidence coverage must contain one per-seed receipt')
    elif coverage[0]!={'seed':seed,'pass':True,'errors':[],'expected':len(expected_names),
                       'observed':len(expected_names)}:
        errors.append(f'evidence coverage does not independently pass seed {seed}')
    if evidence.get('totals')!=[{'pass':len(expected_names)}]:
        errors.append('evidence totals do not cover the expected functions')
    return errors


def aggregate(evidence_dir):
    root=Path(evidence_dir).expanduser().resolve()
    errors=[]
    files={}
    parsed={}
    for name in ('BUILD.json','seed101-summary.json','seed202-summary.json','seed101-evidence.json','seed202-evidence.json'):
        path=root/name
        if not path.is_file():
            files[name]={'path':str(path),'present':False,'sha256':None}
            continue
        try:
            raw,data=_read_json(path)
            files[name]={'path':str(path),'present':True,'sha256':_sha(raw)}
            parsed[name]=data
        except (OSError,json.JSONDecodeError) as exc:
            files[name]={'path':str(path),'present':True,'sha256':None}
            errors.append(f'{name} cannot be read as JSON: {exc}')

    build=parsed.get('BUILD.json')
    expected_names=set()
    options_hash=None
    if not isinstance(build,dict):
        errors.append('BUILD.json is required to define the expected function roster')
    else:
        roster=build.get('generated_function_overrides')
        options_hash=build.get('options_hash')
        if (not isinstance(roster,list) or not roster or
                not all(isinstance(name,str) and _SYMBOL.fullmatch(name) for name in roster) or
                len(set(roster))!=len(roster)):
            errors.append('BUILD.json generated_function_overrides is missing, invalid, or duplicated')
        else:
            expected_names=set(roster)
            if len(expected_names)!=9969:
                errors.append(f'BUILD.json function roster has {len(expected_names)} entries, expected 9969')
        if not isinstance(options_hash,str) or not _SHA256.fullmatch(options_hash):
            errors.append('BUILD.json options_hash is missing or invalid')

    seed_records=[]
    for seed in EXPECTED_SEEDS:
        summary_name=f'seed{seed}-summary.json'
        summary=parsed.get(summary_name)
        if summary is None:
            row_errors=[f'{summary_name} is required']
        else:
            row_errors=_validate_summary(summary,seed,expected_names)
        evidence_name=f'seed{seed}-evidence.json'
        evidence=parsed.get(evidence_name)
        evidence_errors=[]
        if evidence is not None:
            evidence_errors=_validate_evidence(evidence,seed,expected_names,options_hash)
        elif seed==202:
            evidence_errors=[f'{evidence_name} is required for the preserved seed-202 E1 receipt']
        # Seed 101 has a complete original per-seed summary, but no separate
        # E1 evidence.json was preserved in this directory.
        if seed==101 and evidence is None and summary is not None:
            evidence_basis='validated_original_summary_only'
        elif evidence is not None:
            evidence_basis='validated_single_seed_E1_evidence'
        else:
            evidence_basis='missing'
        row_errors.extend(evidence_errors)
        errors.extend(f'seed {seed}: {error}' for error in row_errors)
        seed_records.append({
            'seed':seed,
            'pass':not row_errors,
            'summary_file':files.get(summary_name),
            'evidence_file':files.get(evidence_name),
            'evidence_basis':evidence_basis,
            'summary_totals':summary.get('totals') if isinstance(summary,dict) else None,
            'summary_config':({key:summary['config'].get(key) for key in
                               ('seed','cases','modes','real_callees','callee_abi','no_fp_enables')}
                              if isinstance(summary,dict) and isinstance(summary.get('config'),dict) else None),
            'errors':row_errors,
        })

    if set(EXPECTED_SEEDS)!={row['seed'] for row in seed_records}:
        errors.append('aggregate is missing one or more required seeds')
    return {
        'schema':1,
        'gate':'E1 raw-004 per-seed aggregate',
        'pass':not errors,
        'claim_scope':'Per-seed E1 function differential coverage only; this does not qualify the BUILD module or a game replay.',
        'expected_seeds':list(EXPECTED_SEEDS),
        'expected_cases_per_function_per_seed':EXPECTED_CASES,
        'expected_modes':EXPECTED_MODES,
        'expected_function_count':len(expected_names) if expected_names else 9969,
        'expected_functions_sha256':_symbol_digest(expected_names) if expected_names else None,
        'build_options_hash':options_hash,
        'source_files':files,
        'seed_receipts':seed_records,
        'errors':errors,
    }


def main(argv=None):
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--evidence-dir',required=True,help='directory with raw-004 BUILD and per-seed JSON files')
    parser.add_argument('--out',required=True,help='aggregate report JSON output path')
    args=parser.parse_args(argv)
    report=aggregate(args.evidence_dir)
    output=Path(args.out).expanduser().resolve()
    source_root=Path(args.evidence_dir).expanduser().resolve()
    if output.is_relative_to(source_root):
        # Keep the preserved source evidence directory immutable.
        print('aggregate_e1: --out must be outside the source evidence directory',file=sys.stderr)
        return 2
    output.parent.mkdir(parents=True,exist_ok=True)
    output.write_text(json.dumps(report,indent=2,sort_keys=True)+'\n',encoding='utf-8')
    print(json.dumps({'pass':report['pass'],'out':str(output),'seeds':[row['seed'] for row in report['seed_receipts']]},sort_keys=True))
    return 0 if report['pass'] else 1


if __name__=='__main__':
    sys.exit(main())
