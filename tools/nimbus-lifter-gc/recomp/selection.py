# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Explicit per-function candidate selection for H7 experiments."""
from pathlib import Path
import re


def candidate_functions(value, available):
    if value is None:
        return None
    text = Path(value[1:]).read_text() if value.startswith('@') else value
    names = text.replace(',', ' ').split()
    if any(re.fullmatch(r'func_[0-9A-F]{8}', name) is None for name in names):
        raise ValueError('candidate functions must use canonical func_XXXXXXXX names')
    if len(names) != len(set(names)):
        raise ValueError('duplicate candidate function')
    selected = frozenset(names)
    unknown = selected - set(available)
    if unknown:
        raise ValueError('candidate function missing from emitted ranges: ' + ', '.join(sorted(unknown)))
    return selected
