# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""SetFilter's existing closed dispatcher suffix; no guest callee is inlined.

Retain owned IR branch order, state, budget and memory aliasing. Register
promotion and ordered RAM transactions specialize this suffix only. Every
other entry is rejected by both attachment and the generated wrapper.
"""
from .gen_br import generate as transaction_generate

VERSION = 1
ENTRIES = (0x8024F648,)


def generate(function, option_hash, effects=None, *, version=1):
    if version != VERSION or function.range.start != 0x8024F5F8:
        raise ValueError('tex_filter is bound to SetFilter version1')
    if ENTRIES[0] not in function.return_points:
        raise ValueError('SetFilter suffix is no longer an existing dispatcher return')
    return transaction_generate(function, option_hash, effects, version=2,
                                handled_entries=ENTRIES)
