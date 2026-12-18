# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""inline-kind: cg-inline sites whose kind disagrees with the core's replacement table -> retag + regate.

Signature: `/* cg-inline T=<T> ret=<R> kind=K */` followed by its gate
    if (__builtin_expect(!sagas_cg_inline || !ARR[(0x<T>u - DOLRECOMP_LOOKUP_BASE) >> 2] || ...)) { ctx->pc = 0x<T>u; return; }
where ARR is sagas_dc_allow for kind=gen and sagas_dc_leaf for kind=repl. The runtime fills sagas_dc_allow only for
generated functions that nothing replaces, and sagas_dc_leaf for every replacement except the bridge's yield
points (the tree's sagas_dc_leaf.c). So
  * kind=gen with T in the core's replacement table (tools/cg's list was older than the core: the GXSetArray bug,
    CG15_CONTENTS.md) never passes: every call and return goes through the dispatcher;
  * kind=repl with T not in the table never passes either.
Transform: the comment's kind and the gate array are set to what the table says (only those two tokens change).
A T that is a yield point is reported, not changed (its leaf byte is 0: the site must leave, by design).

Exactness: the inlined body is not touched; it is the generated code of T, which is what the dispatcher runs
for T when it is generated, and, for a replacement, the code the matched-C replacement is byte-exact with
(the same premise as every kind=repl site inline.py emits). Before: the gate never passed, so the site left
with pc = T, lr = R, the dispatcher ran T and resumed the caller at R. After: when the byte the runtime sets
for T is 1 (and depth/budget allow, unchanged) the body runs in place with the same downcount protocol as a
dispatcher-side direct call; otherwise the site leaves exactly as before. Timing only: no dispatcher visit.
Difftest can't see this with a plain SRC/DST compare (SRC leaves the function), so the pipeline gates it with
the dispatcher model: both sides mark the gate's exit (dt_icall_mark(T, R)) and the harness plays the
dispatcher's DC protocol with T's real generated function (--real-callees), then re-enters the caller at R.
"""
import re

from ..tree import INLINE

NAME = 'inline-kind'
GATE = re.compile(r'^(    if \(__builtin_expect\(!sagas_cg_inline \|\| !)(sagas_dc_allow|sagas_dc_leaf)(\[\(0x([0-9A-F]{8})u - DOLRECOMP_LOOKUP_BASE\) >> 2\] .*\{ ctx->pc = 0x\4u; .*return; .*/\* cg-cold \*/ \})$')
ARR = {'gen': 'sagas_dc_allow', 'repl': 'sagas_dc_leaf'}


def sites(lines):
    """[(comment line index, gate line index, T, R, kind, array)]"""
    out = []
    for i, l in enumerate(lines):
        m = INLINE.search(l)
        if not m:
            continue
        for q in range(i + 1, min(i + 4, len(lines))):
            g = GATE.match(lines[q])
            if g and g.group(4) == m.group(1):
                out.append((i, q, int(m.group(1), 16), int(m.group(2), 16), m.group(3), g.group(2)))
                break
    return out


def transform_text(text, repl, yields):
    if 'cg-inline' not in text or not repl:
        return text, []
    lines = text.split('\n')
    recs = []
    for ci, gi, T, R, kind, arr in sites(lines):
        want = 'repl' if T in repl else 'gen'
        rec = {'site': '%08X' % (R - 4), 'target': '%08X' % T, 'ret': '%08X' % R, 'kind': kind, 'gate': arr}
        if kind == want and arr == ARR[want]:
            continue
        if T in yields:
            rec.update(status='skipped', why='target is a bridge yield point (leaf byte 0 by design)')
            recs.append(rec)
            continue
        lines[ci] = lines[ci].replace('kind=%s */' % kind, 'kind=%s */' % want)
        lines[gi] = GATE.sub(lambda g: g.group(1) + ARR[want] + g.group(3), lines[gi])
        rec.update(status='applied', new_kind=want, new_gate=ARR[want])
        recs.append(rec)
    return '\n'.join(lines), recs


def dt_mark(text):
    """difftest dispatcher model: every cg-inline gate exit marks (T, R) so --dispatcher-model plays the
    dispatcher's DC protocol (run T, come back to R) for it. Used on difftest copies only."""
    lines = text.split('\n')
    for ci, gi, T, R, kind, arr in sites(lines):
        l = lines[gi]
        k = l.rindex('return;')
        lines[gi] = l[:k] + 'dt_icall_mark(0x%08Xu, 0x%08Xu); ' % (T, R) + l[k:]
    return '\n'.join(lines)
