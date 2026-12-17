# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""P4 candidate: CR/XER split fields as locals, packed only at observations.

Directive transform P4 (cg cr0.py + crtern.py): each CR field is its own
value and XER is SO/OV/CA/count; the packed cpu->cr / cpu->xer words are
touched only where an observer can see them. This candidate promotes the
lifter's split slots (cr:0..7, xer:so/ov/ca/count) with the same may-dirty
barrier proof as GPR promotion. Whole 'cr'/'xer' reads flush their group
first and whole writes reload it afterwards, so mfcr, CR-logic ops, branch
tests, mcrxr and SPR XER accesses stay exact without lifter changes.
Runtime calls synchronize exactly the groups their effect entry reads or
may-write ('cr', 'xer', or '*'). Compare ternary lowering already lives in
the lifter's record/compare shapes (8/4/2 select chains); this pass keeps
those values in locals between record forms and their consumers.

Default-off and unqualified: enable with --candidate-pass cr. Exactness
gate is E1 against the raw step; speed gate is the mini C9 A/B. It does
not yet compose with the GPR candidates; dcpromote may follow it.
"""
from .promote import promote


def promote_cr(function, effects=None):
    """Promote touched CR/XER split fields; GPRs stay in CPU state."""
    return promote(function, effects, fields=True, producer='cr')
