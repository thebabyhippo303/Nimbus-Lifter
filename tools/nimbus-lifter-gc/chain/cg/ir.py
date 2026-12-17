# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""IR for DolRecomp-generated functions (phase 1 of the register-caching code generator).

A generated file is: header lines, then functions (`void func_X(CPUState* ctx) {` or
`static void loop_X(CPUState* ctx) {`). A function body is a sequence of items:
  Switch    the entry switch at the top (`switch (ctx->pc) { case ...: goto label_...; }`)
  Label     `label_ADDR:`
  Pre       `ctx->pc = 0x...u;` / `ctx->downcount -= N;` lines at statement level
  Insn      `// ADDR: mnemonic` plus its body lines (up to the blank line)
  Tail      everything else at statement level (trailing `ctx->pc = ...; return;`,
            `return_dispatch_X:` with its switch, loop glue like `loop_X(ctx);` ...)
emit() reproduces the source byte for byte; roundtrip() checks a whole tree.

Each Insn/Tail gets an Effects summary: guest registers read and written (gpr/fpr/ps1 by
constant index, cr/xer/lr/ctr), whether it is a barrier (a call that may read or write any
guest register through ctx), and its control transfers (goto targets, return, dispatch).
"""
import re
from dataclasses import dataclass, field

FUNC = re.compile(r'^(static )?void ((?:func|loop)_[0-9A-Fa-f_]+)\(CPUState\* (?:restrict )?ctx\) \{$')
LABEL = re.compile(r'^(label_[0-9A-F_]+):$')
INSN = re.compile(r'^    // ([0-9A-F]{8}): (.*)$')
PRE = re.compile(r'^    (ctx->pc = 0x[0-9A-F]+u;|ctx->downcount -= \d+;)$')
GOTO = re.compile(r'\bgoto (label_[0-9A-F_]+|return_dispatch_[0-9A-F]+);')
CALL = re.compile(r'\b([A-Za-z_]\w*)\(ctx\s*[,)]')
REGREF = re.compile(r'ctx->(gpr|fpr|ps1)\[(\d+)\]|ctx->(cr|xer|lr|ctr)\b')
ASSIGN_AFTER = re.compile(r'\s*(=(?!=)|\+=|-=|\|=|&=|\^=|<<=|>>=|\*=|/=|%=|\+\+|--)')

# calls taking ctx that leave guest registers alone
SAFE_CALLS = {'mem_read8', 'mem_read16', 'mem_read32', 'mem_read64', 'mem_write8', 'mem_write16',
              'mem_write32', 'mem_write64', 'ppc_fp_available_inline', 'ppc_fma', 'ppc_fctiw',
              # inline.py renames mem_* inside a pasted leaf so the slow path is a cold function.
              # Same contract as mem_*: no guest-register side effects on the fast path.
              'cg_inl_read8', 'cg_inl_read16', 'cg_inl_read32', 'cg_inl_read64',
              'cg_inl_write8', 'cg_inl_write16', 'cg_inl_write32', 'cg_inl_write64'}
FP3 = {'ppc_fmuls', 'ppc_fadds', 'ppc_fsubs', 'ppc_fdivs', 'ppc_fmul', 'ppc_fadd', 'ppc_fsub', 'ppc_fdiv'}


def reg_name(m):
    return ('%s%s' % (m.group(1)[0].upper(), m.group(2))) if m.group(1) else m.group(3).upper()


@dataclass
class Effects:
    reads: set = field(default_factory=set)
    writes: set = field(default_factory=set)
    barrier: bool = False          # may read/write any guest register through ctx
    calls: list = field(default_factory=list)
    gotos: list = field(default_factory=list)
    returns: bool = False


def effects(lines):
    e = Effects()
    text = '\n'.join(lines)
    for m in REGREF.finditer(text):
        name = reg_name(m)
        after = text[m.end():m.end() + 4]
        if ASSIGN_AFTER.match(after):
            e.writes.add(name)
            if not re.match(r'\s*=(?!=)', after):  # compound / ++ -- also read
                e.reads.add(name)
        else:
            e.reads.add(name)
        # ++/-- written before the operand
        before = text[max(0, m.start() - 2):m.start()]
        if before in ('++', '--'):
            e.writes.add(name); e.reads.add(name)
    for c in CALL.findall(text):
        e.calls.append(c)
        if c in SAFE_CALLS:
            continue
        if c in FP3:
            continue  # handled by fp_call_effects
        if c == 'ppc_fcmp':
            e.reads.add('CR'); e.writes.add('CR'); continue
        e.barrier = True
    for m in re.finditer(r'\b(ppc_f\w+)\(ctx, (\d+)u?, (\d+)u?, (\d+)u?\);', text):
        if m.group(1) in FP3:
            d, a, b = m.group(2), m.group(3), m.group(4)
            e.reads |= {'F' + a, 'F' + b}; e.writes |= {'F' + d, 'P' + d}
    if re.search(r'ctx->(gpr|fpr|ps1)\[(?!\d+\])|ctx->(gpr|fpr|ps1)\b(?!\[)|&ctx->', text):
        e.barrier = True
    if re.search(r'ctx->msr\s*(=(?!=)|[|&^]=)', text):
        e.barrier = True  # inline mtmsr: MSR[FP] may change (regalloc's FP-check must-analysis resets at barriers)
    e.gotos = GOTO.findall(text)
    e.returns = bool(re.search(r'\breturn;', text))
    return e


@dataclass
class Item:
    kind: str            # 'switch' | 'label' | 'pre' | 'insn' | 'tail'
    lines: list
    addr: str = ''
    text: str = ''       # mnemonic text for insn
    eff: Effects = None


@dataclass
class Function:
    head: str
    name: str
    items: list


def parse_function(head, body):
    items, i, n = [], 0, len(body)
    if i < n and body[i] == '    switch (ctx->pc) {':
        j = i
        while body[j] != '    }':
            j += 1
        items.append(Item('switch', body[i:j + 1])); i = j + 1
    while i < n:
        line = body[i]
        m = LABEL.match(line)
        if m:
            items.append(Item('label', [line], addr=m.group(1)[6:])); i += 1; continue
        if PRE.match(line):
            items.append(Item('pre', [line])); i += 1; continue
        m = INSN.match(line)
        if m:
            j = i + 1
            while j < n and body[j] != '' and not LABEL.match(body[j]) and not INSN.match(body[j]):
                j += 1
            # keep the blank separator with the instruction
            while j < n and body[j] == '':
                j += 1
            it = Item('insn', body[i:j], addr=m.group(1), text=m.group(2))
            it.eff = effects(it.lines)
            items.append(it); i = j; continue
        # tail/glue: up to the next label or instruction
        j = i + 1
        while j < n and not LABEL.match(body[j]) and not INSN.match(body[j]) and not (PRE.match(body[j]) and body[j - 1] == ''):
            j += 1
        it = Item('tail', body[i:j]); it.eff = effects(it.lines)
        items.append(it); i = j
    return Function(head, FUNC.match(head).group(2), items)


def parse_file(text):
    lines = text.split('\n')
    out, i = [], 0
    while i < len(lines):
        if FUNC.match(lines[i]):
            j = i + 1
            while lines[j] != '}':
                j += 1
            out.append(parse_function(lines[i], lines[i + 1:j]))
            i = j + 1
        else:
            out.append(lines[i]); i += 1
    return out


def emit_file(parts):
    lines = []
    for p in parts:
        if isinstance(p, Function):
            lines.append(p.head)
            for it in p.items:
                lines += it.lines
            lines.append('}')
        else:
            lines.append(p)
    return '\n'.join(lines)


if __name__ == '__main__':
    import os, sys, collections
    d = sys.argv[1]
    files = sorted(f for f in os.listdir(d) if f.startswith('func_') and f.endswith('.c'))
    bad = 0; stats = collections.Counter(); calls = collections.Counter()
    for f in files:
        s = open(os.path.join(d, f)).read()
        parts = parse_file(s)
        if emit_file(parts) != s:
            bad += 1
            if bad <= 3: print('roundtrip mismatch', f)
        for p in parts:
            if isinstance(p, Function):
                stats['functions'] += 1
                for it in p.items:
                    stats[it.kind] += 1
                    if it.eff and it.eff.barrier:
                        stats['barrier_' + it.kind] += 1
                        for c in it.eff.calls:
                            if c not in SAFE_CALLS and c not in FP3: calls[c] += 1
    print('files', len(files), 'roundtrip mismatches', bad)
    print(dict(stats))
    print('barrier calls', calls.most_common(12))
