# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Generated-tree model: func_XXXXXXXX.c files (DolRecomp output, optionally rewritten by tools/cg).

Nothing here knows a game. Everything comes from the text of the tree:
  * one file per guest function, named func_<start>.c; its `void func_<start>(CPUState* ctx)` (pc switch
    + body), optional `func_<start>_orig` (cold DolRecomp copy) and `loop_*` helpers;
  * every guest instruction starts with a comment `    // ADDR: mnemonic operands`;
  * labels `label_ADDR:` (own code) and `label_SITE_ADDR:` (cg-inline bodies);
  * cg-inline sites `/* cg-inline T=... ret=... kind=gen|repl */` followed by their gate line;
  * budget exits `if (ctx->downcount <= -(s64)MACRO) { ctx->pc = 0x...u; ...return`.
"""
import hashlib
import json
import os
import re

FUNC_FILE = re.compile(r'^func_([0-9A-F]{8})\.c$')
FN_HDR = re.compile(r'^(?:static )?(?:__attribute__\(\([^)]*\)\) )*void ((?:func|loop)_\w+)\(CPUState\* (?:restrict )?ctx\) \{$')
INSN = re.compile(r'^    // ([0-9A-F]{8}): (\S+)\s*(.*?)\s*$')
LABEL = re.compile(r'^(label_[0-9A-F]{8}(?:_[0-9A-F]{8})?|gcopt_\w+):(?: ;)?$')
INLINE = re.compile(r'/\* cg-inline T=([0-9A-F]{8}) ret=([0-9A-F]{8}) kind=(gen|repl) \*/')
GATE_ARR = re.compile(r'!(sagas_dc_allow|sagas_dc_leaf)\[\(0x([0-9A-F]{8})u - DOLRECOMP_LOOKUP_BASE\) >> 2\]')
BUDGET_EXIT = re.compile(r'downcount <= -\(s64\)\(?(\w+)\)?\) \{\s*\n\s*ctx->pc = 0x([0-9A-F]{8})u;')
BL = re.compile(r'^    // ([0-9A-F]{8}): bl\s+0x([0-9A-Fa-f]{8})\s*$', re.M)
OWN_INSN = re.compile(r'^    // ([0-9A-F]{8}): (sc|tw|twi|blrl|bctrl|bcctrl|bclrl|bctr|rfi)\b', re.M)
CASE = re.compile(r'^    case 0x([0-9A-F]{8})u: (.*)$')


def read(p):
    with open(p, errors='replace') as f:
        return f.read()


def write_atomic(p, text):
    """replace p (never writes through a symlink: the link itself is replaced)"""
    tmp = '%s.gcopt-tmp.%d' % (p, os.getpid())
    with open(tmp, 'w') as f:
        f.write(text)
    os.replace(tmp, p)


def list_funcs(funcs_dir):
    out = []
    for f in os.listdir(funcs_dir):
        m = FUNC_FILE.match(f)
        if m:
            out.append((int(m.group(1), 16), os.path.join(funcs_dir, f)))
    out.sort()
    return out


def split_functions(text):
    """[(name, start_line, end_line)] of the C functions (header line .. closing '}' line, inclusive)"""
    L = text.split('\n')
    out = []
    i = 0
    while i < len(L):
        m = FN_HDR.match(L[i])
        if not m:
            i += 1
            continue
        j = i + 1
        while j < len(L) and L[j] != '}':
            j += 1
        out.append((m.group(1), i, j))
        i = j + 1
    return out


def switch_cases(lines, start, end):
    """{pc: action text} of the first `switch (ctx->pc)` of the function lines[start:end]"""
    out = {}
    for k in range(start, min(end, start + 6)):
        if lines[k].strip() == 'switch (ctx->pc) {':
            q = k + 1
            while q < end:
                m = CASE.match(lines[q])
                if not m:
                    break
                out[int(m.group(1), 16)] = m.group(2)
                q += 1
            break
    return out


class TreeIndex:
    """Per-file facts for the analyzer, cached as JSON (keyed by the directory listing + mtimes)."""

    VERSION = 4

    def __init__(self, funcs_dir, cache_dir=None, log=print):
        self.dir = os.path.abspath(funcs_dir)
        self.files = list_funcs(self.dir)
        self.starts = [a for a, _ in self.files]
        self.path = {a: p for a, p in self.files}
        key = hashlib.sha1(('%d|%s|' % (self.VERSION, self.dir)).encode())
        for a, p in self.files:
            st = os.stat(p)
            key.update(b'%x:%d:%d;' % (a, st.st_size, int(st.st_mtime)))
        key = key.hexdigest()[:16]
        cache_dir = cache_dir or os.path.expanduser('~/.cache/gcopt')
        os.makedirs(cache_dir, exist_ok=True)
        cp = os.path.join(cache_dir, 'treeidx-%s.json' % key)
        if os.path.exists(cp):
            self.data = json.load(open(cp))
        else:
            log('[gcopt] indexing %d functions of %s (cached afterwards)' % (len(self.files), self.dir))
            self.data = {'%08X' % a: self._scan(a, p) for a, p in self.files}
            tmp = cp + '.tmp%d' % os.getpid()
            json.dump(self.data, open(tmp, 'w'))
            os.replace(tmp, cp)
        self._end = {}
        for i, a in enumerate(self.starts):
            self._end[a] = self.starts[i + 1] if i + 1 < len(self.starts) else 0xFFFFFFFF
        self._callers = None

    def _scan(self, start, path):
        t = read(path)
        d = {'bl': [], 'own': [], 'inline': [], 'budget': [], 'entries': []}
        for m in BL.finditer(t):
            d['bl'].append([int(m.group(1), 16), int(m.group(2), 16)])
        for m in OWN_INSN.finditer(t):
            d['own'].append([int(m.group(1), 16), m.group(2)])
        lines = t.split('\n')
        for i, l in enumerate(lines):
            m = INLINE.search(l)
            if m:
                arr = None
                for q in range(i + 1, min(i + 4, len(lines))):
                    g = GATE_ARR.search(lines[q])
                    if g and g.group(2) == m.group(1):
                        arr = g.group(1)
                        break
                site = None
                for q in range(i - 1, max(i - 3, -1), -1):
                    mm = INSN.match(lines[q])
                    if mm:
                        site = int(mm.group(1), 16)
                        break
                d['inline'].append([site, int(m.group(1), 16), int(m.group(2), 16), m.group(3), arr])
        for m in BUDGET_EXIT.finditer(t):
            d['budget'].append([int(m.group(2), 16), m.group(1)])
        ent = set()
        for name, s, e in split_functions(t):
            if name in ('func_%08X' % start, 'func_%08X_orig' % start):
                ent |= set(switch_cases(lines, s, e))     # the pc-switch entries (DolRecomp's in _orig)
        d['entries'] = sorted(ent)
        return d

    # ------------------------------------------------------------------ queries
    def func_of(self, pc):
        """start address of the function whose range holds pc (None: outside the tree)"""
        import bisect
        i = bisect.bisect_right(self.starts, pc) - 1
        if i < 0:
            return None
        a = self.starts[i]
        return a if pc < self._end[a] else None

    def info(self, start):
        return self.data.get('%08X' % start)

    def own(self, start, kinds):
        e = self._end.get(start, 0)
        inf = self.info(start)
        return [a for a, k in inf['own'] if k in kinds and start <= a < e] if inf else []

    def bl_sites(self, start):
        """own bl sites of the function: [(site, target)] (none for an address that starts no function)"""
        e = self._end.get(start, 0)
        inf = self.info(start)
        return [(s, t) for s, t in inf['bl'] if start <= s < e] if inf else []

    def bl_at(self, site):
        f = self.func_of(site)
        if f is None:
            return None
        for s, t in self.info(f)['bl']:
            if s == site:
                return t
        return None

    def insn_text(self, pc):
        """mnemonic + operands of the guest instruction at pc, from its function's file"""
        f = self.func_of(pc)
        if f is None:
            return None
        pat = re.compile(r'^    // %08X: (.*?)\s*$' % pc, re.M)
        m = pat.search(read(self.path[f]))
        return re.sub(r'\s+', ' ', m.group(1)) if m else None

    def callers(self):
        if self._callers is None:
            c = {}
            for a in self.starts:
                for s, t in self.bl_sites(a):
                    c.setdefault(t, []).append(s)
            self._callers = c
        return self._callers

    def reach(self, seeds):
        """{function start: call depth} of every function that reaches a seed function through bl"""
        depth = {s: 0 for s in seeds}
        frontier = list(seeds)
        callers = self.callers()
        while frontier:
            nxt = []
            for t in frontier:
                for site in callers.get(t, ()):
                    f = self.func_of(site)
                    if f is not None and f not in depth:
                        depth[f] = depth[t] + 1
                        nxt.append(f)
            frontier = nxt
        return depth


# ---------------------------------------------------------------------- core tables
def core_replacements(core_sources):
    """addresses of the core's live replacement table (hy_repl_addrs[] in <core-sources>/replacements.c)"""
    if not core_sources:
        return set()
    p = core_sources if os.path.isfile(core_sources) else os.path.join(core_sources, 'replacements.c')
    if not os.path.exists(p):
        return set()
    m = re.search(r'hy_repl_addrs\[\d*\]\s*=\s*\{([^}]*)\}', read(p))
    return {int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]+)u?', m.group(1))} if m else set()


def yield_points(funcs_dir):
    """the bridge's yield points as the tree's runtime lists them (sagas_dc_leaf.c: static const u32 yield[])"""
    out = set()
    p = os.path.join(funcs_dir, 'sagas_dc_leaf.c')
    if os.path.exists(p):
        for m in re.finditer(r'yield\[\]\s*=\s*\{([^}]*)\}', read(p)):
            out |= {int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]+)u?', m.group(1))}
    return out


def token_base(core_sources):
    """(base, max fibers) of the bridge's continuation tokens (#define TOKEN_BASE in the bridge source)"""
    base, nmax = None, 2048
    if core_sources and os.path.isdir(core_sources):
        for root, _, files in os.walk(core_sources):
            for f in files:
                if f.startswith('bridge') and f.endswith('.c') and '.bak' not in f:
                    t = read(os.path.join(root, f))
                    m = re.search(r'#define TOKEN_BASE (0x[0-9A-Fa-f]+)u?', t)
                    if m:
                        base = int(m.group(1), 16)
                        m2 = re.search(r'MAX_FIBERS\s*=\s*(\d+)', t)
                        if m2:
                            nmax = int(m2.group(1))
                        return base, nmax
    return base, nmax
