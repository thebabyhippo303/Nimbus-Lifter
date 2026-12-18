# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""The core's live replacement table (llvm-core sources/replacements.c hy_repl_addrs[]).

repl_eff.json was computed for the 5910 replacements of base5910; replacements added later (GXSetArray among
them) were missing, so inline.py emitted kind=gen inline sites for them. Those gate on sagas_dc_allow, which is
always 0 for a replacement: every call and return went through the dispatcher (cg15: 22 GXSetArray sites in
DrawGeometry, ~51M dispatcher entries per 90 s). merge() adds the missing addresses with unknown effects and
has_calls=1, so the tools treat them as replacements and never inline them as generated code.
"""
import os
import re

CORE_REPL = os.environ.get('SAGAS_CORE_REPL',
                           os.path.expanduser('~/sagas-gpu-test/llvm-core-20261022/sources/replacements.c'))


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
