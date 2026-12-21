# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Phase 2 of the code generator: guest registers in C locals, driven by dataflow.

Per function and per cached guest register the state at every program point is
MEM (only CPUState holds the value), CLEAN (the local equals CPUState) or DIRTY (the local is
newer). Rules:
  - a non-barrier item reading a register in MEM state first loads it (-> CLEAN); a write makes
    it DIRTY. Items that can leave early (return/goto) also need their written registers valid
    on entry, so a store at the exit never writes an unset local.
  - a barrier (a call that may touch guest registers through ctx) stores every DIRTY register
    first and works on memory; afterwards every register is MEM.
  - return: stores the DIRTY registers. Index-based FP helpers (ppc_fmuls(ctx, d, a, b)...) store
    a DIRTY source first and reload d/ps1[d] afterwards; ppc_fcmp does the same with CR.
  - at a label, a register live there (read before written on some path, locals-wise) becomes
    valid: edges arriving with it in MEM load it. A dead one becomes MEM: edges arriving with it
    DIRTY store it. Entry edges from the pc switch arrive with everything in MEM (entry stubs
    load the live-in registers).
The emitted function is otherwise the generated code, renamed.

usage: regalloc.py SRC_FUNCS DST_FUNCS
"""
import os, re, sys
from collections import defaultdict
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ir
import chaincfg
import par

MEM, CLEAN, DIRTY = 0, 1, 2

def field(r):
    return {'CR': 'ctx->cr', 'XER': 'ctx->xer', 'LR': 'ctx->lr', 'CTR': 'ctx->ctr'}.get(r) or \
        'ctx->%s[%s]' % ({'G': 'gpr', 'F': 'fpr', 'P': 'ps1'}[r[0]], r[1:])

def local(r):
    return 'r_' + r

def ctype(r):
    return 'f64' if r[0] in 'FP' and r[1:].isdigit() else 'u32'

def rename(line, regs):
    def sub(m):
        r = ir.reg_name(m)
        return local(r) if r in regs else m.group(0)
    return ir.REGREF.sub(sub, line)

def loads(rs):
    return ' '.join('%s = %s;' % (local(r), field(r)) for r in sorted(rs))

def stores(rs):
    return ' '.join('%s = %s;' % (field(r), local(r)) for r in sorted(rs))

# Filled by transform(); main() emits these ahead of the function. A `return; /* cg-cold */`
# (inline.py bail: guard fail, blr miss, budget/exception) stores through a noinline cold
# function so gcc keeps that spill out of the hot symbol. The call stays inside `{ }` so a
# one-line `if (cond) return;` does not turn into an unconditional return.
COLD_BAILS = []

FP3_CALL = re.compile(r'^(\s*)(ppc_f\w+)\(ctx, (\d+)u?, (\d+)u?, (\d+)u?\);\s*$')
FCMP = re.compile(r'^(\s*)ppc_fcmp\(ctx, .*\);\s*$')


def build(fn):
    """Nodes = items; returns (succs, preds, entry_labels, label_index)."""
    items = fn.items
    label_at = {}
    for k, it in enumerate(items):
        if it.kind == 'label':
            label_at['label_' + it.addr] = k
        elif it.kind == 'tail':
            # the dispatch label follows the tail's leading 'return;': jumps there skip it
            for l in it.lines:
                if re.match(r'^return_dispatch_[0-9A-F]+:$', l):
                    label_at[l[:-1]] = k
    succ = defaultdict(set); entries = set()
    for k, it in enumerate(items):
        if it.kind == 'switch':
            for l in it.lines:
                m = re.search(r'case 0x([0-9A-F]+)u: goto (label_[0-9A-F]+);', l)
                if m and m.group(2) in label_at and int(m.group(1), 16) in TRUE_ENTRIES:
                    entries.add(label_at[m.group(2)])
            continue
        if it.eff:
            for g in it.eff.gotos:
                if g in label_at:
                    succ[k].add(label_at[g])
        if k + 1 < len(items) and items[k + 1].kind != 'switch':
            succ[k].add(k + 1)  # conservative fallthrough
    preds = defaultdict(set)
    for k, ss in succ.items():
        for s in ss:
            preds[s].add(k)
    return succ, preds, entries, label_at


EXIT = re.compile(r'\breturn;|\bgoto (?:label_[0-9A-F_]+|return_dispatch_[0-9A-F]+);')

def line_writes(l):
    return ir.effects([l]).writes

def item_use(it, cached):
    """(need_valid, writes, barrier, exit_writes) for a node, restricted to cached registers.
    exit_writes[i]: registers possibly written before an exit on line i (those must be valid
    on entry, since the exit stores them)."""
    if it.kind in ('label', 'pre', 'switch') or it.eff is None:
        return set(), set(), False, {}
    e = it.eff
    if e.barrier:
        return set(), set(), True, {}
    # FP helper sources are read from memory by the helper: no local needed unless used elsewhere
    plain = [l for l in it.lines if not FP3_CALL.match(l)]
    fp3_src = set()
    for l in it.lines:
        m = FP3_CALL.match(l)
        if m and m.group(2) in ('ppc_fadds', 'ppc_fsubs', 'ppc_fmuls'):
            fp3_src |= {'F' + m.group(4), 'F' + m.group(5)}
    reads = (ir.effects(plain).reads | fp3_src) & cached
    writes = e.writes & cached
    need = set(reads)
    exit_writes, seen = {}, set()
    for i, l in enumerate(it.lines):
        w = line_writes(l) & cached
        # inside a nested block or a one-line conditional (fctiw: 'if (ppc_fctiw(...)) r_F = ...'):
        # may not run on every path, so the old value must be valid
        if len(l) - len(l.lstrip(' ')) > 8 or re.search(r'\bif \(', l):
            need |= w
        if EXIT.search(l):
            exit_writes[i] = (seen | w)
            need |= seen | w
        seen |= w
    return need, writes, False, exit_writes


def transform(fn):
    items = fn.items
    cached = set()
    COLD_BAILS.clear()
    bail_cache = {}

    def cold_return(ret_store):
        key = tuple(sorted(ret_store))
        if not key:
            return 'return;'
        name = bail_cache.get(key)
        if name is None:
            name = 'cg_bail_%s_%d' % (fn.name, len(bail_cache))
            bail_cache[key] = name
            params = ', '.join('%s %s' % (ctype(r), local(r)) for r in key)
            COLD_BAILS.append(
                'static __attribute__((noinline, cold)) void %s(CPUState* ctx, %s) { %s }'
                % (name, params, stores(key)))
        args = ', '.join(local(r) for r in key)
        return '{ %s(ctx, %s); return; }' % (name, args)
    for it in items:
        if it.eff and not it.eff.barrier:
            cached |= (it.eff.reads | it.eff.writes)
    if not cached:
        return None
    succ, preds, entries, label_at = build(fn)
    n = len(items)
    use = [item_use(it, cached) for it in items]
    # bit-mask dataflow: one bit per cached register
    regs = sorted(cached); bit = {r: 1 << i for i, r in enumerate(regs)}; ALL = (1 << len(regs)) - 1
    def mask(rs):
        m = 0
        for r in rs: m |= bit[r]
        return m
    U = [(mask(nd), mask(wr), bar) for (nd, wr, bar, _) in use]
    succl = [list(succ.get(k, ())) for k in range(n)]
    predl = [list(preds.get(k, ())) for k in range(n)]
    live = [0] * n
    changed = True
    while changed:
        changed = False
        for k in range(n - 1, -1, -1):
            nd, wr, bar = U[k]
            if bar:
                new = 0
            else:
                o = 0
                for s2 in succl[k]: o |= live[s2]
                new = (o & ~wr) | nd
            if new != live[k]:
                live[k] = new; changed = True
    loop_entry = bool(items) and items[0].kind != 'switch'
    if loop_entry:
        entries.add(0)
    merge = {k for k in range(n) if k in entries or len(predl[k]) > 1}
    V = [None] * n; D = [None] * n     # valid / dirty masks at item input
    def flow_out(k):
        nd, wr, bar = U[k]
        if bar: return 0, 0
        return V[k] | nd | wr, D[k] | wr
    for k in merge:
        V[k] = live[k]; D[k] = 0
    changed = True; rounds = 0
    while changed and rounds < 100:
        changed = False; rounds += 1
        for k in range(n):
            if k in merge:
                d = 0
                for p2 in predl[k]:
                    if V[p2] is not None: d |= flow_out(p2)[1]
                d &= V[k]
                if d != D[k]: D[k] = d; changed = True
                continue
            if not predl[k]: continue
            p2 = predl[k][0]
            if V[p2] is None: continue
            v, d = flow_out(p2)
            if (v, d) != (V[k], D[k]): V[k], D[k] = v, d; changed = True
    for k in range(n):
        if V[k] is None: V[k], D[k] = 0, 0
    def names(m):
        return {r for r in regs if m & bit[r]}
    # compatibility view used by the emitter: dict state per item (built lazily)
    class St(dict):
        pass
    def state(v, d):
        return {r: (DIRTY if d & bit[r] else CLEAN if v & bit[r] else MEM) for r in regs}
    state_in = [None] * n
    def st_at(k):
        if state_in[k] is None: state_in[k] = state(V[k], D[k])
        return state_in[k]
    def out_state(k, st=None):
        v, d = flow_out(k)
        return state(v, d)
    canon = {k: None for k in merge}

    # MSR[FP] only changes at barriers (mtmsr/rfi/sc go through helpers) or between entries, so
    # after one FP-available check passes every later one in the region passes too: must-analysis.
    FPCHK = re.compile(r'^\s*if \(!ppc_fp_available_inline\(ctx, 0x[0-9A-F]+u\)\) return;\s*$')
    has_chk = [it.kind == 'insn' and any(FPCHK.match(l) for l in it.lines) for it in items]
    chk_in = [None] * n
    for k in range(n):
        if k in entries: chk_in[k] = False
    if loop_entry: chk_in[0] = False
    def chk_out(k, v):
        if use[k][2]: return False
        return v or has_chk[k]
    changed = True
    while changed:
        changed = False
        for k in range(n):
            ps = preds.get(k, ())
            vals = [chk_out(p, chk_in[p]) for p in ps if chk_in[p] is not None]
            if k in entries or (loop_entry and k == 0): vals.append(False)
            if items[k].kind != 'switch' and k > 0 and items[k - 1].kind == 'switch': vals.append(False)
            v = all(vals) if vals else False
            if chk_in[k] != v:
                chk_in[k] = v; changed = True
    dropped = 0

    def edge_fix(src_state, dst):
        """code for an edge arriving at item dst (a merge point) from a state src_state."""
        if dst not in merge:
            return ''
        tgt = st_at(dst)
        ld = {r for r in cached if tgt[r] != MEM and src_state[r] == MEM}
        st = {r for r in cached if tgt[r] == MEM and src_state[r] == DIRTY}
        cl = {r for r in cached if tgt[r] == CLEAN and src_state[r] == DIRTY}  # keep CLEAN honest
        return (stores(st | cl) + ' ' + loads(ld)).strip()

    out = ['    ' + ' '.join('%s %s;' % (ctype(r), local(r)) for r in sorted(cached))]
    if loop_entry:
        fix = edge_fix({r: MEM for r in cached}, 0)
        if fix: out.append('    ' + fix)
    for k, it in enumerate(items):
        st_in = st_at(k)
        if it.kind == 'switch':
            new, slow = [], []
            for l in it.lines:
                m = re.match(r'^(\s*case 0x([0-9A-F]+)u:) goto (label_[0-9A-F]+);$', l)
                if m and m.group(3) in label_at:
                    if int(m.group(2), 16) in TRUE_ENTRIES:
                        fix = edge_fix({r: MEM for r in cached}, label_at[m.group(3)])
                        new.append('%s { %s goto %s; }' % (m.group(1), fix, m.group(3)) if fix else l)
                    else:
                        slow.append(l)  # rare entry: handled by the cold original copy (default)
                elif l.strip() == 'default: return;':
                    new.append('    default: %s_orig(ctx); return;' % fn.name)
                else:
                    new.append(l)
            out += new
            continue
        # fallthrough from the previous item into a merge label
        if k in merge and k > 0 and k - 1 in preds.get(k, ()) and items[k - 1].kind != 'switch' and k not in (0,):
            fix = edge_fix(out_state(k - 1), k)
            if fix:
                out.append('    ' + fix)
        if it.kind == 'pre' and it.lines[0].strip().startswith('ctx->pc = ') and DROP_PC:
            # nothing reads ctx->pc between instructions: exits set it themselves (blr, budget,
            # fall-out), FP/system exceptions take the instruction address as an argument, and
            # interrupts are only taken by the dispatcher. Keep it before calls and pc readers.
            j = next((j for j in range(k + 1, n) if items[j].kind in ('insn', 'tail')), None)
            if j is not None and not use[j][2] and \
                    not re.search(r'ctx->pc\b(?!\s*=[^=])|ctx->exception', '\n'.join(items[j].lines)):
                # (exception exits, e.g. psq slow paths, leave with ctx->pc = cia)
                continue
        if it.kind in ('label', 'pre'):
            out += it.lines
            continue
        need, writes, barrier, exit_writes = use[k]
        if barrier:
            dirty = {r for r in cached if st_in[r] == DIRTY}
            if dirty:
                out.append('    ' + stores(dirty))
            mem_state = {r: MEM for r in cached}
            for l in it.lines:
                l = re.sub(r'\bgoto (label_[0-9A-F_]+|return_dispatch_[0-9A-F]+);',
                           lambda m: ('{ %s goto %s; }' % (edge_fix(mem_state, label_at[m.group(1)]), m.group(1)))
                           if m.group(1) in label_at and edge_fix(mem_state, label_at[m.group(1)]) else m.group(0), l)
                out.append(l)
            continue
        # non-barrier: loads first
        ld = {r for r in need if st_in[r] == MEM}
        if ld:
            out.append('    ' + loads(ld))
        in_dirty = {r for r in cached if st_in[r] == DIRTY}
        for i, l in enumerate(it.lines):
            ew = exit_writes.get(i, set())
            ret_store = in_dirty | ew
            after = dict(st_in)
            for r in need:
                if after[r] == MEM: after[r] = CLEAN
            for r in ew: after[r] = DIRTY
            if chk_in[k] and FPCHK.match(l):
                continue  # an earlier check in this region already passed
            m = FP3_CALL.match(l)
            if m and True:
                ind, name, d, a, b = m.group(1), m.group(2), m.group(3), m.group(4), m.group(5)
                # the helper may leave fpr[d]/ps1[d] untouched (double ops never write ps1, an
                # invalid op with FPSCR[VE] writes neither) and d is reloaded after: store it too
                pre = {('F' + a), ('F' + b), ('F' + d), ('P' + d)} & cached
                pre = {r for r in pre if st_in[r] == DIRTY}
                post = {('F' + d), ('P' + d)} & cached
                slow = '%s %s(ctx, %s, %s, %s); %s' % (stores(pre), name, d, a, b, loads(post))
                if name in ('ppc_fadds', 'ppc_fsubs', 'ppc_fmuls'):
                    dst = 'r_F%s' % d + (' = r_P%s' % d if 'P' + d in cached else '')
                    out.append(ind + '{ f64 cg_r; if (__builtin_expect(cg_%s(ctx, r_F%s, r_F%s, &cg_r), 1)) { %s = cg_r; } else { %s } }'
                               % (name[4:], a, b, dst, slow))
                else:
                    out.append(ind + '{ %s }' % slow)
                continue
            if FCMP.match(l) and 'CR' in cached:
                out.append(l.rstrip()[:-1].replace('ppc_fcmp(', '{ ctx->cr = r_CR; ppc_fcmp(', 1)[:0] +
                           '    { ctx->cr = r_CR; ' + rename(l.strip(), cached) + ' r_CR = ctx->cr; }')
                continue
            l = rename(l, cached)
            l = l.replace('ppc_fma(ctx,', 'cg_fma(ctx,')
            if '/* cg-cold */' in l:
                l = re.sub(r'\breturn;', lambda m: cold_return(ret_store), l)
            else:
                l = re.sub(r'\breturn;', lambda m: ('{ %s return; }' % stores(ret_store)) if ret_store else 'return;', l)
            l = re.sub(r'\bgoto (label_[0-9A-F_]+|return_dispatch_[0-9A-F]+);',
                       lambda m: ('{ %s goto %s; }' % (edge_fix(after, label_at[m.group(1)]), m.group(1)))
                       if m.group(1) in label_at and edge_fix(after, label_at[m.group(1)]) else m.group(0), l)
            out.append(l)
    # falling off the end (loop_X functions end with 'ctx->pc = ...;'): the caller reads ctx
    v, d = flow_out(n - 1) if n else (0, 0)
    if d:
        out.append('    ' + stores(names(d)))
    return out


HEX = re.compile(r'0x([0-9A-F]{8})u')

def scan_entries(texts):
    """pcs that generated code can hand to the dispatcher (same rules as tools/entries.py)."""
    entries = set()
    for s in texts:
        lines = s.split('\n')
        for i, l in enumerate(lines):
            t = l.strip()
            if not t or t.startswith('//') or t.startswith('#') or t.startswith('label_') or t.startswith('goto label_'):
                continue
            if re.match(r'case 0x[0-9A-F]{8}u: goto label_', t):
                continue
            m = re.match(r'ctx->pc = 0x([0-9A-F]{8})u;$', t)
            if m:
                nxt = next((x.strip() for x in lines[i + 1:] if x.strip()), '')
                if nxt.startswith('return;') or nxt.startswith('goto return_dispatch'):
                    entries.add(int(m.group(1), 16))
                continue
            if t.startswith('if (!ppc_fp_available_inline(') or 'ppc_psq_load_inline(' in t or 'ppc_psq_store_inline(' in t:
                continue
            for h in HEX.findall(t): entries.add(int(h, 16))
            nxt = next((x.strip() for x in lines[i + 1:] if x.strip()), '')
            if t.startswith('ppc_') and nxt.startswith('return;'):
                for h in HEX.findall(t): entries.add(int(h, 16) + 4)
        for blk in re.findall(r'return_dispatch_[0-9A-F]+:\n(.*?)default: return;', s, re.S):
            for h in HEX.findall(blk): entries.add(int(h, 16))
    entries.update(chaincfg.YIELD_INTS)   # kit: the game's yield points (chaincfg.py)
    return entries

TRUE_ENTRIES = set()
DROP_PC = os.environ.get('CG_KEEP_PC') is None
_SCAN_SRC = ''
_ALLOC_SRC = ''
_ALLOC_DST = ''


def _scan_one(f):
    t = open(os.path.join(_SCAN_SRC, f)).read()
    ent = scan_entries((t,))
    for m in re.finditer(r'^void func_([0-9A-F]{8})\(', t, re.M):
        ent.add(int(m.group(1), 16))
    return ent


def _alloc_one(f):
    s = open(os.path.join(_ALLOC_SRC, f)).read()
    parts = ir.parse_file(s)
    lines = []
    done = skipped = 0
    for p in parts:
        if isinstance(p, ir.Function):
            body = transform(p)
            if body is not None and p.items and p.items[0].kind == 'switch':
                lines.append('static __attribute__((noinline, cold)) void %s_orig(CPUState* ctx) {' % p.name)
                [lines.extend(it.lines) for it in p.items]; lines.append('}')
            if body is None:
                skipped += 1
                lines.append(p.head); [lines.extend(it.lines) for it in p.items]; lines.append('}')
            else:
                done += 1
                lines.extend(COLD_BAILS)
                head = p.head
                # Inlining makes gcc SLP-vectorize GPR spills into %ymm and then vzeroupper
                # before every call. That tax is not in the non-inlined function. Keep spills scalar.
                if any('/* cg-inline ' in l or '/* cg-cold */' in l for l in body):
                    # Own line: difftest switch_cases requires the signature at column 0.
                    lines.append('__attribute__((optimize("no-tree-slp-vectorize")))')
                lines.append(head); lines += body; lines.append('}')
        else:
            lines.append(p)
    open(os.path.join(_ALLOC_DST, f), 'w').write('\n'.join(lines))
    return done, skipped


if __name__ == '__main__':
    src, dst = sys.argv[1], sys.argv[2]
    os.makedirs(dst, exist_ok=True)
    all_files = sorted(os.listdir(src))
    func_files = [f for f in all_files if f.startswith('func_') and f.endswith('.c')]
    _SCAN_SRC = src
    for ent in par.par_map(_scan_one, func_files):
        TRUE_ENTRIES |= ent
    TRUE_ENTRIES.update(chaincfg.YIELD_INTS)
    for f in all_files:
        if f.startswith('func_') and f.endswith('.c'):
            continue
        s = open(os.path.join(src, f)).read()
        if f == 'sagas_dc.h':  # value-based FP fast paths for the generated code
            extra = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cg_fp.h')).read()
            at = s.rfind('#endif')  # inside the header's include guard
            s = s[:at] + extra + '\n' + s[at:]
        open(os.path.join(dst, f), 'w').write(s)
    _ALLOC_SRC, _ALLOC_DST = src, dst
    res = par.par_map(_alloc_one, func_files)
    done = sum(d for d, _ in res)
    skipped = sum(sk for _, sk in res)
    print('functions allocated %d, unchanged %d' % (done, skipped))
