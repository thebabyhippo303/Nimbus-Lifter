# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import json, os
def load():
    p = os.environ.get('NIMBUS_CHAIN_CONFIG')
    if not p: raise ValueError('standalone source passes need a chain descriptor')
    c = json.load(open(p))
    for k in ('game', 'yield', 'calls_dir'):
        if k not in c:
            raise SystemExit('%s: missing %s' % (p, k))
    c.setdefault('core_repl', None)
    c.setdefault('sagas_checks', False)
    base = os.path.dirname(os.path.abspath(p))
    c['calls_dir'] = os.path.join(base, os.path.expanduser(c['calls_dir']))
    return c


CFG = load()
YIELD_INTS = [int(a, 16) for a in CFG['yield']]
