#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import json, os, re, shutil, subprocess, sys
from collections import Counter
from pathlib import Path
SRC, DST = map(Path, sys.argv[1:3])
_CFG = json.load(open(os.environ['NIMBUS_DGX_CONFIG']))
GAME = True
def rewrite(p, text):  # tree files are hard links into the parent tree: never write through them
    os.unlink(p); p.write_text(text, errors='surrogateescape')
# ---- 1. the tree: hard-link copy, unity repointed ----
subprocess.run(['cp', '-al', str(SRC), str(DST)], check=True)
for b in sorted((DST / 'unity').glob('*.c')):
    t = b.read_text(errors='surrogateescape')
    u = t
    u = u.replace(str(SRC), str(DST))
    if u != t: rewrite(b, u)

# ---- 2. funcs/sagas_dc.h: two verdicts per indirect-call site ----
h = DST / 'funcs/sagas_dc.h'; hs = h.read_text()
old_t = 'typedef struct { u32 t; void (*f)(CPUState*); u32 ver; u32 h; } cp_ic_t;   /* dc-site: + the verdict (ver, h) for t */\n'
new_t = ('typedef struct { u32 t; void (*f)(CPUState*); u32 ver; u32 h; u32 t2; u32 h2; void (*f2)(CPUState*); } cp_ic_t;   '
         '/* dc-site: + the verdict (ver, h) for t; Nimbus dl3: a second target (t2, h2, f2) under the same ver */\n')
assert hs.count(old_t) == 1
hs = hs.replace(old_t, new_t)
old_m = '''    if (__builtin_expect(ic->t != target || ic->ver != sagas_dc_ver, 0)) {   /* dc-site: the tables once per target per site */
        if (sagas_dc_allow[w]) { ic->h = SDC_GEN << 16; (void)cp_icall_miss(target, ic); }   /* sets ic->t and ic->f */'''
new_m = '''    if (__builtin_expect(ic->t != target || ic->ver != sagas_dc_ver, 0)) {   /* dc-site: the tables once per target per site */
      /* Nimbus dl3: polymorphic sites keep two targets' verdicts (the same pure function of target and tables, made
         under the same ver); the one in use comes first */
      if (ic->ver == sagas_dc_ver && ic->t2 == target) {
        const u32 h2 = ic->h2; void (*f2)(CPUState*) = ic->f2;
        ic->t2 = ic->t; ic->h2 = ic->h; ic->f2 = ic->f;
        ic->t = target; ic->h = h2; ic->f = f2;
      } else {
        if (ic->ver == sagas_dc_ver) { ic->t2 = ic->t; ic->h2 = ic->h; ic->f2 = ic->f; } else ic->t2 = 0u;   /* 0: no target */
        if (sagas_dc_allow[w]) { ic->h = SDC_GEN << 16; (void)cp_icall_miss(target, ic); }   /* sets ic->t and ic->f */'''
assert hs.count(old_m) == 1
hs = hs.replace(old_m, new_m)
old_e = '''            else ic->h = SDC_NONE << 16;
        }
        ic->ver = sagas_dc_ver;
    }'''
new_e = '''            else ic->h = SDC_NONE << 16;
        }
      }
        ic->ver = sagas_dc_ver;
    }'''
assert hs.count(old_e) == 1
hs = hs.replace(old_e, new_e)
rewrite(h, hs)
man = json.loads((SRC / 'MANIFEST.json').read_text())
man['c18i'] = dict(indirect_targets=2)
mp = DST / 'MANIFEST.json'
if mp.exists(): os.unlink(mp)
mp.write_text(json.dumps(man, indent=1) + '\n')
