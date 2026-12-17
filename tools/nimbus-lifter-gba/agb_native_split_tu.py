#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Split a generated native game module (agb_native_recomp.py --block-size N) into many translation units.

The generated file is one C file: a preamble (includes + static inline helpers), one static block function per
dispatch block, the block table, the outer dispatcher, and the program descriptor. One 60 MB translation unit is
slow to optimise; the block functions are independent, so they compile in parallel once they live in separate files.

Output: DIR/preamble.inc, DIR/blocks_<k>.c (block functions with external linkage), DIR/dispatch.c (prototypes,
table, dispatcher, descriptor), DIR/MANIFEST.txt (one C file per line, build order irrelevant). The semantics of
the generated code are unchanged; only linkage and file boundaries move. Qualification is unaffected (still none).

usage: agb_native_split_tu.py GENERATED.c OUTDIR [--blocks-per-tu N]
"""
import argparse, hashlib, os, pathlib, re, sys

BLOCK_RE = re.compile(r'^static NimbusAgbExit (\w+_block_\d+)\(')
TABLE_RE = re.compile(r'^typedef NimbusAgbExit \(\*NativeBlockDispatch\)')

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('generated'); p.add_argument('outdir'); p.add_argument('--blocks-per-tu', type=int, default=32)
    a = p.parse_args()
    if a.blocks_per_tu < 1: p.error('--blocks-per-tu must be >= 1')
    text = pathlib.Path(a.generated).read_text()
    lines = text.split('\n')
    starts = [i for i, l in enumerate(lines) if BLOCK_RE.match(l)]
    table = next((i for i, l in enumerate(lines) if TABLE_RE.match(l)), None)
    if not starts and table is None:
        # Single-block output already is a complete translation unit.
        if (not re.search(r'const NimbusAgbProgram\* nimbus_agb_game_program\(void\)\s*\{\s*return &native_program;\s*\}\s*\Z', text)
                or 'static const NimbusAgbProgram native_program=' not in text
                or 'NimbusAgbExit nimbus_agb_game_dispatch(' not in text):
            sys.exit('not a native GBA program')
        out = pathlib.Path(a.outdir)
        out.mkdir(parents=True, exist_ok=True)
        (out / 'dispatch.c').write_text(text)
        (out / 'MANIFEST.txt').write_text('dispatch.c\n')
        digest = hashlib.sha256(text.encode()).hexdigest()
        (out / 'SOURCE.sha256').write_text(f'{digest}  {os.path.basename(a.generated)}\n')
        print('single translation unit -> dispatch.c')
        return
    if not starts or table is None or table < starts[-1]:
        sys.exit('not a block-split generated module (no block functions / block table); regenerate with --block-size')
    preamble = lines[:starts[0]]
    names = [BLOCK_RE.match(lines[i]).group(1) for i in starts]
    bounds = starts + [table]
    out = pathlib.Path(a.outdir); out.mkdir(parents=True, exist_ok=True)
    for old in out.glob('blocks_*.c'): old.unlink()
    (out / 'preamble.inc').write_text('\n'.join(preamble) + '\n')
    files = []
    for k in range(0, len(starts), a.blocks_per_tu):
        chunk = range(k, min(k + a.blocks_per_tu, len(starts)))
        body = ['#include "preamble.inc"']
        for j in chunk:
            fn = lines[bounds[j]:bounds[j + 1]]
            fn[0] = fn[0][len('static '):]  # external linkage so dispatch.c can reference it
            body.extend(fn)
        name = f'blocks_{k // a.blocks_per_tu:03d}.c'
        (out / name).write_text('\n'.join(body) + '\n'); files.append(name)
    dispatch = ['#include "preamble.inc"'] + [f'NimbusAgbExit {n}(NimbusAgbCpu*,const NimbusAgbCpuHost*,uint64_t*);' for n in names] + lines[table:]
    (out / 'dispatch.c').write_text('\n'.join(dispatch)); files.append('dispatch.c')
    (out / 'MANIFEST.txt').write_text('\n'.join(files) + '\n')
    digest = hashlib.sha256(text.encode()).hexdigest()
    (out / 'SOURCE.sha256').write_text(f'{digest}  {os.path.basename(a.generated)}\n')
    print(f'{len(starts)} block functions -> {len(files) - 1} block TUs + dispatch.c in {out} (source sha256 {digest[:16]})')

if __name__ == '__main__':
    main()
