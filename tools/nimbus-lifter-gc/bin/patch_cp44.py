#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Insert the sagas_cp44 fast path (sagas_dc.h) at every cg-inline Matrix__Copy4x4 (80158644) site of a tree.
Per site S the inlined body runs from label_S_80158644 to label_S_801586C8 (blr). Lifted per site, exactly as the
inlined code uses them: the r4 / r3 expressions, the `or r9,r3,r3` statement, and the lvalues of the last two lfs
(f13 <- 56(r4), f0 <- 60(r4); fpr and ps1). The body must be one block (a single `downcount -= 34`).
usage: patch_cp44.py FUNCS_DIR [--apply]"""
import re, sys, os, glob
d = sys.argv[1]; apply = '--apply' in sys.argv
tot = skipped = 0
for path in sorted(glob.glob(os.path.join(d, 'func_*.c'))):
    s = open(path).read()
    if 'cg-inline T=80158644' not in s: continue
    out = []; pos = 0; n = 0
    for m in re.finditer(r'^label_([0-9A-F]{8})_80158644:\n', s, re.M):
        S = m.group(1)
        end = s.index('label_%s_801586C8:' % S, m.end())
        body = s[m.end():end]
        def one(pat, what):
            r = re.findall(pat, body, re.M)
            if len(r) != 1: raise ValueError('%s: %s x%d' % (S, what, len(r)))
            return r[0]
        try:
            if len(re.findall(r'downcount -= ', body)) != 1 or 'ctx->downcount -= 34;' not in body: raise ValueError(S + ': not one 34-cycle block')
            src = one(r'// 80158644: lfs     f13, 0\(r4\)\n.*?\n    \{\n        u32 ea = (.+?) \+ \(u32\)\(s32\)\(0\);', 'src')
            orst = one(r'// 80158648: or   r9, r3, r3\n    \{\n        (.+? = (.+?) \| \2;)\n', 'or')
            r3 = orst[1]; orstmt = orst[0]
            f13 = one(r'// 801586B8: lfs     f13, 56\(r4\)\n.*?\n    \{\n.*?\n.*?\n        (.+?) = value;\n        (.+?) = value;\n', 'f13')
            f0 = one(r'// 801586C0: lfs     f0, 60\(r4\)\n.*?\n    \{\n.*?\n.*?\n        (.+?) = value;\n        (.+?) = value;\n', 'f0')
        except ValueError as e:
            print('SKIP', os.path.basename(path), e); skipped += 1; continue
        anchor = body.index('ctx->downcount -= 34;\n') + len('ctx->downcount -= 34;\n')
        ins = ('    { u32 cp44_w14, cp44_w15; if (sagas_cp44(ctx, %s, %s, &cp44_w14, &cp44_w15)) { %s %s = %s = sagas_f32_from_bits(cp44_w14); '
               '%s = %s = sagas_f32_from_bits(cp44_w15); goto label_%s_801586C8; } }  /* cg15 Opus: Matrix__Copy4x4 fast path */\n'
               % (src, r3, orstmt, f13[0], f13[1], f0[0], f0[1], S))
        out.append(s[pos:m.end() + anchor]); out.append(ins); pos = m.end() + anchor; n += 1
    out.append(s[pos:])
    if n:
        tot += n; print(os.path.basename(path), n, 'sites')
        if apply: open(path, 'w').write(''.join(out))
print('patched', tot, 'skipped', skipped, '(applied)' if apply else '(dry run)')
