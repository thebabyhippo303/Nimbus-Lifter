#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Leaf inlining pre-pass for the Sagas code generator (WP2).

usage: inline.py SRC_FUNCS DST_FUNCS
       inline.py --selftest

Pastes small loop-free leaf callees at `bl T` sites so regalloc.py can keep the
caller's guest registers in C locals across the call. Observable behaviour matches
sagas_dc_try, including the downcount swap (strict helper logs compare the
mid-body counter) and ctx->pc on the successful return.
"""
import collections, json, os, re, shutil, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ir
import chaincfg   # kit: per-game call data, yield points and checks (chaincfg.py)
import par

CALLS = chaincfg.CFG['calls_dir']
GCOV = os.path.join(CALLS, 'gcall/out')

INDIRECT = {'blrl', 'bctrl', 'bcctrl', 'bclrl', 'bctr', 'bcctr'}
# the same list loopbudget.py uses (chaincfg.py)
YIELD = {'%08X' % a for a in chaincfg.YIELD_INTS}
DC = re.compile(r'SAGAS_DC_TRY\(ctx, 0x([0-9A-F]+)u, func_[0-9A-F]+, 0x([0-9A-F]+)u\)')
BL_COMMENT = re.compile(r'^    // ([0-9A-F]{8}): bl(?:\s|$)')
HOT = 1_000_000
MAX_N = 40
SMALL_N = 16

REASONS = collections.Counter()


def norm(k):
    return k.upper().zfill(8) if len(k) <= 8 else k.upper()


def fn_addr(name):
    m = re.search(r'([0-9A-F]{8})$', name)
    return m.group(1) if m else None


def mark_pc(lines):
    """Keep the insn's ctx->pc pre under regalloc DROP_PC when a strict log can fire."""
    if not re.search(r'\b(?:mem_|ppc_)', '\n'.join(lines)):
        return lines
    i = len(lines)
    while i and lines[i - 1] == '':
        i -= 1
    return lines[:i] + ['    /* ctx->pc */'] + lines[i:]


def split_body(fn):
    """Label/pre/insn lines of a leaf, and the fall-off pc. None if the shape is not one we paste.

    DolRecomp's fall-off `ctx->pc = END` is a pre item (it matches ir.PRE), not a tail.
    """
    items = [it for it in fn.items if it.kind != 'switch']
    if not items:
        return None
    end = None
    last = items[-1]
    if last.kind == 'pre' and len(last.lines) == 1:
        m = re.fullmatch(r'    ctx->pc = 0x([0-9A-F]+)u;', last.lines[0])
        if m:
            end = m.group(1)
            items = items[:-1]
    elif last.kind == 'tail':
        saw_ret = False
        for l in last.lines:
            s = l.strip()
            if not s or s.startswith('//') or s.startswith('/*'):
                continue
            m = re.fullmatch(r'ctx->pc = 0x([0-9A-F]+)u;', s)
            if m and end is None:
                end = m.group(1)
                continue
            if s == 'return;' and end is not None and not saw_ret:
                saw_ret = True
                continue
            return None
        items = items[:-1]
    if end is None:
        return None
    lines = []
    n_blr = 0
    for it in items:
        if it.kind == 'insn':
            mn = it.text.split()[0] if it.text.split() else ''
            if mn.startswith('.') or mn == 'bl' or mn in INDIRECT:
                return None
            if mn in ('blr', 'bclr'):
                n_blr += 1
            if it.eff and (it.eff.barrier or 'LR' in it.eff.writes):
                return None
            lines.extend(mark_pc(it.lines))
        else:
            if it.eff and (it.eff.barrier or (it.eff.writes and 'LR' in it.eff.writes)):
                return None
            lines.extend(it.lines)
    if n_blr == 0:
        return None
    return lines, end, n_blr


def _blr_repl(ind, var, ret):
    return (
        'ctx->downcount += %s;\n'
        '%sif (target == 0x%su) {\n'
        '%s    ctx->pc = 0x%su;\n'
        '%s    if (ctx->exception || ctx->downcount <= -(s64)SAGAS_DC_BUDGET) return; /* cg-cold */\n'
        '%s    goto label_%s;\n'
        '%s}\n'
        '%sctx->pc = target;\n'
        '%sreturn; /* cg-cold */'
    ) % (var, ind, ret, ind, ret, ind, ind, ret, ind, ind, ind)


def transform_body(lines, callsite, ret, var):
    """Rename labels, restore downcount once on every taken blr/bclr, leave fallthrough relative."""
    text = '\n'.join(lines)
    text = re.sub(r'\blabel_([0-9A-F]{8})\b',
                  lambda m, c=callsite: 'label_%s_%s' % (c, m.group(1)), text)
    n_blr = len(re.findall(r'(?m)^    // [0-9A-F]{8}: (?:blr|bclr)\b', text))
    text = re.sub(r'\breturn;', '{ ctx->downcount += %s; return; }' % var, text)
    pat = re.compile(
        r'(?m)^([ \t]*)ctx->pc = target;\n[ \t]*\{ ctx->downcount \+= %s; return; \}' % re.escape(var))
    pat2 = re.compile(r'(?m)^([ \t]*)ctx->pc = target;\n[ \t]*goto return_dispatch_[0-9A-F]+;')

    def repl(m):
        return _blr_repl(m.group(1), var, ret)

    text, n1 = pat.subn(repl, text)
    text, n2 = pat2.subn(repl, text)
    if n_blr == 0 or n1 + n2 != n_blr:
        return None
    if 'return_dispatch_' in text:
        return None
    # a blr we failed to rewrite still has the wrapped return sitting on ctx->pc = target
    if re.search(r'ctx->pc = target;\n[ \t]*\{ ctx->downcount \+= %s; return; \}' % re.escape(var), text):
        return None
    return text.split('\n')


def prepare_callee(text, addr):
    """Return {addr,n,lines,end,repl} or None. `repl` is filled by the caller."""
    if 'DOLRECOMP_C_LOOP_CYCLE_BUDGET' in text:
        REASONS['loopbudget'] += 1
        return None
    if addr in YIELD:
        REASONS['yield'] += 1
        return None
    parts = ir.parse_file(text)
    fns = [p for p in parts if isinstance(p, ir.Function)]
    if any(f.name.startswith('loop_') for f in fns):
        REASONS['loop_fn'] += 1
        return None
    fn = next((f for f in fns if f.name == 'func_' + addr), None)
    if fn is None:
        REASONS['no_fn'] += 1
        return None
    label_pos = {}
    for i, it in enumerate(fn.items):
        if it.kind == 'label' and re.fullmatch(r'[0-9A-F]{8}', it.addr):
            label_pos[it.addr] = i
    for i, it in enumerate(fn.items):
        if not it.eff:
            continue
        for g in it.eff.gotos:
            m = re.fullmatch(r'label_([0-9A-F]{8})', g)
            if m and label_pos.get(m.group(1), 10**9) <= i:
                REASONS['backward'] += 1
                return None
    n = 0
    for it in fn.items:
        if it.kind != 'insn':
            continue
        mn = it.text.split()[0] if it.text.split() else ''
        if mn.startswith('.'):
            REASONS['dot'] += 1
            return None
        n += 1
    if n == 0 or n > MAX_N:
        REASONS['size'] += 1
        return None
    body = split_body(fn)
    if body is None:
        REASONS['shape'] += 1
        return None
    lines, end, n_blr = body
    if transform_body(lines, 'DEADBEEF', 'DEADBEEF', 'cg_dc_DEADBEEF') is None:
        REASONS['blr_shape'] += 1
        return None
    return {'addr': addr, 'n': n, 'lines': lines, 'end': end, 'n_blr': n_blr}


def expand_lines(cal, callsite, ret, kind):
    var = 'cg_dc_' + callsite
    body = transform_body(cal['lines'], callsite, ret, var)
    if body is None:
        return None
    addr = cal['addr']
    arr = 'sagas_dc_leaf' if kind == 'repl' else 'sagas_dc_allow'
    guard = [
        '    // %s: bl      0x%s' % (callsite, addr),
        '    /* cg-inline T=%s ret=%s kind=%s */' % (addr, ret, kind),
        '    ctx->lr = 0x%su;' % ret,
        '    if (__builtin_expect(!sagas_cg_inline || !%s[(0x%su - DOLRECOMP_LOOKUP_BASE) >> 2]'
        ' || sagas_dc_depth >= SAGAS_DC_MAX_DEPTH || ctx->downcount <= -(s64)SAGAS_DC_BUDGET, 0))'
        ' { ctx->pc = 0x%su; return; /* cg-cold */ }' % (arr, addr, addr),
        '    {',
        '    s64 %s = ctx->downcount;' % var,
        '    ctx->downcount = 0;',
        '',
    ]
    # `if (1) return` so scan_entries does not treat the fall-off pc as a new dispatch entry.
    # The block keeps cg_dc out of the caller's other entries (they jump to label_RET).
    tail = [
        '    ctx->downcount += %s;' % var,
        '    ctx->pc = 0x%su;' % cal['end'],
        '    if (1) return; /* cg-cold */',
        '    }',
        '',
    ]
    body = rename_mem(body)
    return guard + body + tail


# The inlined callee's memory accesses go through the header's own mem_* (the same code the callee
# runs when it is not inlined, incl. the VMEM/fastmem/gather-pipe fast paths of newer headers).
# The cg_inl_* names stay (ir.SAFE_CALLS lists them).
MEM_HELPERS = {}
for _w, _t in ((8, 'u8'), (16, 'u16'), (32, 'u32'), (64, 'u64')):
    MEM_HELPERS['cg_inl_read%d' % _w] = ('static inline __attribute__((always_inline)) %s cg_inl_read%d(CPUState* ctx, u32 addr) '
                                         '{ return mem_read%d(ctx, addr); }' % (_t, _w, _w))
    MEM_HELPERS['cg_inl_write%d' % _w] = ('static inline __attribute__((always_inline)) void cg_inl_write%d(CPUState* ctx, u32 addr, %s value) '
                                          '{ mem_write%d(ctx, addr, value); }' % (_w, _t, _w))


MEM_RENAME = {
    'mem_read8': 'cg_inl_read8', 'mem_read16': 'cg_inl_read16', 'mem_read32': 'cg_inl_read32',
    'mem_read64': 'cg_inl_read64', 'mem_write8': 'cg_inl_write8', 'mem_write16': 'cg_inl_write16',
    'mem_write32': 'cg_inl_write32', 'mem_write64': 'cg_inl_write64',
}


def rename_mem(lines):
    text = '\n'.join(lines)
    for old, new in MEM_RENAME.items():
        text = re.sub(r'\b%s\b' % old, new, text)
    return text.split('\n')


def add_mem_helpers(text):
    used = [k for k in MEM_HELPERS if re.search(r'\b%s\b' % k, text)]
    if not used:
        return text
    # guarded: the unity batches include many function files in one translation unit
    block = '\n'.join('#ifndef CG_INL_DEF_%s\n#define CG_INL_DEF_%s\n%s\n#endif' % (k, k, MEM_HELPERS[k]) for k in used)
    # after the includes, still outside any function, so ir.parse_file roundtrips it
    lines = text.split('\n')
    at = 0
    for i, l in enumerate(lines):
        if l.startswith('#include'):
            at = i + 1
    lines[at:at] = [''] + block.split('\n') + ['']
    return '\n'.join(lines)


def check_gotos(text):
    parts = ir.parse_file(text)
    if ir.emit_file(parts) != text:
        return 'roundtrip'
    for p in parts:
        if not isinstance(p, ir.Function):
            continue
        labels = set()
        for it in p.items:
            if it.kind == 'label':
                labels.add('label_' + it.addr)
            elif it.kind == 'tail':
                for l in it.lines:
                    m = re.match(r'^(return_dispatch_[0-9A-F]+):$', l)
                    if m:
                        labels.add(m.group(1))
        for it in p.items:
            if not it.eff:
                continue
            for g in it.eff.gotos:
                if g not in labels:
                    return 'missing %s in %s' % (g, p.name)
    return None


def load_gcov(gcov_dir):
    """Callsite address -> dynamic count. The count sits on the first counted line of the bl body."""
    counts = {}
    if not os.path.isdir(gcov_dir):
        return counts, False
    label_re = re.compile(r'^(label_([0-9A-F]{8})):$')
    insn_re = re.compile(r'^    // ([0-9A-F]{8}): (\S+)')
    nfiles = 0
    for fn in os.listdir(gcov_dir):
        if not fn.endswith('.c.gcov'):
            continue
        nfiles += 1
        pend = None
        label_addr = None
        label_cnt = 0
        with open(os.path.join(gcov_dir, fn), errors='replace') as f:
            for raw in f:
                if raw.count(':') < 2:
                    continue
                try:
                    a, _b, text = raw.rstrip('\n').split(':', 2)
                except ValueError:
                    continue
                a = a.strip().rstrip('*')
                if a in ('-',):
                    cnt = None
                elif a in ('#####', '====='):
                    cnt = 0
                else:
                    try:
                        cnt = int(a)
                    except ValueError:
                        continue
                m = label_re.match(text)
                if m:
                    if pend is not None and pend not in counts:
                        counts[pend] = label_cnt if label_addr == pend else 0
                    pend = None
                    label_addr = m.group(2)
                    label_cnt = cnt or 0
                    continue
                m = insn_re.match(text)
                if m:
                    if pend is not None and pend not in counts:
                        counts[pend] = label_cnt if label_addr == pend else 0
                    pend = m.group(1) if m.group(2) == 'bl' else None
                    continue
                if pend is not None and cnt is not None and pend not in counts:
                    counts[pend] = cnt
                    pend = None
        if pend is not None and pend not in counts:
            counts[pend] = label_cnt if label_addr == pend else 0
    return counts, nfiles > 0


def summary_candidate(addr, s):
    if not s.get('leaf'):
        return False
    if s.get('loops') or s.get('indirect') or s.get('helpers'):
        return False
    if 'LR' in s.get('writes', ()):
        return False
    n = s.get('n_insn') or 0
    if n <= 0 or n > MAX_N:
        return False
    if addr in YIELD:
        return False
    return True


def write_support(src, dst):
    h = open(os.path.join(src, 'sagas_dc.h')).read()
    needle = 'int sagas_dc_leaf_call(CPUState* ctx, u32 target, u32 ret);\n'
    if 'sagas_cg_inline' not in h:
        if needle not in h:
            raise SystemExit('sagas_dc.h: leaf_call declaration not found')
        h = h.replace(needle, needle + 'extern int sagas_cg_inline;\n', 1)
    open(os.path.join(dst, 'sagas_dc.h'), 'w').write(h)
    c = open(os.path.join(src, 'sagas_dc_leaf.c')).read()
    if 'sagas_cg_inline' not in c:
        insert = (
            'int sagas_cg_inline = 1;\n'
            '__attribute__((constructor)) static void sagas_cg_inline_init(void) {\n'
            '    const char* e = getenv("SAGAS_CG_INLINE");\n'
            '    if (e && e[0] == \'0\') sagas_cg_inline = 0;\n'
            '}\n'
        )
        at = c.find('int sagas_dc_leaf_call(')
        if at < 0:
            raise SystemExit('sagas_dc_leaf.c: leaf_call not found')
        c = c[:at] + insert + c[at:]
    open(os.path.join(dst, 'sagas_dc_leaf.c'), 'w').write(c)


_INL_SRC = ''
_INL_DST = ''
_INL_ELIG = {}
_INL_ALLOW = set()
_INL_GCOV = {}
_INL_MAYBE = set()


def _prep_callee_one(item):
    addr, path, is_repl = item
    REASONS.clear()
    cal = prepare_callee(open(path).read(), addr)
    return addr, cal, is_repl, dict(REASONS)


def build_eligible(src, summary, repl):
    eligible = {}
    cands = []
    for addr, s in summary.items():
        if not summary_candidate(addr, s):
            continue
        if addr in repl and repl[addr].get('has_calls'):
            REASONS['repl_has_calls'] += 1
            continue
        path = os.path.join(src, 'func_%s.c' % addr)
        if not os.path.exists(path):
            REASONS['missing_file'] += 1
            continue
        cands.append((addr, path, addr in repl))
    for addr, cal, is_repl, rsn in par.par_map(_prep_callee_one, cands):
        REASONS.update(rsn)
        if cal is None:
            continue
        cal['repl'] = is_repl
        eligible[addr] = cal
    return eligible, len(cands)


def _inline_file_one(f):
    sp = os.path.join(_INL_SRC, f)
    dp = os.path.join(_INL_DST, f)
    if f == 'sagas_dc.h' or f == 'sagas_dc_leaf.c':
        return (f, 'skip_support', {}, {}, {}, {}, {})
    if not (f.startswith('func_') and f.endswith('.c')):
        shutil.copy2(sp, dp)
        return (f, 'other', {}, {}, {}, {}, {})
    addr = f[5:13]
    dc = summary_dc.get(addr)
    if dc is None or not (set(dc) & _INL_MAYBE):
        shutil.copy2(sp, dp)
        return (f, 'skipped', {}, {}, {}, {}, {})
    REASONS.clear()
    sites = collections.Counter()
    site_gcov = collections.Counter()
    static_sites = collections.Counter()
    inlined_sites = collections.Counter()
    original = open(sp).read()
    parts = ir.parse_file(original)
    any_inline = False
    for p in parts:
        if not isinstance(p, ir.Function):
            continue
        new_items = []
        for it in p.items:
            lines = try_inline(p, it, _INL_ELIG, _INL_ALLOW, _INL_GCOV, _INL_MAYBE, sites, site_gcov,
                               static_sites, inlined_sites)
            if lines is None:
                new_items.append(it)
                continue
            any_inline = True
            frag = 'void func_00000000(CPUState* ctx) {\n' + '\n'.join(lines) + '\n}'
            fp = [x for x in ir.parse_file(frag) if isinstance(x, ir.Function)]
            if len(fp) != 1:
                raise SystemExit('expand did not parse (%s %s)' % (f, it.addr))
            new_items.extend(fp[0].items)
        p.items = new_items
    if not any_inline:
        shutil.copy2(sp, dp)
        return (f, 'copied', dict(sites), dict(site_gcov), dict(static_sites), dict(inlined_sites), dict(REASONS))
    text = add_mem_helpers(ir.emit_file(parts))
    err = check_gotos(text)
    if err:
        raise SystemExit('inline check failed %s: %s' % (f, err))
    open(dp, 'w').write(text)
    return (f, 'changed', dict(sites), dict(site_gcov), dict(static_sites), dict(inlined_sites), dict(REASONS))


def process_tree(src, dst, eligible, allow, gcov, tgt):
    global _INL_SRC, _INL_DST, _INL_ELIG, _INL_ALLOW, _INL_GCOV, _INL_MAYBE
    os.makedirs(dst, exist_ok=True)
    maybe = {k for k, e in eligible.items() if (not e['repl']) or k in allow}
    _INL_SRC, _INL_DST = src, dst
    _INL_ELIG, _INL_ALLOW, _INL_GCOV, _INL_MAYBE = eligible, allow, gcov, maybe
    sites = collections.Counter()
    site_gcov = collections.Counter()
    static_sites = collections.Counter()
    inlined_sites = collections.Counter()
    changed = copied = skipped = 0
    files = sorted(os.listdir(src))
    for f, status, s1, s2, s3, s4, rsn in par.par_map(_inline_file_one, files):
        sites.update(s1)
        site_gcov.update(s2)
        static_sites.update(s3)
        inlined_sites.update(s4)
        REASONS.update(rsn)
        if status == 'changed':
            changed += 1
        elif status == 'copied':
            copied += 1
        elif status == 'skipped':
            skipped += 1
    write_support(src, dst)
    return dict(sites=sites, site_gcov=site_gcov, static_sites=static_sites,
                inlined_sites=inlined_sites, changed=changed, copied=copied, skipped=skipped,
                tgt=tgt, maybe=maybe)


summary_dc = {}


def try_inline(fn, it, eligible, allow, gcov, maybe, sites, site_gcov, static_sites, inlined_sites):
    if it.kind != 'insn':
        return None
    mn = it.text.split()
    if not mn or mn[0] != 'bl':
        return None
    blob = '\n'.join(it.lines)
    ms = DC.findall(blob)
    if len(ms) != 1:
        REASONS['bl_unparsed'] += 1
        return None
    target, ret = ms[0]
    target, ret = norm(target), norm(ret)
    if int(it.addr, 16) + 4 != int(ret, 16):
        REASONS['bl_ret_mismatch'] += 1
        return None
    if target not in maybe:
        return None
    static_sites[target] += 1
    cal = eligible[target]
    caller = fn_addr(fn.name)
    if caller == target:
        REASONS['self'] += 1
        return None
    cnt = gcov.get(it.addr, 0)
    if cal['n'] > SMALL_N and cnt < HOT:
        return None
    if cal['repl'] and target not in allow:
        return None
    kind = 'repl' if cal['repl'] else 'gen'
    lines = expand_lines(cal, it.addr, ret, kind)
    if lines is None:
        REASONS['expand_fail'] += 1
        return None
    sites[target] += 1
    site_gcov[target] += cnt
    inlined_sites[target] += 1
    return lines


def write_report(dst_root, result, eligible, allow, gcov_ok):
    sites = result['sites']
    tgt = result['tgt']
    covered = sum(result['site_gcov'].values())
    fully = []
    partial = []
    for t, n in sites.items():
        st = result['static_sites'][t]
        rec = {
            'target': t, 'n': eligible[t]['n'], 'kind': 'repl' if eligible[t]['repl'] else 'gen',
            'sites': n, 'static_sites': st, 'gcov': result['site_gcov'][t], 'dyn': tgt.get(t, 0),
        }
        (fully if n == st else partial).append(rec)
    fully.sort(key=lambda r: -r['gcov'])
    partial.sort(key=lambda r: -r['gcov'])
    dyn_inlined = sum(tgt.get(t, 0) for t in sites)
    dyn_full = sum(tgt.get(r['target'], 0) for r in fully)
    rep = {
        'inlined_sites': sum(sites.values()),
        'distinct_targets': len(sites),
        'covered_dynamic_calls': covered,
        'dyn_tgt_of_inlined_targets': dyn_inlined,
        'dyn_tgt_of_fully_inlined_targets': dyn_full,
        'files_rewritten': result['changed'],
        'files_parsed_unchanged': result['copied'],
        'files_copied_unparsed': result['skipped'],
        'gcov_loaded': gcov_ok,
        'eligible': len(eligible),
        'allowlist': sorted(allow, key=lambda k: (-tgt.get(k, 0), k)),
        'reject_reasons': dict(REASONS),
        'fully_inlined': fully,
        'partially_inlined': partial,
    }
    os.makedirs(dst_root, exist_ok=True)
    path = os.path.join(dst_root, 'inline_report.json')
    json.dump(rep, open(path, 'w'), indent=1)
    lines = [
        'inlined sites: %d' % rep['inlined_sites'],
        'distinct targets: %d' % rep['distinct_targets'],
        'covered dynamic calls (gcov of inlined sites): %d' % covered,
        'dyn tgt sum of targets with >=1 inlined site: %d' % dyn_inlined,
        'dyn tgt sum of targets whose every static site was inlined: %d' % dyn_full,
        'files rewritten %d, parsed but unchanged %d, copied unparsed %d' % (
            result['changed'], result['copied'], result['skipped']),
        'eligible callees %d, allowlist %d, gcov %s' % (len(eligible), len(allow), gcov_ok),
        'top targets:',
    ]
    for r in (fully + partial)[:15]:
        lines.append('  %s %s n=%d sites=%d/%d gcov=%.2fM dyn=%.2fM' % (
            r['target'], r['kind'], r['n'], r['sites'], r['static_sites'], r['gcov'] / 1e6, r['dyn'] / 1e6))
    text = '\n'.join(lines) + '\n'
    open(os.path.join(dst_root, 'inline_report.txt'), 'w').write(text)
    print(text, end='')
    print('report', path)
    return rep


def run(src, dst):
    global summary_dc
    print('loading call data', flush=True)
    summary = {norm(k): v for k, v in json.load(open(os.path.join(CALLS, 'summary.json'))).items()}
    summary_dc = {k: [norm(x) for x in v.get('dc', ())] for k, v in summary.items()}
    repl = {norm(k): v for k, v in json.load(open(os.path.join(CALLS, 'repl_eff.json'))).items()}
    import core_repl
    print('replacements missing from repl_eff.json, added from the core table: %d'
          % (core_repl.merge(repl, chaincfg.CFG['core_repl']) if chaincfg.CFG['core_repl'] else 0), flush=True)
    dyn = json.load(open(os.path.join(CALLS, 'dyn.json')))
    tgt = {norm(k): v for k, v in dyn['tgt'].items()}
    gcov, gcov_ok = load_gcov(GCOV)
    if not gcov_ok:
        print('WARNING: gcov dir missing, only <=16-insn callees can be inlined', flush=True)
    print('gcov bl sites %d' % len(gcov), flush=True)
    eligible, n_cand = build_eligible(src, summary, repl)
    print('summary candidates %d, eligible %d, rejects %s' % (n_cand, len(eligible), dict(REASONS)), flush=True)
    repl_cands = [k for k, e in eligible.items() if e['repl']]
    repl_cands.sort(key=lambda k: (-tgt.get(k, 0), k))
    allow = set(repl_cands[:50])
    if chaincfg.CFG['sagas_checks'] and ('80185DD8' not in eligible or '80185DD8' not in allow):
        raise SystemExit('canonical leaf 80185DD8 was not allowlisted')
    if repl_cands:
        print('allowlist[0] %s dyn %.2fM' % (repl_cands[0], tgt.get(repl_cands[0], 0) / 1e6), flush=True)
    result = process_tree(src, dst, eligible, allow, gcov, tgt)
    root = os.path.dirname(os.path.abspath(dst))
    rep = write_report(root, result, eligible, allow, gcov_ok)
    if chaincfg.CFG['sagas_checks']:
        hot = os.path.join(dst, 'func_80183228.c')
        nmarks = open(hot).read().count('/* cg-inline T=80185DD8 ')
        print('func_80183228 sites of 80185DD8: %d' % nmarks)
        if nmarks != 4:
            raise SystemExit('expected 4 inlined 80185DD8 sites in func_80183228, found %d' % nmarks)
    return rep


def selftest():
    """Transform the canonical leaf and a conditional bclr, then round-trip a synthetic caller."""
    tree = os.path.join(X, 'tree-opt5/funcs')
    leaf = prepare_callee(open(os.path.join(tree, 'func_80185DD8.c')).read(), '80185DD8')
    cond = prepare_callee(open(os.path.join(tree, 'func_80007D44.c')).read(), '80007D44')
    if leaf is None:
        raise SystemExit('selftest: 80185DD8 not preparable (%s)' % dict(REASONS))
    if cond is None:
        raise SystemExit('selftest: 80007D44 not preparable (%s)' % dict(REASONS))
    leaf['repl'] = True
    cond['repl'] = False
    a = expand_lines(leaf, '801832C8', '801832CC', 'repl')
    b = expand_lines(cond, '80010000', '80010004', 'gen')
    if a is None or b is None:
        raise SystemExit('selftest: expand failed')
    ta, tb = '\n'.join(a), '\n'.join(b)
    if ta.count('ctx->downcount += cg_dc_801832C8') != leaf['n_blr'] + 1:
        raise SystemExit('selftest: 80185DD8 restore count %d' % ta.count('ctx->downcount +='))
    if tb.count('ctx->downcount += cg_dc_80010000') != cond['n_blr'] + 1:
        raise SystemExit('selftest: 80007D44 restore count')
    if 'ctx->exception' not in ta or 'goto label_801832CC' not in ta:
        raise SystemExit('selftest: missing exception check or return goto')
    if ta.count('/* cg-cold */') != leaf['n_blr'] * 2 + 2:
        raise SystemExit('selftest: cg-cold count %d' % ta.count('/* cg-cold */'))
    if '/* ctx->pc */' not in ta or 'cg_inl_read32' not in ta:
        raise SystemExit('selftest: pc-keep comment missing on mem leaf')
    if '{ ctx->downcount +=' in ta or '{ ctx->downcount +=' in tb:
        raise SystemExit('selftest: wrapped return left behind')
    # conditional bclr must not restore on the fallthrough between the two returns
    i0 = tb.find('// 80007D64:')
    i1 = tb.find('// 80007D68:')
    i2 = tb.find('// 80007D6C:')
    if min(i0, i1, i2) < 0:
        raise SystemExit('selftest: bclr anchors missing')
    if 'ctx->downcount +=' in tb[i0:i1].split('goto label_80010004;', 1)[-1]:
        raise SystemExit('selftest: restore leaked onto the bclr fallthrough')
    if tb[i1:i2].count('ctx->downcount +=') != 0:
        raise SystemExit('selftest: restore inside the instructions after a not-taken bclr')
    caller = '''// synthetic
#include "sagas_dc.h"
void func_80000000(CPUState* ctx) {
    switch (ctx->pc) {
    case 0x80000000u: goto label_80000000;
    default: return;
    }
label_80000000:
    ctx->pc = 0x80000000u;
%s
label_80000008:
    ctx->pc = 0x80000008u;
    // 80000008: blr
    {
        u32 target = ctx->lr & ~3u;
        bool ctr_ok = true;
        bool cr_ok = true;
        if (ctr_ok && cr_ok) {
            ctx->pc = target;
            return;
        }
    }

    ctx->pc = 0x8000000Cu;
}
''' % '\n'.join(expand_lines(leaf, '80000004', '80000008', 'repl'))
    err = check_gotos(caller)
    if err:
        raise SystemExit('selftest: synthetic %s' % err)
    import regalloc
    regalloc.TRUE_ENTRIES.add(0x80000000)
    parts = ir.parse_file(caller)
    fn = next(p for p in parts if isinstance(p, ir.Function))
    out = '\n'.join(regalloc.transform(fn))
    if 'ctx->pc = 0x80185DD8u;' not in out:
        raise SystemExit('selftest: DROP_PC removed the mem insn pc')
    if '/* ctx->pc */' not in out:
        raise SystemExit('selftest: pc comment dropped')
    if 'r_G3' not in out or 'r_LR' not in out:
        raise SystemExit('selftest: regalloc did not keep locals across the guard')
    if 'cg_bail_func_80000000_' not in out or not regalloc.COLD_BAILS:
        raise SystemExit('selftest: cold bail was not outlined')
    if 'SAGAS_DC_TRY' in out:
        raise SystemExit('selftest: call survived')
    print('selftest ok  leaf n=%d blr=%d  cond n=%d blr=%d' % (
        leaf['n'], leaf['n_blr'], cond['n'], cond['n_blr']))


if __name__ == '__main__':
    if len(sys.argv) == 2 and sys.argv[1] == '--selftest':
        selftest()
    elif len(sys.argv) == 3:
        run(sys.argv[1], sys.argv[2])
    else:
        raise SystemExit('usage: inline.py SRC_FUNCS DST_FUNCS   |   inline.py --selftest')
