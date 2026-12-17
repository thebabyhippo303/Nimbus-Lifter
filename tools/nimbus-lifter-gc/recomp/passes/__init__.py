# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""IR transformations. Candidate passes are explicit and remain unqualified."""

CANDIDATE_NAMES = ("promote", "promote-selective", "promote-state", "cr", "dcpromote", "f32bits", "fpfast", "cprun", "fpinline", "schle")


def apply_candidate(name, function, effects):
    if name == 'schle':
        from .schle import schle
        return schle(function,effects)
    if name == 'fpinline':
        from .fpinline import fpinline
        return fpinline(function, effects)
    if name == 'cprun':
        from .cprun import cprun
        return cprun(function, effects)
    if name == 'fpfast':
        from .fpfast import fpfast
        return fpfast(function, effects)
    if name == 'f32bits':
        from .f32bits import f32bits
        return f32bits(function, effects)
    if name == 'promote-state':
        from .promote_state import promote_state
        return promote_state(function, effects)
    if name == "promote":
        from .promote import promote
        return promote(function, effects)
    if name == "promote-selective":
        from .promote_selective import promote_selective
        return promote_selective(function, effects)
    if name == "cr":
        from .cr import promote_cr
        return promote_cr(function, effects)
    if name == "dcpromote":
        from .dcpromote import dcpromote
        return dcpromote(function, effects)
    raise ValueError(f"unknown candidate pass: {name}")


def validate_candidates(names):
    """Reject incompatible/repeated choices before emission can create output."""
    if any(name not in CANDIDATE_NAMES for name in names):
        raise ValueError('unknown candidate pass')
    state_passes = [name for name in names if name not in ('dcpromote', 'f32bits', 'fpfast', 'cprun', 'fpinline', 'schle')]
    # Value lowering and explicit system hooks consume the unpromoted IR.
    # Ordering fpinline after dcpromote used to pass validation, then fail
    # part way through a real image when the first promoted function appeared.
    order = {'fpfast': 0, 'fpinline': 1, 'schle': 2, 'dcpromote': 4, 'f32bits': 5, 'cprun': 6}
    ranks = [order.get(name, 3) for name in names]
    if len(set(names)) != len(names) or len(state_passes) > 1 or ranks != sorted(ranks):
        raise ValueError('only one candidate state pass is supported; order is fpfast, fpinline, schle, state, dcpromote, f32bits, cprun')
