"""python3 -m gxtex extract --iso ISO [--game ID] --out DIR [--validate DUMPDIR] [--ext png|dds] [--workers N]
   python3 -m gxtex validate --out DIR --dump DUMPDIR
   python3 -m gxtex games
   python3 -m gxtex ls --iso ISO"""
import argparse
import json
import sys

from . import games
from .disc import Disc


def main(argv=None):
    ap = argparse.ArgumentParser(prog='gxtex', description='Static GameCube texture extractor (GXRuntime tex1_ names)')
    sub = ap.add_subparsers(dest='cmd', required=True)
    e = sub.add_parser('extract')
    e.add_argument('--iso', required=True)
    e.add_argument('--game', help='disc ID (default: read from the disc)')
    e.add_argument('--out', required=True)
    e.add_argument('--validate', metavar='DUMPDIR')
    e.add_argument('--ext', default='png', choices=('png', 'dds'))
    e.add_argument('--workers', type=int)
    e.add_argument('--overwrite', action='store_true', help='re-decode files that already exist')
    e.add_argument('--report', metavar='JSON', help='write the full stats/validation report here')
    v = sub.add_parser('validate')
    v.add_argument('--out', required=True)
    v.add_argument('--dump', required=True)
    sub.add_parser('games')
    l = sub.add_parser('ls')
    l.add_argument('--iso', required=True)
    a = ap.parse_args(argv)

    if a.cmd == 'games':
        for gid, mod in sorted(games.registry().items()):
            print(gid, '-', getattr(mod, 'TITLE', mod.__name__))
        return 0
    if a.cmd == 'ls':
        with Disc(a.iso) as d:
            print(d.game_id, d.title)
            for f in d.files:
                print(f'{f.offset:10x} {f.size:10d} {f.path}')
        return 0
    if a.cmd == 'validate':
        from .validate import validate
        validate(a.out, a.dump)
        return 0

    from .extract import extract
    st = extract(a.iso, a.out, a.game, a.ext, a.workers, overwrite=a.overwrite)
    plug = st.get('plugin', {})
    print(json.dumps({k: v for k, v in st.items() if k != 'plugin'}, indent=1))
    if plug:
        print('plugin stats:', json.dumps(plug.get('stats', {})))
        probs = plug.get('problems', [])
        print(f'plugin problems: {len(probs)}')
        for p in probs[:50]:
            print('  ', p)
    if a.validate:
        from .validate import validate
        st['validation'] = validate(a.out, a.validate)
    if a.report:
        with open(a.report, 'w') as f:
            json.dump(st, f, indent=1, default=str)
    return 0


if __name__ == '__main__':
    sys.exit(main())
