# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""sagas_only.py: remove the Sagas-only pieces from a Sagas tree's runtime files (funcs/sagas_dc.h, funcs/sagas_dc_leaf.c)
so that a Sagas edit between two of its trees (old -> new) can be merged onto another game's files (git merge-file).

Sagas-only (matched C that only Sagas has):
  sagas_dc.h       the RenderState__Change no-op (cg15: sagas_rsc_noop over hy_80240FFC, record 0x803B1848) and every
                   line that calls it; the two weak declarations it carried (hy_fn_table, hy_depth) stay, later code uses them
  sagas_dc_leaf.c  C18B's direct call of sqrtf's matched C (hy_8015FA78) in sagas_dc_hy_call: back to the table call
Everything else in these files is the shared runtime. strip() fails if a piece it knows is half there.
"""
import re

RSC_START = '/* core-opt cg15 (Nimbus rsc_80240FFC)'
RSC_END = '/* core-opt cg15 (Opus): Matrix__Copy4x4'
HY_NEW = ('    /* C18B: sqrtf (hy_fn_table\'s entry for 0x8015FA78) by name, so it can be inlined here */\n'
          '    int ran = (target == 0x8015FA78u ? hy_8015FA78(ctx) : hy_fn_table[(h & 0x7FFFu) - 1](ctx)) || sagas_dispatch(ctx, target);\n')
HY_OLD = '    int ran = hy_fn_table[(h & 0x7FFFu) - 1](ctx) || sagas_dispatch(ctx, target);\n'
HY_DECL = 'int hy_8015FA78(CPUState* ctx);  /* sqrtf, matched C */\n'
KEEP = ('extern int (*const hy_fn_table[])(CPUState*) __attribute__((weak));\n', 'extern int hy_depth __attribute__((weak));\n')
KEEP_TXT = ('/* (cg15: declared with the RenderState__Change no-op, which is Sagas matched C and left out here; the code below\n'
            '   uses them) */\n' + ''.join(KEEP))


def strip(text, name):
    if name == 'sagas_dc.h':
        if RSC_START in text:
            a = text.index(RSC_START); b = text.index(RSC_END)
            assert a < b, 'rsc block order'
            for k in KEEP:   # declarations the shared code after the block uses
                assert text[a:b].count(k) == 1, k
            text = text[:a] + KEEP_TXT + text[b:]
        text = ''.join(l for l in text.splitlines(True) if 'sagas_rsc_noop(' not in l)
        assert '80240FFC' not in text and 'rsc_noop' not in text, 'RenderState pieces left'
    elif name == 'sagas_dc_leaf.c':
        if HY_NEW in text:
            text = text.replace(HY_NEW, HY_OLD).replace(HY_DECL, '')
        assert '8015FA78' not in text, 'sqrtf pieces left'
    return text
