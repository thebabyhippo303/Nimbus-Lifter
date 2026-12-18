# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""gc-opt command line. See ~/gc-port-kit/gc-opt/README.md.

  python3 -m gcopt dhist  --log HOST.log --tree TREE [--core-sources DIR] [--top N] [--json OUT]
  python3 -m gcopt mmio   --log HOST.log [--json OUT]
  python3 -m gcopt build  [--compile-sources DIR] [--build-out DIR] [--unity DIR ...] [--scripts DIR ...] [--json OUT]
  python3 -m gcopt scan   --tree TREE [--core-sources DIR] [--idioms a,b]        (dry run: what run would change)
  python3 -m gcopt run    --tree SRC --out DST [--core-sources DIR] [--difftest] [--idioms a,b] [--only F,...]
  python3 -m gcopt idioms                                                       (registry: signature/transform/exactness)
  python3 -m gcopt selftest [--exhaustive]
"""
import argparse
import json
import sys

from . import config


def main(argv=None):
    p = argparse.ArgumentParser(prog='gcopt', description='gc-opt: automatic optimizer for recompiled GameCube cores')
    sub = p.add_subparsers(dest='cmd', required=True)

    d = sub.add_parser('dhist', help='classify dispatcher histogram entries (SAGAS_DISPATCH_HIST=1 logs)')
    d.add_argument('--log', required=True, action='append')
    d.add_argument('--tree', required=True, help='the tree the core was built from (root or funcs dir)')
    d.add_argument('--core-sources', default=config.CORE_SOURCES)
    d.add_argument('--top', type=int, default=60)
    d.add_argument('--json')

    m = sub.add_parser('mmio', help='MMIO / slow-path memory histogram check (SAGAS_MMIO_HIST=1 logs)')
    m.add_argument('--log', required=True, action='append')
    m.add_argument('--json')

    b = sub.add_parser('build', help='build checks: fast-header coverage, unity helper collisions, scripts')
    b.add_argument('--compile-sources', help='build.py compile_sources/<id> dir (read only)')
    b.add_argument('--build-out', help='a build.py out dir that used it (objects/*.log hold the compile commands); found automatically')
    b.add_argument('--fast-header', help='the fast cpu.h (default: from the build commands / BUILD.json)')
    b.add_argument('--unity', action='append', default=[], help='also check these unity batch dirs for helper collisions')
    b.add_argument('--scripts', action='append', default=[], help='dirs whose scripts must be executable')
    b.add_argument('--json')

    s = sub.add_parser('scan', help='dry run of the idioms on a tree')
    s.add_argument('--tree', required=True)
    s.add_argument('--core-sources', default=config.CORE_SOURCES)
    s.add_argument('--idioms')
    s.add_argument('--sc-hook', default='gc_sc_hle')
    s.add_argument('--io-sites', help='mmio-io: fastmem fault-site log(s) from a GC_FM_DIAG=1 run (comma separated)')
    s.add_argument('--json')

    r = sub.add_parser('run', help='copy a tree, apply idioms, gate with difftest, report')
    r.add_argument('--tree', required=True)
    r.add_argument('--out', required=True)
    r.add_argument('--core-sources', default=config.CORE_SOURCES)
    r.add_argument('--difftest', action='store_true', help='gate every changed function (seeds 101/202 x 2000, both modes)')
    r.add_argument('--idioms', help='comma list (default: all)')
    r.add_argument('--only', help='comma list of functions to consider')
    r.add_argument('--sc-hook', default='gc_sc_hle', help='name of the system-call HLE hook pointer (Sagas host: sagas_sc_hle)')
    r.add_argument('--io-sites', help='mmio-io: fastmem fault-site log(s) from a GC_FM_DIAG=1 run (comma separated)')
    r.add_argument('--seeds', default='101,202')
    r.add_argument('--cases', type=int, default=config.CASES)
    r.add_argument('--jobs', type=int, default=2)
    r.add_argument('--force', action='store_true')
    r.add_argument('--no-compile-check', action='store_true', help='skip the clang-20 syntax check of changed files')

    sub.add_parser('idioms', help='print the idiom registry')

    t = sub.add_parser('selftest', help='module self-tests')
    t.add_argument('--exhaustive', action='store_true', help='also the 2^32 lfs/stfs round-trip check (about a minute)')
    t.add_argument('--only', help='comma list of tests')

    a = p.parse_args(argv)
    if a.cmd == 'dhist':
        from . import analyze_dhist
        res = analyze_dhist.analyze(a.log, a.tree, a.core_sources, top=a.top)
        print(analyze_dhist.render(res))
        if a.json:
            json.dump(res, open(a.json, 'w'), indent=1)
    elif a.cmd == 'mmio':
        from . import analyze_mmio
        res = analyze_mmio.analyze(a.log)
        print(analyze_mmio.render(res))
        if a.json:
            json.dump(res, open(a.json, 'w'), indent=1)
    elif a.cmd == 'build':
        from . import buildcheck
        res = buildcheck.run(a)
        print(buildcheck.render(res))
        if a.json:
            json.dump(res, open(a.json, 'w'), indent=1)
        return 1 if res.get('problems') else 0
    elif a.cmd == 'scan':
        from . import scan
        res = scan.scan(a)
        print(scan.render(res))
        if a.json:
            json.dump(res, open(a.json, 'w'), indent=1)
    elif a.cmd == 'run':
        from . import pipeline
        a.seeds = tuple(int(x) for x in a.seeds.split(','))
        rep = pipeline.run(a)
        bad = [f for f, g in rep['gate'].items() if g['status'] != 'pass' and f not in rep['rejected']]
        return 1 if bad else 0
    elif a.cmd == 'idioms':
        from . import idioms
        for i in idioms.REGISTRY:
            print('=' * 100)
            print('%s   (prefilter %s%s)' % (i.name, i.prefilter, ', difftest model' if i.dt_model else ''))
            print(i.doc.strip())
    elif a.cmd == 'selftest':
        from . import selftest
        return selftest.main(a)
    return 0


if __name__ == '__main__':
    sys.exit(main())
