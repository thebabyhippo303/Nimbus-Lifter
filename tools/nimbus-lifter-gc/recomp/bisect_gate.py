# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""H7: minimize a failing per-function selection using the hgate replay checker.

A recipe contains argv arrays under ``prepare`` and ``gates``. Each gate has
``command`` and ``receipt`` (a game_gate.py receipt). ``core`` names the built
core. Only {trial} and {functions} are substituted; commands never use a shell
implicitly. Emission uses --candidate-functions @{functions}; hand recipes can
use the hand registry selector. Baseline must pass and the full selection fail.
Incomplete runs and infrastructure errors stop the search, never count as a
regression. The result is a one-minimal failing set, not proof of a unique cause.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import subprocess
import time

from .selection import candidate_functions


class Inconclusive(RuntimeError):
    pass


def minimize(items, check):
    probe = check
    def check(subset):
        verdict = probe(subset)
        if verdict not in ('pass', 'fail'):
            raise Inconclusive('gate verdict was inconclusive')
        return verdict
    current = tuple(items)
    if check(()) != 'pass':
        raise Inconclusive('all-off baseline did not pass')
    if check(current) != 'fail':
        raise Inconclusive('full selection did not reproduce a failure')
    partitions = 2
    while len(current) >= 2:
        width = (len(current) + partitions - 1) // partitions
        reduced = False
        for start in range(0, len(current), width):
            complement = current[:start] + current[start + width:]
            if check(complement) == 'fail':
                current = complement
                partitions = max(2, partitions - 1)
                reduced = True
                break
        if reduced:
            continue
        if partitions >= len(current):
            break
        partitions = min(len(current), partitions * 2)
    return current


def sha(path):
    digest = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            digest.update(block)
    return digest.hexdigest()


def classify(receipt, core, returncode):
    """A fail means a completed, stable replay with only a RAM mismatch."""
    expected = receipt.get('expected_ram_hash')
    actual = receipt.get('final_ram_hash')
    if (returncode not in (0, 1) or receipt.get('process_exit') != 0 or
            receipt.get('completed') is not True or receipt.get('reference_recorded') or
            receipt.get('timed_out') or receipt.get('output_limited') or receipt.get('capture_error') or
            not isinstance(expected, str) or not re.fullmatch(r'[0-9a-fA-F]{16}', expected) or
            not isinstance(actual, str) or not re.fullmatch(r'[0-9a-fA-F]{16}', actual)):
        raise Inconclusive('gate did not produce a completed comparable replay')
    binding = receipt.get('hashes', {}).get('core', {})
    if Path(binding.get('path', '')).resolve() != Path(core).resolve() or binding.get('sha256') != sha(core):
        raise Inconclusive('gate receipt does not bind this trial core')
    errors = receipt.get('errors')
    if receipt.get('pass') is True and errors == [] and returncode == 0 and actual.lower() == expected.lower():
        return 'pass'
    if (receipt.get('pass') is False and returncode == 1 and
            errors == ['final RAM hash does not match expected RAM hash'] and
            actual.lower() != expected.lower()):
        return 'fail'
    raise Inconclusive('gate failed for a reason other than a completed RAM mismatch')


def command(template, replacements):
    if not isinstance(template, list) or not template or not all(isinstance(x, str) for x in template):
        raise ValueError('recipe commands must be nonempty argv arrays')
    return [argument.replace('{trial}', replacements['trial']).replace('{functions}', replacements['functions'])
            for argument in template]


def run(tree, recipe, output, names=None, max_trials=64, max_seconds=7200):
    tree, output = Path(tree), Path(output)
    manifest_path = tree / 'manifest.json'
    manifest = json.loads(manifest_path.read_text())
    available = [row['symbol'] for row in manifest['functions']]
    selected = candidate_functions(names, available) if names is not None else frozenset(available)
    if (recipe.get('schema') != 1 or not isinstance(recipe.get('gates'), list) or
            not recipe['gates'] or not isinstance(recipe.get('core'), str) or
            not isinstance(recipe.get('prepare', []), list)):
        raise ValueError('recipe needs schema 1, a core path and replay gates')
    empty = {'trial': '', 'functions': ''}
    for argv in recipe.get('prepare', []):
        command(argv, empty)
    for gate in recipe['gates']:
        if not isinstance(gate, dict) or not isinstance(gate.get('receipt'), str):
            raise ValueError('each gate needs an argv command and a receipt path')
        command(gate.get('command'), empty)
    if max_trials < 2:
        raise ValueError('at least baseline and full-selection trials are required')
    if not math.isfinite(max_seconds) or max_seconds <= 0:
        raise ValueError('wall-time budget must be positive')
    deadline = time.monotonic() + max_seconds
    output.mkdir(parents=True, exist_ok=False)
    cache = {}
    trials = []

    def check(subset):
        key = tuple(sorted(subset))
        if key in cache:
            return cache[key]
        if len(trials) >= max_trials:
            raise Inconclusive('trial budget exhausted')
        trial = output / ('trial-%04d' % len(trials)); trial.mkdir()
        functions = trial / 'functions.txt'; functions.write_text(''.join(name + '\n' for name in key))
        substitutions = {'trial': str(trial.resolve()), 'functions': str(functions.resolve())}
        record = {'functions': list(key), 'commands': [], 'receipts': [], 'verdict': 'inconclusive'}
        trials.append(record)
        def execute(argv, log_path):
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise Inconclusive('wall-time budget exhausted')
            entry = {'argv': argv, 'log': str(log_path), 'exit': None}
            record['commands'].append(entry)
            try:
                with log_path.open('w') as log:
                    entry['exit'] = subprocess.run(argv, stdout=log, stderr=subprocess.STDOUT,
                                                   timeout=remaining).returncode
            except subprocess.TimeoutExpired as error:
                raise Inconclusive('trial command exceeded wall-time budget') from error
            return entry['exit']
        try:
            for index, template in enumerate(recipe.get('prepare', [])):
                argv = command(template, substitutions)
                status = execute(argv, trial / ('prepare-%02d.log' % index))
                if status != 0:
                    raise Inconclusive('trial preparation failed')
            core = Path(command([recipe['core']], substitutions)[0])
            verdicts = []
            for index, gate in enumerate(recipe['gates']):
                argv = command(gate['command'], substitutions)
                status = execute(argv, trial / ('gate-%02d.log' % index))
                receipt_path = Path(command([gate['receipt']], substitutions)[0])
                if not receipt_path.resolve().is_relative_to(trial.resolve()):
                    raise Inconclusive('gate receipt must be newly written inside this trial')
                receipt = json.loads(receipt_path.read_text())
                verdicts.append(classify(receipt, core, status))
                record['receipts'].append({'path': str(receipt_path), 'sha256': sha(receipt_path)})
            verdict = 'fail' if 'fail' in verdicts else 'pass'
            record['core_sha256'] = sha(core)
            record['verdict'] = cache[key] = verdict
            return verdict
        finally:
            (trial / 'trial.json').write_text(json.dumps(record, indent=2) + '\n')

    report = {'schema': 1, 'gate': 'H7', 'qualified': False,
              'manifest_sha256': sha(manifest_path), 'recipe': recipe, 'trials': trials,
              'complete': False, 'minimal_failing_functions': None}
    try:
        report['minimal_failing_functions'] = list(minimize(sorted(selected), check))
        report['complete'] = True
    except (Inconclusive, OSError, ValueError) as error:
        report['blocker'] = str(error)
    (output / 'BISECT.json').write_text(json.dumps(report, indent=2) + '\n')
    return report


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tree', required=True, type=Path)
    parser.add_argument('--recipe', required=True, type=Path)
    parser.add_argument('--out', required=True, type=Path)
    parser.add_argument('--functions', help='optional comma list or @file of candidate functions')
    parser.add_argument('--max-trials', type=int, default=64)
    parser.add_argument('--max-seconds', type=float, default=7200)
    args = parser.parse_args(argv)
    report = run(args.tree, json.loads(args.recipe.read_text()), args.out, args.functions,
                 args.max_trials, args.max_seconds)
    print(json.dumps({key: value for key, value in report.items() if key not in ('trials', 'recipe')}))
    return 0 if report['complete'] else 2


if __name__ == '__main__':
    raise SystemExit(main())
