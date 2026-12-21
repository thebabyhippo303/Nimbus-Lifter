# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Deterministic multiprocessing helper for per-file chain passes (honors NIMBUS_JOBS)."""
import multiprocessing
import os


def worker_count():
    try:
        n = int(os.environ.get('NIMBUS_JOBS', '1') or '1')
    except ValueError:
        n = 1
    return max(1, min(n, os.cpu_count() or 1, 128))


def par_map(fn, items, *, min_items=64, chunksize=None):
    """Map fn over items in exact input order using forked workers when NIMBUS_JOBS > 1."""
    items = list(items)
    if not items:
        return []
    jobs = worker_count()
    if jobs <= 1 or len(items) < min_items:
        return [fn(x) for x in items]
    n = min(jobs, len(items))
    chunk = chunksize if chunksize is not None else max(1, min(16, len(items) // (n * 8) or 1))
    try:
        ctx = multiprocessing.get_context('fork')
    except ValueError:
        return [fn(x) for x in items]
    with ctx.Pool(processes=n) as pool:
        return pool.map(fn, items, chunksize=chunk)
