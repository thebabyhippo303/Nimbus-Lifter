# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Idiom registry: signature + transform + exactness note per idiom.

Each idiom is an Idiom(name, prefilter, apply, ...) entry. apply(text, fname, ctx) returns (new_text, records);
records with status 'applied' are changes, others are reports. ctx carries the core's own tables:
  ctx['repl']    set of replacement addresses (core sources replacements.c)
  ctx['yields']  set of bridge yield points (tree runtime sagas_dc_leaf.c)
  ctx['hook']    name of the system-call HLE hook pointer
To add an idiom: write a module with NAME, a module docstring stating signature / transform / exactness, and
transform_text(); register it below with a cheap prefilter (substring every candidate file contains) and,
if plain SRC/DST difftest cannot observe it, a dt_model(text) that both difftest copies get.
Order matters: idioms run in registry order on the same text.
"""
from . import copyrun, fpinline, inlinekind, mmioio, schle


class Idiom:
    def __init__(self, name, prefilter, apply, doc, needs=(), header=False, dt_model=None, extra=None):
        self.name = name
        self.prefilter = prefilter      # all of these substrings must occur in the file
        self.apply = apply              # (text, fname, ctx) -> (text, recs)
        self.doc = doc
        self.needs = needs              # ctx keys that must be non-empty for the idiom to run
        self.header = header            # changed files need gcopt_rt.h
        self.dt_model = dt_model        # difftest-copy instrumentation (both sides) or None
        self.extra = extra              # (dst_funcs, dst_unity, ctx) -> note, run once when the idiom applied


REGISTRY = [
    Idiom(inlinekind.NAME, ('cg-inline',),
          lambda t, f, c: inlinekind.transform_text(t, c['repl'], c['yields']),
          inlinekind.__doc__, needs=('repl',), dt_model=inlinekind.dt_mark),
    Idiom(schle.NAME, (': sc',),
          lambda t, f, c: schle.transform_text(t, f, c['hook']),
          schle.__doc__, extra=lambda d, u, c: schle.ensure_definition(d, u, c['hook'])),
    Idiom(copyrun.NAME, ('lfs ', 'stfs '),
          lambda t, f, c: copyrun.transform_text(t),
          copyrun.__doc__, header=True),
    Idiom(fpinline.NAME, ('ppc_f',),
          lambda t, f, c: fpinline.transform_text(t),
          fpinline.__doc__),
    Idiom(mmioio.NAME, ('mem_',),
          lambda t, f, c: mmioio.transform_text(t, f, c['io_funcs']),
          mmioio.__doc__, needs=('io_funcs',)),
]

# Hooks for the next idioms (signature sketches; not implemented):
#   gx-loader   GXLoadPosMtxImm-style fixed-size gather-pipe writes -> batched GP copy (gpbatch.py covers some)
#   noop-call   RenderState__Change-style setters that usually change nothing -> precondition-checked no-op
#               (needs the callee's state record layout: per-game, Nimbus rsc_80240FFC is the template)
#   psq-copy    psq_l/psq_st pairs with GQR type 0 (float) -> 8-byte copies (needs a GQR precondition)


def by_name(names):
    if not names or names == ['all']:
        return list(REGISTRY)
    want = set(names)
    out = [i for i in REGISTRY if i.name in want]
    missing = want - {i.name for i in out}
    if missing:
        raise SystemExit('unknown idiom(s): %s (have %s)' % (', '.join(sorted(missing)), ', '.join(i.name for i in REGISTRY)))
    return out
