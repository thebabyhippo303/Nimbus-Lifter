# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Canonical guest register slots and their C/IR value types."""
from .ops import Type

REGISTER_SLOTS = (tuple(f'{group}[{i}]' for group in ('gpr', 'fpr', 'ps1') for i in range(32)) +
                  tuple(f'cr:{i}' for i in range(8)) +
                  ('xer:so', 'xer:ov', 'xer:ca', 'xer:count', 'lr', 'ctr'))
REGISTER_SET = frozenset(REGISTER_SLOTS)


def slot_type(slot):
    if slot not in REGISTER_SET:
        raise ValueError('unknown promoted register slot: ' + str(slot))
    return Type.F64 if slot.startswith(('fpr[', 'ps1[')) else Type.U32


def group(slot):
    return slot.split('[', 1)[0].split(':', 1)[0]
