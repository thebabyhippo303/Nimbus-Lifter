#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""CR0 split pass (from the int lens prototype cgopp/int/proto.py, mode c): in regalloc'd functions
CR field 0 lives in its own local r_CR0, so record forms and cmp+bc on cr0 are a register write and a
bit test instead of a read-modify-write of the whole CR word. The three compare-bit ifs become
branch-free. Invariant wherever r_CR is valid: CR == (r_CR & 0x0FFFFFFF) | (r_CR0 << 28).
Leaves func_X_orig copies alone.  usage: cr0.py FUNCS_DIR   (in place)"""
import os, re, sys
FULL = '((r_CR & 0x0FFFFFFFu) | (r_CR0 << 28))'
BR3 = [(re.compile(r'^(\s*)if \((\w+) < (\w+)\)\s+cr_bits \|= 0x8u;$'), 'lt'),
       (re.compile(r'^(\s*)if \((\w+) > (\w+)\)\s+cr_bits \|= 0x4u;$'), 'gt'),
       (re.compile(r'^(\s*)if \((\w+) == (\w+)\)\s+cr_bits \|= 0x2u;$'), 'eq')]
SAFE = {'mem_read8', 'mem_read16', 'mem_read32', 'mem_read64', 'mem_write8', 'mem_write16', 'mem_write32',
        'mem_write64', 'ppc_fp_available_inline', 'cg_fadds', 'cg_fsubs', 'cg_fmuls', 'cg_fma', 'sagas_f32_from_bits'}
CALL = re.compile(r'\b([A-Za-z_]\w*)\(ctx\b')
def cr_line(l):
    s = l.strip()
    if s == 'u32 cr_bits = 0;': return l
    m = re.match(r'^(\s*)r_CR = \(r_CR & (?:~\(0xFu << 28\)|0x0FFFFFFFu)\) \| \(cr_bits << 28\);$', l)
    if m: return m.group(1) + 'r_CR0 = cr_bits;'
    def bc(m):
        v = int(m.group(1), 16)
        return '(r_CR0 & 0x%Xu)' % (v >> 28) if v & 0xF0000000 and not v & 0x0FFFFFFF else '(%s & 0x%08Xu)' % (FULL, v)
    l = re.sub(r'\(r_CR & 0x([0-9A-F]{8})u\)', bc, l)
    # whole-register loads / stores (regalloc glue)
    l = l.replace('ctx->cr = r_CR;', 'ctx->cr = %s;' % FULL)
    l = re.sub(r'\br_CR = ctx->cr;', 'r_CR = ctx->cr; r_CR0 = r_CR >> 28;', l)
    if 'r_CR' in l.replace('r_CR0', '') and not re.search(r'r_CR = ctx->cr; r_CR0', l) and 'ctx->cr = ((r_CR' not in l:
        m = re.match(r'^(\s*)r_CR = (.*);$', l)
        if m:
            rhs = re.sub(r'\br_CR\b', FULL, m.group(2))
            return '%sr_CR = %s; r_CR0 = r_CR >> 28;' % (m.group(1), rhs)
        l = re.sub(r'\br_CR\b(?!0)', FULL, l)
    return l
def branchfree(lines):
    out = []; i = 0
    while i < len(lines):
        ms = [BR3[k][0].match(lines[i + k]) if i + k < len(lines) else None for k in range(3)]
        if all(ms) and len({(m.group(2), m.group(3)) for m in ms}) == 1 and out and out[-1].strip() == 'u32 cr_bits = 0;':
            ind, a, b = ms[0].group(1), ms[0].group(2), ms[0].group(3)
            out.append('%scr_bits = ((u32)(%s < %s) << 3) | ((u32)(%s > %s) << 2) | ((u32)(%s == %s) << 1);' % (ind, a, b, a, b, a, b))
            i += 3; continue
        out.append(lines[i]); i += 1
    return out

def process(path):
    s = open(path).read().split('\n')
    out = []; in_fn = False
    for l in s:
        if re.match(r'^(static )?(__attribute__\(\([^)]*\)\) )?void ((?:func|loop)_\w+)\(CPUState\* ctx\) \{$', l):
            in_fn = '_orig' not in l
            out.append(l); continue
        if l == '}':
            in_fn = False; out.append(l); continue
        if in_fn and re.match(r'^    (u32|f64) r_', l) and 'u32 r_CR;' in l:
            l = l.replace('u32 r_CR;', 'u32 r_CR; u32 r_CR0;')
        elif in_fn and 'r_CR' in l:
            l = cr_line(l)
        out.append(l)
    open(path, 'w').write('\n'.join(branchfree(out)))

if __name__ == '__main__':
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import par
    d = sys.argv[1]
    paths = [os.path.join(d, f) for f in sorted(os.listdir(d)) if f.startswith('func_') and f.endswith('.c')]
    par.par_map(process, paths)
    print('cr0: processed %d files' % len(paths))
