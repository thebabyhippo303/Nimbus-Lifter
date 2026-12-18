#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""gcov_sites.py CORE_DIR OUT_DIR --run DIR [--run DIR ...]: the call-site counts kit/chain's inliner reads (Sagas's
calls/gcall/out), from a gcov build of a game's tree (build_c19_game.sh GAME OUT gcov) and its training runs.

CORE_DIR is the gcov build: CORE_DIR/notes/BATCH.gcno (or BATCH.c.gcno next to the objects in generated_objects/) and
CORE_DIR/compile_sources/generated/BATCH.c, the sources the notes name. Each --run DIR holds one training run's counts
(BATCH.gcda, written with GCOV_PREFIX=DIR GCOV_PREFIX_STRIP=4). For every batch and run, llvm-cov gcov gives the line
counts of the generated function files; then inline.py's own rule (load_gcov) gives each call site's count: the count
of the first counted line after its `// ADDR: bl` comment (a label or another instruction first: the label's count if
it is the site's own, else 0). Unlike load_gcov, which keeps the first copy it meets, every copy of a site is added up,
and every run: the gcov tree (stage F's c18i1) repeats code in loop helpers, cold copies and inlined bodies where
Sagas's stage-A tree, which Sagas profiled, had one copy of each instruction.

Output: OUT_DIR/sites.c.gcov, per site one instruction comment and one counted line, which load_gcov reads back as
exactly these totals (OUT_DIR must hold no other *.c.gcov); OUT_DIR/SITES.tsv (address, total, copies, runs);
OUT_DIR/SUMMARY.json. Then stage_b.py with the game's chain.json reads OUT_DIR as calls_dir/gcall/out."""
import argparse, collections, json, os, re, shutil, subprocess, sys, tempfile, time
from pathlib import Path

ap = argparse.ArgumentParser()
ap.add_argument('core'); ap.add_argument('out'); ap.add_argument('--run', action='append', required=True)
ap.add_argument('--gcov', default='llvm-cov-20'); ap.add_argument('--hot', type=int, default=1_000_000)
a = ap.parse_args()
core, out = Path(a.core).resolve(), Path(a.out).resolve()
src_dir = core / 'compile_sources/generated'
batches = sorted(p.stem for p in src_dir.glob('batch_*.c'))
if not batches:
    sys.exit(f'no batch sources in {src_dir}')


def notes_of(b):
    for p in (core / 'notes' / f'{b}.gcno', core / 'generated_objects' / f'{b}.c.gcno'):
        if p.is_file():
            return p
    sys.exit(f'no notes for {b}')


LABEL = re.compile(r'^(label_([0-9A-F]{8})):$')
INSN = re.compile(r'^    // ([0-9A-F]{8}): (\S+)')
total = collections.Counter(); copies = collections.Counter(); runs_seen = collections.defaultdict(set)


def add_file(path, run):
    """load_gcov's state machine over one .c.gcov file, adding every copy (load_gcov keeps the first)."""
    pend = None; label_addr = None; label_cnt = 0
    def flush(value):
        total[pend] += value; copies[pend] += 1; runs_seen[pend].add(run)
    with open(path, errors='replace') as f:
        for raw in f:
            if raw.count(':') < 2:
                continue
            c, _n, text = raw.rstrip('\n').split(':', 2)
            c = c.strip().rstrip('*')
            if c == '-':
                cnt = None
            elif c in ('#####', '====='):
                cnt = 0
            else:
                try:
                    cnt = int(c)
                except ValueError:
                    continue
            m = LABEL.match(text)
            if m:
                if pend is not None:
                    flush(label_cnt if label_addr == pend else 0)
                pend = None; label_addr = m.group(2); label_cnt = cnt or 0
                continue
            m = INSN.match(text)
            if m:
                if pend is not None:
                    flush(label_cnt if label_addr == pend else 0)
                pend = m.group(1) if m.group(2) == 'bl' else None
                continue
            if pend is not None and cnt is not None:
                flush(cnt); pend = None
    if pend is not None:
        flush(label_cnt if label_addr == pend else 0)


t0 = time.time(); per_run = {}
for run in a.run:
    rd = Path(run).resolve(); n_files = 0; missing = 0
    for b in batches:
        gcda = rd / f'{b}.gcda'
        if not gcda.is_file():
            missing += 1; continue
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            os.symlink(notes_of(b), td / f'{b}.gcno'); os.symlink(gcda, td / f'{b}.gcda')
            r = subprocess.run([a.gcov, 'gcov', '-o', str(td), str(src_dir / f'{b}.c')], cwd=td, capture_output=True, text=True)
            if r.returncode:
                sys.exit(f'{a.gcov} gcov failed on {b} ({rd}):\n{r.stderr[-2000:]}')
            for g in td.glob('func_*.c.gcov'):
                add_file(g, rd.name); n_files += 1
    per_run[rd.name] = {'func_gcov_files': n_files, 'batches_without_counts': missing}
    print(f'{rd.name}: {n_files} function files, {missing} batches without counts', flush=True)

if out.exists() and any(out.glob('*.c.gcov')):
    sys.exit(f'{out} already holds *.c.gcov files')
out.mkdir(parents=True, exist_ok=True)
with open(out / 'sites.c.gcov', 'w') as f:
    f.write('        -:    0:Source:call-site totals over every copy and every training run (kit/chain/gcov_sites.py)\n')
    line = 1
    for addr in sorted(total):
        f.write(f'        -:{line:5d}:    // {addr}: bl\n')
        v = total[addr]
        f.write(f'{(str(v) if v else "#####"):>9}:{line + 1:5d}:        site;\n')
        line += 2
with open(out / 'SITES.tsv', 'w') as f:
    f.write('address\ttotal\tcopies\truns\n')
    for addr, v in total.most_common():
        f.write(f'{addr}\t{v}\t{copies[addr]}\t{len(runs_seen[addr])}\n')
hot = sum(1 for v in total.values() if v >= a.hot)
summary = {'when': time.strftime('%Y-%m-%d %H:%M'), 'core': str(core), 'runs': per_run, 'sites': len(total),
           'sites_with_count': sum(1 for v in total.values() if v), 'sites_at_or_above_hot': hot, 'hot': a.hot,
           'sites_with_several_copies': sum(1 for k in total if copies[k] > len(runs_seen[k])),
           'busiest': total.most_common(10), 'seconds': round(time.time() - t0)}
(out / 'SUMMARY.json').write_text(json.dumps(summary, indent=1) + '\n')
print(f'gcov_sites: {len(total)} call sites, {summary["sites_with_count"]} executed, {hot} at or above {a.hot}; '
      f'{summary["sites_with_several_copies"]} sites have several copies -> {out}')

# self-check: inline.py's own reader must give back exactly these totals
try:
    import importlib.util
    spec = importlib.util.spec_from_file_location('inline_reader', Path(__file__).resolve().parent / 'cg/inline.py')
    src = spec.loader.get_source('inline_reader')
    start = src.index('def load_gcov('); end = src.index('\ndef ', start + 10)
    ns = {'os': os, 're': re}; exec(src[start:end], ns)
    back, ok = ns['load_gcov'](str(out))
    bad = [k for k in total if back.get(k) != total[k]]
    print('self-check: load_gcov reads back %d sites, %d differ' % (len(back), len(bad)))
    if bad or not ok or len(back) != len(total):
        sys.exit('self-check failed: ' + ' '.join(bad[:10]))
except (ValueError, OSError) as e:
    sys.exit(f'self-check could not run: {e}')
