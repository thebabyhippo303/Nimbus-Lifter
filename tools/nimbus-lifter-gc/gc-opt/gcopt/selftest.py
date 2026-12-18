# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Nimbus Static Optimizer self-test.

  python3 -m gcopt selftest              regression checks on the Sagas reference tree (tree-cg13 = before the hand folds):
                                         each idiom must rediscover what we found by hand, and transformed files must
                                         still parse; the analyzers must classify a known dispatcher histogram
  python3 -m gcopt selftest --exhaustive also brute-force the lfs/stfs round trip over all 2^32 bit patterns for both
                                         conversion paths (the exactness proof of cp-run), ~20 s
Fixture paths come from config.py (SAGAS_REF_TREE); a missing fixture is reported as SKIP, not as a failure.
"""
import os
import subprocess
import tempfile

from . import config
from .idioms import copyrun, inlinekind, schle
from .tree import core_replacements, yield_points

REF = os.environ.get('GCOPT_REF_TREE', os.path.expanduser(
    '~/agentlab/luna-01-disk/workspace/dbzsagas/experiments/core-opt-20261021/tree-cg13'))

# What we found by hand on Sagas (LESSONS.md): each idiom must find at least this
EXPECT = [
    ('inline-kind', 'func_802437FC.c', lambda recs: sum(r.get('sites', 1) for r in recs if r.get('status') == 'applied') >= 22,
     '22 GXSetArray kind=gen inline gates in DrawGeometry'),
    ('sc-hle', 'func_80169970.c', lambda recs: sum(1 for r in recs if r.get('status') == 'applied') == 2,
     'PPCSync sc (both bodies)'),
    ('cp-run', 'func_802437FC.c', lambda recs: sum(1 for r in recs if r.get('status') == 'applied' and r.get('inline_callee') == '80158644') >= 4,
     'Matrix__Copy4x4 inline copies in DrawGeometry'),
]


def _check_idioms(log):
    funcs = os.path.join(REF, 'funcs')
    if not os.path.isdir(funcs):
        log('SKIP idioms: reference tree %s not found' % REF)
        return 0, 0
    repl, yields = core_replacements(config.CORE_SOURCES), yield_points(funcs)
    ok = bad = 0
    for idiom, fname, pred, what in EXPECT:
        text = open(os.path.join(funcs, fname), errors='replace').read()
        if idiom == 'inline-kind':
            new, recs = inlinekind.transform_text(text, repl, yields)
        elif idiom == 'sc-hle':
            new, recs = schle.transform_text(text, fname[:-2], 'sagas_sc_hle')
        else:
            new, recs = copyrun.transform_text(text)
        good = pred(recs) and new != text and new.count('{') == new.count('}')
        log('%s %-11s %-18s %s' % ('PASS' if good else 'FAIL', idiom, fname, what))
        ok += good; bad += not good
    return ok, bad


def _check_analyzer(log):
    try:
        from . import analyze_dhist
    except Exception as e:  # pragma: no cover
        log('FAIL analyzer import: %s' % e)
        return 0, 1
    sample = '[dhist] total 1000, budget-length 100\n[dhist] f1000000 300\n[dhist] 802e2078 200\n'
    with tempfile.NamedTemporaryFile('w', suffix='.log', delete=False) as f:
        f.write(sample)
    try:
        res = analyze_dhist.parse_log(f.name)
        good = bool(res)
    except Exception as e:
        log('FAIL analyzer on a sample histogram: %s' % e)
        return 0, 1
    finally:
        os.unlink(f.name)
    log('%s analyzer parses a dispatcher histogram' % ('PASS' if good else 'FAIL'))
    return (1, 0) if good else (0, 1)


def _check_new_idioms(log):
    """fp-inline must reproduce the Sagas C15 FPSCR pass byte for byte; mmio-io must touch only listed functions"""
    import tarfile
    from .idioms import fpinline, mmioio
    ok = bad = 0
    base = os.path.dirname(REF)                      # core-opt-20261021
    tgz = os.path.join(base, 'tree-cg15', 'pre-fpscr-backup.tgz')
    if os.path.exists(tgz):
        tf = tarfile.open(tgz); names = [n for n in tf.getnames() if n.endswith('.c')][:40]; same = 0
        for n in names:
            src = tf.extractfile(n).read().decode(errors='replace')
            ref = open(os.path.join(base, 'tree-cg15', 'funcs', os.path.basename(n)), errors='replace').read()
            same += fpinline.transform_text(src)[0] == ref
        good = same == len(names)
        log('%s fp-inline     reproduces the C15 FPSCR pass (%d/%d files identical)' % ('PASS' if good else 'FAIL', same, len(names)))
        ok += good; bad += not good
    else:
        log('SKIP fp-inline: %s not found' % tgz)
    t = 'void func_80001000(CPUState* ctx) {\n    ctx->gpr[3] = mem_read32(ctx, ea); mem_write16(ctx, ea, v);\n}\n'
    a, ra = mmioio.transform_text(t, 'func_80001000.c', {'func_80001000': 5})
    b, rb = mmioio.transform_text(t, 'func_80002000.c', {'func_80001000': 5})
    good = 'mem_read32_io(' in a and 'mem_write16_io(' in a and b == t and ra and not rb
    log('%s mmio-io       rewrites only listed functions' % ('PASS' if good else 'FAIL'))
    ok += good; bad += not good
    return ok, bad


EXHAUSTIVE_C = r'''
#include <stdio.h>
#include <string.h>
static inline f64 sagas_f32_from_bits(u32 bits) {
    if (__builtin_expect(((bits >> 23) & 0xFFu) - 1u < 254u, 1)) { float f; memcpy(&f, &bits, 4); return (f64)f; }
    return dolrecomp_f32_from_bits(bits);
}
int main(void) {
    unsigned long bad1 = 0, bad2 = 0;
    for (unsigned long long x = 0; x <= 0xFFFFFFFFull; x++) {
        u32 b = (u32)x;
        bad1 += dolrecomp_f32_to_bits(sagas_f32_from_bits(b)) != b;
        bad2 += dolrecomp_f32_to_bits(dolrecomp_f32_from_bits(b)) != b;
    }
    printf("%lu %lu\n", bad1, bad2);
    return (bad1 || bad2) != 0;
}
'''


def _generated_h():
    # the DolRecomp generated.h the reference tree's functions include
    t = open(os.path.join(REF, 'funcs', 'func_80003100.c'), errors='replace').read() if os.path.exists(os.path.join(REF, 'funcs', 'func_80003100.c')) else ''
    import re
    m = re.search(r'#include "([^"]*generated\.h)"', t)
    if not m: return ''
    p = m.group(1)
    return p if os.path.exists(p) else os.path.expanduser('~/agentlab/luna-01-disk') + p if p.startswith('/workspace') else p


def _check_exhaustive(log):
    gen_h = os.environ.get('GCOPT_GENERATED_H', os.path.join(REF, 'funcs', 'generated.h')) if False else _generated_h()
    if not os.path.exists(gen_h):
        log('SKIP exhaustive: %s not found' % gen_h)
        return 0, 0
    with tempfile.TemporaryDirectory() as d:
        c = os.path.join(d, 'rt.c'); exe = os.path.join(d, 'rt')
        open(c, 'w').write('#include "%s"\n' % gen_h + EXHAUSTIVE_C)
        inc = ['-I' + x for x in config.COMPILE_INCLUDES if x]
        r = subprocess.run([config.CLANG, '-O2', '-w'] + config.COMPILE_FLAGS + inc + ['-DDOLRECOMP_CPU_HEADER="%s"' % config.CPU_HEADER, c, '-o', exe], capture_output=True, text=True)
        if r.returncode:
            log('FAIL exhaustive: compile error %s' % r.stderr[-300:])
            return 0, 1
        out = subprocess.run([exe], capture_output=True, text=True).stdout.split()
    good = out == ['0', '0']
    log('%s exhaustive lfs/stfs round trip (sagas_f32_from_bits, dolrecomp_f32_from_bits): mismatches %s' % ('PASS' if good else 'FAIL', ' '.join(out)))
    return int(good), int(not good)


def main(a=None, log=print):
    exhaustive = bool(getattr(a, 'exhaustive', False))
    ok = bad = 0
    for fn in (_check_idioms, _check_analyzer, _check_new_idioms) + ((_check_exhaustive,) if exhaustive else ()):
        o, b = fn(log)
        ok += o; bad += b
    log('selftest: %d passed, %d failed' % (ok, bad))
    return 1 if bad else 0
