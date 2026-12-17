# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import os
import re
CORE_REPL = ''

def addrs(path=CORE_REPL):
    if not os.path.exists(path):
        return set()
    m = re.search(r'hy_repl_addrs\[\d+\]\s*=\s*\{([^}]*)\}', open(path, errors='replace').read())
    return {'%08X' % int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]+)u', m.group(1))} if m else set()


def merge(repl, path=CORE_REPL):
    """repl: {ADDR (8 upper-case hex): effects}. Returns the number of addresses added."""
    added = 0
    for a in addrs(path):
        if a not in repl:
            repl[a] = {'has_calls': 1, 'unknown_effects': True, 'src': 'core replacements.c (not in repl_eff.json)'}
            added += 1
    return added
