#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Batch proven gather-pipe stores after regalloc/cr0. Usage: gpbatch.py FUNCS_DIR.

Only local, straight-line constant propagation is used. Referenced labels, unknown
C, calls, memory operations and FP guards end runs. Unreferenced guest-PC labels
have no incoming edges and are removed *only inside a selected run*; every actual
basic-block entry stays outside it. Original (_orig) functions are untouched.
psq_st is deliberately left alone. No helpers/header edits are needed: memcpy
and PPC_BE* are supplied by cpu.h.
--report writes site details; --gcov-index optionally adds profile weights.
"""
import argparse
import json
import re
from pathlib import Path

COMMENT = re.compile(r'    // ([0-9A-F]{8}): (\S+)[^\n]*\n')
FUNCTION = re.compile(r'^(?:static (?:__attribute__\(\([^\n]*?\)\) )?)?void ((?:func|loop)_\w+)\(CPUState\* (?:restrict )?ctx\) \{\n', re.M)
LABEL = re.compile(r'^label_[0-9A-F]+:$')
STORE = re.compile(r'(?P<head>    // (?P<pc>[0-9A-F]{8}): [^\n]*\n    \{\n'
                   r'        u32 ea = (?P<base>r_G\d+) \+ \(u32\)\(s32\)\((?P<disp>-?\d+)\);\n)'
                   r'        mem_write(?P<bits>8|16|32|64)\(ctx, ea, (?P<value>[^;\n]+)\);\n    \}\n\Z')
# Whitelist expressions, not arbitrary calls (even calls without ctx can alter GP).
CALL = re.compile(r'\b([A-Za-z_]\w*)\s*\(')
PURE_CALLS = {'dolrecomp_f32_to_bits', 'dolrecomp_f64_to_bits', 'dolrecomp_rotl32'}
MEM_CALLS = {'mem_read8', 'mem_read16', 'mem_read32', 'mem_read64',
             'mem_write8', 'mem_write16', 'mem_write32', 'mem_write64', 'sagas_f32_from_bits'}
PURE_MN = {'li', 'lis', 'addi', 'addis', 'ori', 'oris', 'or', 'mr', 'nop',
           'rlwinm', 'rlwimi', 'slw', 'srw', 'sraw', 'srawi', 'and', 'andc',
           'xor', 'xori', 'xoris', 'nor', 'andi.', 'andis.', 'add', 'subf',
           'subfic', 'addic', 'addic.', 'mulli', 'mullw', 'extsh', 'extsb', 'neg', 'cntlzw'}
ASSIGN = re.compile(r'\b(r_G\d+)\s*=(?!=)')
LIS = re.compile(r'\s*(r_G\d+) = \(\(u32\)\(s32\)\((-?\d+)\) << 16\);\s*\Z')
LI = re.compile(r'\s*(r_G\d+) = \(u32\)\(s32\)\((-?\d+)\);\s*\Z')
ADDI = re.compile(r'\s*(r_G\d+) = (r_G\d+) \+ \(u32\)\(s32\)\((-?\d+)\);\s*\Z')
ORI = re.compile(r'\s*(r_G\d+) = (r_G\d+) \| (0x[0-9A-Fa-f]+|\d+)u?;\s*\Z')
COPY = re.compile(r'\s*(r_G\d+) = (r_G\d+) \| \2;\s*\Z')


def pure_expr(s):
    # In particular, a value must not read sagas_gp_n or the GP buffer: batching
    # intentionally delays committing n. Accept only generated register values,
    # scalar casts/literals and the original side-effect-free conversions.
    if set(CALL.findall(s)) - PURE_CALLS or re.search(r'(?:\+\+|--|=(?!=)|&\s*r_)', s):
        return False
    tokens = set(re.findall(r'\b[A-Za-z_]\w*\b', re.sub(r'\b(?:0x[0-9A-Fa-f]+|[0-9]+)[uUlL]*\b', '', s)))
    return all(t in PURE_CALLS or t in {'u8', 'u16', 'u32', 'u64', 's32', 'f32', 'f64', 'ctx', 'gpr', 'fpr', 'ps1'}
               or re.fullmatch(r'r_(?:[GFP]\d+|CR0?|XER)', t) for t in tokens)


def pure_alu(mn, code):
    """Only local integer expressions/control from known ALU instructions.

    No memory, CPUState access, pointer escape, helpers with side effects or
    transfers out of the instruction. Internal if/while (CR bits, cntlzw) are
    retained verbatim in both arms.
    """
    if mn not in PURE_MN or re.search(r'[\[\]]|\b(?:ctx|goto|return|volatile)\b', code):
        return False
    if set(CALL.findall(code)) - PURE_CALLS - {'if', 'while'}:
        return False
    if re.search(r'&\s*r_', code):
        return False
    locals_ = set(re.findall(r'\b(?:u32|s32|u64|s64|bool)\s+(\w+)', code))
    # Remove integer literals before extracting C identifiers (0x...u).
    tokens = set(re.findall(r'\b[A-Za-z_]\w*\b', re.sub(r'\b(?:0x[0-9A-Fa-f]+|[0-9]+)[uUlL]*\b', '', code)))
    return all(t in locals_ or t in PURE_CALLS or t in {'u32', 's32', 'u64', 's64', 'bool', 'true', 'false', 'if', 'while'}
               or re.fullmatch(r'r_(?:G\d+|CR0?|XER)', t) for t in tokens)


def unit(lines, i):
    """One generated guest instruction, excluding the following label/glue."""
    if not COMMENT.fullmatch(lines[i]) or i + 1 == len(lines):
        return None
    j = i + 1
    if lines[j].strip() == '{':
        depth = 0
        while j < len(lines):
            depth += lines[j].count('{') - lines[j].count('}')
            j += 1
            if depth == 0:
                return j
        return None
    if re.fullmatch(r'    r_G\d+ = [^;\n]+;\n', lines[j]):
        return j + 1
    return None


def propagate(code, known):
    code = code.strip().strip('{}').strip()
    old = known.copy()
    for reg in ASSIGN.findall(code):
        known.pop(reg, None)
    for pat, calc in ((LIS, lambda m: int(m[2]) << 16),
                      (LI, lambda m: int(m[2])),
                      (ADDI, lambda m: old[m[2]] + int(m[3])),
                      (ORI, lambda m: old[m[2]] | int(m[3], 0)),
                      (COPY, lambda m: old[m[2]])):
        m = pat.fullmatch(code)
        if m:
            try:
                known[m[1]] = calc(m) & 0xffffffff
            except KeyError:
                pass
            return


def transform_function(text, fn):
    lines = text.splitlines(keepends=True)
    targets = set(re.findall(r'\bgoto (label_[0-9A-F]+)\s*;', text))
    out, pending, sites = [], [], []
    known = {}

    def flush():
        nonlocal pending
        stores = [(k, m) for k, (s, m) in enumerate(pending) if m]
        if len(stores) < 2:
            out.extend(s for s, _ in pending)
        else:
            # Leave trailing non-store effects outside the run.
            end = stores[-1][0] + 1
            seq = pending[:end]
            total = sum(int(m['bits']) // 8 for _, m in stores)
            assert total <= 4096
            out.append('    /* gpbatch: %d stores, %d bytes */\n' % (len(stores), total))
            out.append('    if (sagas_gp_direct && sagas_gp_n <= SAGAS_GP_CAP - %du) {\n' % total)
            out.append('        unsigned char *const cg_gp_dst = sagas_gp_buf + sagas_gp_n;\n')
            offset = 0
            for s, m in seq:
                # Non-target labels have no inbound edges. Do not duplicate them.
                s = re.sub(r'^label_[0-9A-F]+:\n', '', s, flags=re.M)
                if m:
                    bits = int(m['bits']); n = bits // 8
                    value = '(u%d)(%s)' % (bits, m['value'])
                    if bits != 8:
                        value = 'PPC_BE%d(%s)' % (bits, value)
                    # Format independently: values can contain percent operators.
                    replacement = ('        const u%d cg_gp_value = %s;\n' % (bits, value)
                                   + '        memcpy(cg_gp_dst + %du, &cg_gp_value, %du);' % (offset, n))
                    s = re.sub(r'        mem_write(?:8|16|32|64)\(ctx, ea, [^;\n]+\);', lambda _: replacement, s)
                    offset += n
                out.append(''.join('    ' + l if l.strip() else l for l in s.splitlines(keepends=True)))
            out.append('        sagas_gp_n += %du;\n    } else {\n' % total)
            for s, _ in seq:
                s = re.sub(r'^label_[0-9A-F]+:\n', '', s, flags=re.M)
                out.append(''.join('    ' + l if l.strip() else l for l in s.splitlines(keepends=True)))
            out.append('    }\n')
            out.extend(s for s, _ in pending[end:])
            sites.append({'function': fn, 'pcs': [m['pc'] for _, m in stores], 'bytes': total})
        pending = []

    i = 0
    while i < len(lines):
        l = lines[i]; stripped = l.strip()
        if LABEL.fullmatch(stripped):
            if stripped[:-1] in targets:
                flush(); known.clear(); out.append(l)
            elif pending:
                pending.append((l, None))
            else:
                out.append(l)
            i += 1; continue
        j = unit(lines, i)
        if j is not None:
            s = ''.join(lines[i:j]); cm = COMMENT.match(s)
            m = STORE.fullmatch(s)
            if m and m['base'] in known and pure_expr(m['value']):
                ea = (known[m['base']] + int(m['disp'])) & 0xffffffff
                if ea & 0x0ffff000 == 0x0c008000:
                    if sum(int(x['bits']) // 8 for _, x in pending if x) + int(m['bits']) // 8 > 4096:
                        flush()
                    pending.append((s, m)); i = j; continue
            code = s[cm.end():]
            if pure_alu(cm[2], code):
                propagate(code, known)
                if pending: pending.append((s, None))
                else: out.append(s)
            else:
                flush()
                # End the run at any memory operation or unsupported arithmetic,
                # but preserve constants in other C locals when no barrier can
                # change control flow or access a local by address.
                calls = set(CALL.findall(code)) - PURE_CALLS - MEM_CALLS - {'if', 'while', 'for'}
                if (calls or cm[2].startswith('b')
                        or re.search(r'\b(?:goto|return)\b|&r_G|r_G\d+\s*(?:\+\+|--|[+*/|&^-]=)', code)):
                    known.clear()
                else:
                    for reg in ASSIGN.findall(code): known.pop(reg, None)
                out.append(s)
            i = j; continue
        # Whitespace and bookkeeping cannot observe GP or change the local base.
        if not stripped or re.fullmatch(r'ctx->(?:pc = 0x[0-9A-F]+u|downcount -= \d+);', stripped):
            if pending: pending.append((l, None))
            else: out.append(l)
        else:
            flush(); known.clear(); out.append(l)
        i += 1
    flush()
    return ''.join(out), sites


def transform(text):
    if '/* gpbatch:' in text:
        return text, []  # idempotent, do not accidentally batch the fallback
    matches = list(FUNCTION.finditer(text)); sites = []
    for m in reversed(matches):
        if m[1].endswith('_orig'):
            continue
        end = text.index('\n}', m.end()) + 2
        new, found = transform_function(text[m.end():end-1], m[1])
        text = text[:m.end()] + new + text[end-1:]
        sites[:0] = found
    return text, sites


def _gpbatch_one(path):
    before = path.read_text(); after, sites = transform(before)
    if sites:
        path.write_text(after)
        return path.stem, sites
    return None


def main():
    import sys
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import par
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('funcs', type=Path)
    ap.add_argument('--report', type=Path)
    ap.add_argument('--gcov-index', type=Path)
    a = ap.parse_args(); changed = {}; weights = {}
    if not a.funcs.is_dir(): ap.error('FUNCS_DIR must be an existing directory')
    index = json.loads(a.gcov_index.read_text()) if a.gcov_index else {}
    for res in par.par_map(_gpbatch_one, sorted(a.funcs.glob('func_*.c'))):
        if res is not None:
            changed[res[0]] = res[1]
    if a.gcov_index:
        # Read only changed functions' profile data. Never import/write in the
        # profile directories; a missing profile is unknown rather than zero.
        for name in changed:
            fn = name[5:]
            if fn not in index: continue
            pc = None
            for line in Path(index[fn]).read_text(errors='replace').splitlines():
                p = line.split(':', 2)
                if len(p) != 3: continue
                cm = re.match(r'    // ([0-9A-F]{8}):', p[2])
                if cm: pc = cm[1]; continue
                count = p[0].strip().rstrip('*')
                if pc and count not in ('-', ''):
                    weights[(fn, pc)] = int(count) if count.isdigit() else 0
                    pc = None
    for name, sites in changed.items():
        for site in sites:
            site['profiled_stores'] = sum((name[5:], pc) in weights for pc in site['pcs'])
            site['dynamic_stores'] = sum(weights.get((name[5:], pc), 0) for pc in site['pcs'])
    report = {'sites': sum(map(len, changed.values())), 'functions': len(changed),
              'stores': sum(len(s['pcs']) for ss in changed.values() for s in ss),
              'profiled_stores': sum(s['profiled_stores'] for ss in changed.values() for s in ss),
              'dynamic_stores': sum(s['dynamic_stores'] for ss in changed.values() for s in ss),
              'changed': changed}
    if a.report: a.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({k:v for k,v in report.items() if k != 'changed'}))


if __name__ == '__main__':
    main()
