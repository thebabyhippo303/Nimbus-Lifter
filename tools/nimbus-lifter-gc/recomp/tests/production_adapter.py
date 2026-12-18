#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Run the existing production harness with manifest-based Nimbus entries.

The recorder, fastmem adapter, oracle, and comparisons are unmodified. Only the
old harness's generated-C signature parser is bypassed for Nimbus output, using
the emitter manifest. Affinity uses the desktop's actual allowed CPU set.
"""
import argparse
import hashlib
import importlib.util
import json
import math
import os
from pathlib import Path
import re
import sys
import threading
import uuid


_SYMBOL = re.compile(r'func_[0-9A-F]{8}\Z')


def _compact_hash(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True,
                                     separators=(',', ':')).encode()).hexdigest()


def _atomic_new_json(path, value):
    """Commit one complete receipt, never replacing an earlier batch result."""
    path = Path(path)
    temporary = path.with_name(path.name + '.tmp-' + uuid.uuid4().hex)
    try:
        with temporary.open('x', encoding='utf-8') as stream:
            json.dump(value, stream, sort_keys=True, indent=2)
            stream.write('\n')
            stream.flush()
            os.fsync(stream.fileno())
        os.link(temporary, path)  # atomic publish; EEXIST refuses stale reuse
        directory = os.open(path.parent, os.O_RDONLY | os.O_DIRECTORY)
        try:
            os.fsync(directory)
        finally:
            os.close(directory)
    finally:
        temporary.unlink(missing_ok=True)


class BatchCheckpoints:
    """Unqualified progress receipts; every harness batch still runs normally."""

    def __init__(self, directory, context_path=None):
        self.directory = Path(directory).resolve()
        self.directory.mkdir(parents=True, exist_ok=True)
        self.context_path = Path(context_path).resolve(strict=True) if context_path else None
        self.context_bytes = self.context_path.read_bytes() if self.context_path else None
        self.context = json.loads(self.context_bytes) if self.context_bytes is not None else None
        if self.context is not None and not isinstance(self.context, dict):
            raise ValueError('checkpoint context must be a JSON object')
        self.context_sha256 = (hashlib.sha256(self.context_bytes).hexdigest()
                               if self.context_bytes is not None else None)
        self.seen = set()
        self.lock = threading.Lock()

    def write(self, arguments, functions, result):
        names = [item['name'] for item in functions]
        if (not names or any(not isinstance(name, str) or not _SYMBOL.fullmatch(name)
                             for name in names) or len(set(names)) != len(names) or
                not isinstance(result, dict)):
            raise ValueError('completed batch has invalid names or result shape')
        if self.context_path and hashlib.sha256(self.context_path.read_bytes()).hexdigest() != self.context_sha256:
            raise ValueError('checkpoint input context changed during comparison')
        canonical = sorted(names)
        names_sha256 = _compact_hash(canonical)
        seed, cases = arguments.seed, arguments.cases
        if type(seed) is not int or type(cases) is not int or cases < 1:
            raise ValueError('completed batch has invalid seed or case count')
        filename = f'batch-seed{seed}-cases{cases}-{names_sha256}.json'
        receipt = {'schema': 1, 'status': 'completed_batch_unqualified',
                   'seed': seed, 'cases': cases,
                   'batch_names': canonical, 'batch_names_sha256': names_sha256,
                   'checkpoint_context_path': str(self.context_path) if self.context_path else None,
                   'checkpoint_context_sha256': self.context_sha256,
                   'checkpoint_context': self.context,
                   'results': result}
        with self.lock:
            if filename in self.seen:
                raise ValueError('duplicate completed batch names in one harness run')
            self.seen.add(filename)
        path = self.directory / filename
        _atomic_new_json(path, receipt)
        return path


def install_batch_checkpoints(harness, directory, context_path=None):
    """Wrap only run_batch's completed return; do not alter its result object."""
    checkpoints = BatchCheckpoints(directory, context_path)
    original = harness.run_batch
    def run_batch(builder, arguments, functions, log):
        result = original(builder, arguments, functions, log)
        checkpoints.write(arguments, functions, result)
        return result
    harness.run_batch = run_batch
    return checkpoints


def read_timing_profile(path):
    """Read per-function stats.ms values from a production summary JSON."""
    data=json.loads(Path(path).read_text(encoding='utf-8'))
    if not isinstance(data,dict) or not isinstance(data.get('functions'),dict):
        raise ValueError('schedule summary must contain a functions object')
    timings={}
    for name,row in data['functions'].items():
        if not isinstance(name,str) or not _SYMBOL.fullmatch(name):
            raise ValueError('schedule summary has an invalid function symbol')
        if not isinstance(row,dict):
            raise ValueError(f'schedule summary function row is invalid: {name}')
        if 'stats' not in row:
            continue
        stats=row['stats']
        if not isinstance(stats,dict):
            raise ValueError(f'schedule summary stats must be an object: {name}')
        if 'ms' not in stats:
            continue
        value=stats['ms']
        try:numeric=float(value)
        except (TypeError,ValueError,OverflowError):numeric=float('nan')
        if (isinstance(value,bool) or not isinstance(value,(int,float)) or
                not math.isfinite(numeric) or numeric<0):
            raise ValueError(f'schedule summary stats.ms must be a finite nonnegative number: {name}')
        timings[name]=numeric
    return timings


def schedule_batches(names, timings, batch_size=32):
    """Reorder complete consecutive batches by descending summed duration."""
    if not isinstance(batch_size,int) or isinstance(batch_size,bool) or batch_size<1:
        raise ValueError('batch size must be a positive integer')
    if len(set(names))!=len(names):
        raise ValueError('function selection contains duplicate names')
    blocks=[list(names[index:index+batch_size]) for index in range(0,len(names),batch_size)]
    scored=[]
    has_partial_tail=bool(blocks and len(blocks[-1])<batch_size)
    sortable=blocks[:-1] if has_partial_tail else blocks
    for index,block in enumerate(sortable):
        try:score=math.fsum(timings.get(name,0.0) for name in block)
        except OverflowError:raise ValueError('summed batch timing must be finite') from None
        if not math.isfinite(score):raise ValueError('summed batch timing must be finite')
        scored.append((index,score,block))
    scored.sort(key=lambda item:(-item[1],item[0]))
    if has_partial_tail:
        index=len(blocks)-1;block=blocks[-1]
        try:score=math.fsum(timings.get(name,0.0) for name in block)
        except OverflowError:raise ValueError('summed batch timing must be finite') from None
        if not math.isfinite(score):raise ValueError('summed batch timing must be finite')
        scored.append((index,score,block))
    ordered=[name for _,_,block in scored for name in block]
    details=[{'original_index':index,'estimated_ms':score,'functions':block}
             for index,score,block in scored]
    return ordered,details


def main():
    home=Path.home()
    default=home/'agentlab/luna-01-disk/workspace/dbzsagas/experiments/core-opt-20261021/cgwp/callproto/difftest/difftest.py'
    path=Path(os.environ.get('NIMBUS_PRODUCTION_DIFFTEST',str(default)))
    adapter_parser=argparse.ArgumentParser(add_help=False,allow_abbrev=False)
    adapter_parser.add_argument('--schedule-from')
    adapter_parser.add_argument('--checkpoint-dir')
    adapter_parser.add_argument('--checkpoint-context')
    adapter_args,harness_args=adapter_parser.parse_known_args(sys.argv[1:])
    if adapter_args.checkpoint_context and not adapter_args.checkpoint_dir:
        adapter_parser.error('--checkpoint-context requires --checkpoint-dir')
    sys.argv=[sys.argv[0],*harness_args]
    spec=importlib.util.spec_from_file_location('nimbus_production_difftest',path)
    harness=importlib.util.module_from_spec(spec)
    sys.path.insert(0,str(path.parent));spec.loader.exec_module(harness)
    original=harness.switch_cases
    destination=Path(sys.argv[sys.argv.index('--dst')+1])
    manifest=json.loads((destination.parent/'manifest.json').read_text())
    entries={f['symbol']:list(range(f['start'],f['end'],4)) for f in manifest['functions']}
    def switch_cases(text,name):
        if text.startswith('/* Nimbus '):return entries.get(name)
        return original(text,name)
    harness.switch_cases=switch_cases
    if adapter_args.schedule_from:
        timings=read_timing_profile(adapter_args.schedule_from)
        original_select=harness.select_functions
        def select_functions(a):
            if getattr(a,'src_obj',None) or getattr(a,'dst_obj',None) or getattr(a,'unity',None):
                raise ValueError('timing scheduling supports consecutive function batches, not unity/object grouping')
            names=original_select(a)
            batch_size=getattr(a,'batch',32)
            ordered,_=schedule_batches(names,timings,batch_size)
            return ordered
        harness.select_functions=select_functions
    if adapter_args.checkpoint_dir:
        install_batch_checkpoints(harness, adapter_args.checkpoint_dir,
                                  adapter_args.checkpoint_context)
    cpus=','.join(map(str,sorted(os.sched_getaffinity(0))))
    harness.NICE=['taskset','-c',cpus,'nice','-n','10']
    harness.main()


if __name__=='__main__':main()
