# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""MMIO-first pass: in the functions listed in a fault profile (SAGAS_FM_DIAG gameplay run; functions that
reach hardware registers through pointers), guest memory accesses use the header's mem_*_io accessors,
which check the hardware region first instead of faulting under fastmem. Every other function keeps the
one-instruction fastmem access. Whole files are rewritten (their loop_ helpers and cold copies too).
usage: mmiofirst.py FUNCS_DIR PROFILE.txt   (in place; after regalloc and the other passes)"""
import os, re, sys
d, prof = sys.argv[1], sys.argv[2]
names = [l.split()[0] for l in open(prof) if l.strip() and not l.startswith('#')]
pat = re.compile(r'\b(?:mem|cg_inl)_(read|write)(8|16|32|64)\(')
n = sites = 0
# a function may live in another function's file: find the file that defines it
where = {}
for f in os.listdir(d):
    if f.startswith('func_') and f.endswith('.c'):
        for m in re.finditer(r'^(?:static )?void (?:func|loop)_([0-9A-F]{8})\(CPUState', open(os.path.join(d, f)).read(), re.M):
            where.setdefault('func_' + m.group(1), f)   # the profile names loop_X helpers func_X
files = sorted({where[n] for n in names if n in where})
missing = [n for n in names if n not in where]
if missing: print('mmiofirst: not found:', ' '.join(missing))
for f in files:
    p = os.path.join(d, f)
    s = open(p).read()
    out, k = [], 0
    for line in s.split('\n'):
        if 'static inline' in line and ('cg_inl_' in line or 'mem_' in line):
            out.append(line); continue   # helper definitions stay as they are
        line, c = pat.subn(lambda m: 'mem_%s%s_io(' % (m.group(1), m.group(2)), line)
        out.append(line); k += c
    s2 = '\n'.join(out)
    if s2 != s:
        open(p, 'w').write(s2); n += 1; sites += k
print('mmiofirst: %d files, %d accesses' % (n, sites))
