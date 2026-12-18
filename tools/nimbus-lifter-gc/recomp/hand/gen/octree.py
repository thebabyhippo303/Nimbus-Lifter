# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""IR-native FindNodeAtPoint walk with localized state and guarded RAM writes.

Keep the guest's branch order, traversal counter, stack layout and budget exits.
Only value-based scalar arithmetic and transaction/register lowering change;
there is no approximate geometric predicate or reordered traversal.
"""
from recomp.ir.effects import runtime_table
from recomp.passes.fpfast import fpfast
from .gen_br import generate as transaction_generate

VERSION = 1


def generate(function, option_hash, effects=None, *, version=1):
    if version != VERSION or function.range.start != 0x801CD474:
        raise ValueError('octree generator is bound to FindNodeAtPoint version1')
    effects = runtime_table() if effects is None else effects
    return transaction_generate(fpfast(function, effects), option_hash, effects, version=2)
