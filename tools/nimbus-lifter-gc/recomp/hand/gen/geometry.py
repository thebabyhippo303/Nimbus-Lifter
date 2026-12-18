# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Scalar exact geometry candidates from owned IR, with ordered predicates.

This is a scalar foundation for nim_ai/nim_cs/nim_ca, not a SIMD kernel.
FP status comparisons and exception behavior remain owned runtime operations;
the fpfast value lowering and transaction/state lowering preserve each lane.
"""
from recomp.ir.effects import runtime_table
from recomp.passes.fpfast import fpfast
from .gen_br import generate as transaction_generate

VERSION = 1
ADDRESSES = (0x80200950, 0x80201A20, 0x80202074)


def generate(function, option_hash, effects=None, *, version=1):
    if version != VERSION or function.range.start not in ADDRESSES:
        raise ValueError('geometry generator is bound to AABB/Frustum version1')
    if function.return_points:
        raise ValueError('scalar geometry requires a leaf without guest callees')
    effects = runtime_table() if effects is None else effects
    return transaction_generate(fpfast(function, effects), option_hash, effects, version=2)
