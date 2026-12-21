#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""crtern.py FUNCS_DIR [--check]: C18 R7 lever "ternary cr_bits" (Opus 2026-10-24).
Every integer compare (cmpw / cmplw / cmpwi / cmplwi, signed s32 or unsigned u32 operands) is generated as
    cr_bits = ((u32)(val_a < val_b) << 3) | ((u32)(val_a > val_b) << 2) | ((u32)(val_a == val_b) << 1);
which clang -O2 materialises as cmp + setl/setg/sete + 3 zero-extends + 2 shifts + 2 ors (12 instructions) wherever
the CR0..7 field is live (calls, exits, write-backs: 73,522 sites in tree-c17int-all2). For integers exactly one of
<, >, == holds, so the field is 8, 4 or 2 and
    cr_bits = val_a < val_b ? 8u : val_a > val_b ? 4u : 2u;
is the same value for every input (exact by construction). clang emits cmp + setg + lea + mov + cmov (6). A branch on a
single CR bit still folds to the plain compare (checked: c17g-work/crt/b.c). The SO bit line after it is unchanged.
Only lines whose val_a / val_b are declared s32 or u32 within the 5 lines above are rewritten; anything else is an error.
--check: count only, write nothing."""
import os, re, sys

OLD = 'cr_bits = ((u32)(val_a < val_b) << 3) | ((u32)(val_a > val_b) << 2) | ((u32)(val_a == val_b) << 1);'
NEW = 'cr_bits = val_a < val_b ? 8u : val_a > val_b ? 4u : 2u;'


_CR_DIR = ''
_CR_CHECK = False


def _crtern_one(f):
    p = os.path.join(_CR_DIR, f); t = open(p).read()
    if OLD not in t: return (0, 0, {})
    lines = t.split('\n'); k = 0; types = {}
    for i, l in enumerate(lines):
        if l.strip() != OLD: continue
        decl = {}
        for j in range(i - 1, max(i - 6, -1), -1):
            m = re.match(r'\s*(\w+) (val_[ab]) = ', lines[j])
            if m and m.group(2) not in decl: decl[m.group(2)] = m.group(1)
        ty = (decl.get('val_a'), decl.get('val_b'))
        if ty not in (('s32', 's32'), ('u32', 'u32')): sys.exit(f'crtern: {f}:{i + 1}: operands {ty}, not s32/u32')
        types[ty] = types.get(ty, 0) + 1
        lines[i] = l.replace(OLD, NEW); k += 1
    if t.count(OLD) != k: sys.exit(f'crtern: {f}: {t.count(OLD)} occurrences, {k} on their own line')
    if not _CR_CHECK: open(p, 'w').write('\n'.join(lines))
    return (k, 1, types)


def apply(d, check=False):
    """Rewrites every site in d's .c/.inc/.h files (check: count only). Returns (sites, files, {types: n})."""
    global _CR_DIR, _CR_CHECK
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import par
    _CR_DIR, _CR_CHECK = d, check
    targets = [f for f in sorted(os.listdir(d)) if f.endswith('.c') or f.endswith('.inc') or f.endswith('.h')]
    n = files = 0; types = {}
    for k, hit, td in par.par_map(_crtern_one, targets):
        n += k; files += hit
        for ty, c in td.items():
            types[ty] = types.get(ty, 0) + c
    return n, files, types


def main():
    d = sys.argv[1]; check = '--check' in sys.argv[2:]
    n, files, types = apply(d, check)
    print('crtern: %d compares in %d files %s%s' % (n, files, types, ' (check only)' if check else ''))


if __name__ == '__main__':
    main()
