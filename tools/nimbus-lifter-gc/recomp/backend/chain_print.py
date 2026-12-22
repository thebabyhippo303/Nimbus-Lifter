# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Print a lifted function in the chain form: the generated-C layout the owned GameCube passes read.

kit/chain's stage_a..stage_f and the cg passes parse one shape of C (cg/ir.py): `void func_X(CPUState* ctx)`,
flat `label_X:` lines, `// ADDR: mnemonic operands` comments, and per-opcode statement bodies. This printer
writes that shape from the same IR that cprint prints, so the passes run unchanged on the emitter's output.
Frame facts (block costs, materialized pc, return points, jump or exit at each branch) come from the IR;
the straight-line statement text of each opcode comes from chain_forms.json, rendered from the decoded
instruction's own fields only. Branch statements are written here from BO/BI and the IR's decision.
"""
import json
import re
import sys
from functools import lru_cache
from . import cprint
from pathlib import Path

from ..frontend.decode import rotate_mask, signed

_FORMS = None


def forms():
    global _FORMS
    if _FORMS is None:
        _FORMS = json.loads(Path(__file__).with_name('chain_forms.json').read_text())['forms']
    return _FORMS


BRANCHES = {'b', 'ba', 'bl', 'bla', 'bc', 'bca', 'bcl', 'bcla', 'blr', 'blrl', 'bclr', 'bclrl',
            'bctr', 'bctrl', 'bcctr', 'bcctrl'}
SPR_NAMES = {1: 'xer', 8: 'lr', 9: 'ctr', 18: 'dsisr', 19: 'dar', 22: 'dec', 25: 'sdr1', 26: 'srr0', 27: 'srr1',
             272: 'sprg0', 273: 'sprg1', 274: 'sprg2', 275: 'sprg3', 282: 'ear', 284: 'tbl', 285: 'tbu',
             528: 'ibat0u', 529: 'ibat0l', 530: 'ibat1u', 531: 'ibat1l', 532: 'ibat2u', 533: 'ibat2l',
             534: 'ibat3u', 535: 'ibat3l', 536: 'dbat0u', 537: 'dbat0l', 538: 'dbat1u', 539: 'dbat1l',
             540: 'dbat2u', 541: 'dbat2l', 542: 'dbat3u', 543: 'dbat3l', 912: 'gqr0', 913: 'gqr1', 914: 'gqr2',
             915: 'gqr3', 916: 'gqr4', 917: 'gqr5', 918: 'gqr6', 919: 'gqr7', 920: 'hid2', 921: 'wpar',
             922: 'dmau', 923: 'dmal', 287: 'pvr', 936: 'ummcr0', 937: 'upmc1', 938: 'upmc2', 939: 'usia',
             940: 'ummcr1', 941: 'upmc3', 942: 'upmc4', 952: 'mmcr0', 953: 'pmc1', 954: 'pmc2', 955: 'sia',
             956: 'mmcr1', 957: 'pmc3', 958: 'pmc4', 1008: 'hid0', 1009: 'hid1', 1010: 'iabr', 1013: 'dabr', 1017: 'l2cr',
             1019: 'ictc', 1020: 'thrm1', 1021: 'thrm2', 1022: 'thrm3'}
BUDGET = 'DOLRECOMP_C_LOOP_CYCLE_BUDGET'


def fields(i):
    """Every value a chain-form statement prints, computed from the instruction word and address."""
    w = i.word
    f = {'d': i.d, 'a': i.a, 'b': i.b, 'c': i.c, 'crd': i.crd, 'crs': i.crs, 'imm': i.imm, 'uimm': i.uimm,
         'spr': i.spr, 'addr': i.address, 'next': (i.address + 4) & 0xFFFFFFFF,
         'me': (w >> 1) & 31, 'nb': i.b or 32, 'simm12': signed(w, 12), 'psw': (w >> 15) & 1,
         'psi': (w >> 12) & 7, 'pswx': (w >> 10) & 1, 'psix': (w >> 7) & 7, 'crm': (w >> 12) & 255,
         'fm': (w >> 17) & 255, 'word': w, 'imm4': (w >> 12) & 15, 'sr': (w >> 16) & 15}
    if i.name in ('b','bc'):
        f['target'] = i.target
    f['mask'] = rotate_mask(i.c, (w >> 1) & 31)
    f['bimask'] = 0x80000000 >> i.a
    f['crdshift'] = 28 - 4 * i.crd
    f['crsshift'] = 28 - 4 * i.crs
    f['sh32'] = (32 - i.b) & 31
    f['imm16'] = (i.imm << 16) & 0xFFFFFFFF
    f['uimm16'] = (i.uimm << 16) & 0xFFFFFFFF
    return f


FEATURES = {
    'a0': lambda i: i.a == 0, 'b0': lambda i: i.b == 0, 'd0': lambda i: i.d == 0,
    'crd0': lambda i: i.crd == 0, 'crs0': lambda i: i.crs == 0, 'da': lambda i: i.d == i.a,
    'psw': lambda i: bool((i.word >> 15) & 1), 'pswx': lambda i: bool((i.word >> 10) & 1),
    'imm0': lambda i: i.imm == 0, 'uimm0': lambda i: i.uimm == 0, 'immneg': lambda i: i.imm < 0,
}


def mnemonic(i):
    """The mnemonic the chain form's comment names for this instruction."""
    n, w = i.name, i.word
    if n == 'unknown':
        return '.long'
    bo = i.d
    if n == 'b':
        return 'b' + ('l' if w & 1 else '') + ('a' if w & 2 else '')
    if n == 'bc':
        return 'bc' + ('l' if w & 1 else '') + ('a' if w & 2 else '')
    if n in ('bclr', 'bcctr'):
        reg = 'lr' if n == 'bclr' else 'ctr'
        return ('b' + reg if bo == 20 else n) + ('l' if w & 1 else '')
    if n == 'addi' and i.a == 0:
        return 'li'
    if n == 'addis' and i.a == 0:
        return 'lis'
    if n == 'ori' and i.d == 0 and i.a == 0 and i.uimm == 0:
        return 'nop'
    if n in ('cmp', 'cmpl', 'cmpi', 'cmpli'):
        return {'cmp': 'cmpw', 'cmpl': 'cmplw', 'cmpi': 'cmpwi', 'cmpli': 'cmplwi'}[n]
    if n in ('mfspr', 'mtspr'):
        name = SPR_NAMES.get(i.spr)
        if n == 'mtspr' and i.spr == 287:   # the processor version register is read-only: no mt alias
            name = None
        return n[:2] + name if name else n
    if n == 'mftb':
        return 'mftbu' if i.spr == 269 else 'mftb'
    if n == 'mtcrf' and ((w >> 12) & 255) == 255:
        return 'mtcr'
    return n + ('.' if i.rc else '')


def _value(kind, v):
    if kind == 'dec':
        return str(v)
    if kind == 'decu':
        return f'{v}u'
    if kind.startswith('name'):
        return f'{v & 0xFFFFFFFF:0{int(kind[4:])}X}'
    width = kind[3:].rstrip('u')
    return f'0x{v & 0xFFFFFFFF:0{int(width)}X}' + ('u' if kind.endswith('u') else '')


# A sampled spelling is safe only when every variable operand is represented.
# For remaining forms use the CPU backend's own IR printer with chain labels.
# A fixed register in a rarely observed form must never become a default.
_TABLE_OPS = frozenset("""
add add. addc adde addi addic addic. addis addze and and. andc andi.
cmpw cmpwi cmplw cmplwi cntlzw divw divwu extsb extsb. extsh extsh.
fabs fadd fadds fcmpo fcmpu fctiwz fdiv fdivs fmadd fmadds fmr fmsub
fmsubs fmul fmuls fneg fnmadds fnmsub fnmsubs frsp frsqrte fsub fsubs
isync lbz lbzu lbzx lfd lfdu lfdx lfs lfsu lfsx lha lhau lhax lhz lhzu
lhzx li lis lmw lwz lwzu lwzux lwzx mtmsr mulhw mulhwu mulli mullw
mullw. neg nop nor or or. ori oris ps_add ps_madd ps_merge00 ps_merge01
ps_merge10 ps_merge11 ps_mr ps_msub ps_mul ps_muls0 ps_muls1 ps_neg
ps_nmsub ps_sel ps_sub ps_sum0 ps_sum1 psq_l psq_st rfi rlwimi rlwinm
rlwinm. sc slw sraw srawi srawi. srw stb stbu stbx stfd stfdu stfdx
stfs stfsu stfsx sth sthu sthx stmw stw stwu stwx subf subf. subfc
subfe subfic subfze sync xor xor. xori xoris
""".split())


def table_covers(i, name):
    if name not in _TABLE_OPS or i.oe:
        return False
    if name in ('cmpwi', 'cmplw', 'cmplwi') and i.d != 0:
        return False
    if i.spec.family in ('memory', 'float_memory', 'quantized') and not i.a and name != 'lwz':
        return False
    return True


@lru_cache(maxsize=1)
def helper_names():
    # The same compatibility names prelude_rename consumes in stage D.
    path = Path(__file__).resolve().parents[2]/'chain/sagas-tools'
    sys.path.insert(0, str(path))
    try:
        from prelude_swap import NAMES
        return {native: old for old, native in NAMES}
    finally:
        sys.path.pop(0)


def _alias(match):
    name = match[0]
    if name.startswith(('nimbus_mem_', 'nimbus_ppc_')):
        return name.removeprefix('nimbus_')
    return helper_names().get(name, name)


def ir_statement(row):
    i = row.instruction
    if i.name == 'unknown' or i.fallback:
        raise ValueError(f'unsupported PowerPC instruction at {i.address:08X} ({i.word:08X})')
    p = cprint.Printer()
    p.indent = 2
    p.nodes(row.nodes)
    body = re.sub(r'\bcpu\b', 'ctx', '\n'.join(p.lines))
    body = re.sub(r'\bnimbus_[a-zA-Z0-9_]+(?=\()', _alias, body)
    if 'fallback_instruction(' in body:
        raise ValueError(f'unsupported PowerPC operation at {i.address:08X}')
    return _comment(i, '') + '\n    {\n' + body + '\n    }'


def statement(i):
    """The comment line and statement body for a straight-line instruction."""
    name = mnemonic(i)
    table = forms().get(name)
    if not table:
        raise ValueError(f'chain form: no statement form for {name} at {i.address:08X} ({i.word:08X})')
    form = next((x for x in table if x['when'] is None or FEATURES[x['when'][0]](i) == x['when'][1]), None)
    if form is None:
        raise ValueError(f'chain form: no matching {name} form at {i.address:08X} ({i.word:08X})')
    f = fields(i)
    return ''.join(p if isinstance(p, str) else _value(p[1], f[p[0]]) for p in form['parts'])


def _comment(i, operands):
    name = mnemonic(i)
    return f'    // {i.address:08X}: {name}' + (f'{" " * max(1, 8 - len(name))}{operands}' if operands else '')


def _cr_test(i):
    bo = i.d
    if bo & 16:
        return 'true'
    return f'(((ctx->cr & 0x{0x80000000 >> i.a:08X}u) != 0) == {"true" if bo & 8 else "false"})'


def _ctr_test(i):
    bo = i.d
    if bo & 4:
        return 'true'
    return f'(((ctx->ctr != 0) ? 1u : 0u) ^ {(bo >> 1) & 1}u) != 0'


def _action(i, kind, indent, target):
    pad = ' ' * indent
    if kind == 'goto':
        return [pad + f'goto label_{target:08X};']
    if kind == 'loop':
        return [pad + f'if (ctx->downcount <= -(s64){BUDGET}) {{', pad + f'    ctx->pc = 0x{target:08X}u;',
                pad + '    return;', pad + '}', pad + f'goto label_{target:08X};']
    return [pad + f'ctx->pc = 0x{target:08X}u;', pad + 'return;']


def branch(i, kind, dispatch_symbol):
    """kind: 'goto' (a jump inside the function), 'loop' (a backward jump), 'exit' (leave to the dispatcher)."""
    name = mnemonic(i)
    w = i.word
    link = bool(w & 1)
    lines = []
    if name in ('b', 'bl', 'ba', 'bla'):
        lines.append(_comment(i, f'0x{i.target:08X}'))
        lines.append('    {')
        if link:
            lines.append(f'            ctx->lr = 0x{(i.address + 4) & 0xFFFFFFFF:08X}u;')
        lines += _action(i, kind, 12, i.target)
        lines.append('    }')
        return '\n'.join(lines)
    if name.startswith('bc') and name.rstrip('la') == 'bc':
        lines.append(f'    // {i.address:08X}: {name}    {i.d}, {i.a}, 0x{i.target:08X}')
        lines.append('    {')
        if not i.d & 4:
            lines.append('        ctx->ctr--;')
        lines.append(f'        bool ctr_ok = {_ctr_test(i)};')
        lines.append(f'        bool cr_ok = {_cr_test(i)};')
        lines.append('        if (ctr_ok && cr_ok) {')
        if link:
            lines.append(f'            ctx->lr = 0x{(i.address + 4) & 0xFFFFFFFF:08X}u;')
        lines += _action(i, kind, 12, i.target)
        lines.append('        }')
        lines.append('    }')
        return '\n'.join(lines)
    reg = 'lr' if i.name == 'bclr' else 'ctr'
    if i.d == 20:
        lines.append(f'    // {i.address:08X}: {name}')
    else:
        lines.append(f'    // {i.address:08X}: {name}  {i.d}, {i.a}')
    lines.append('    {')
    lines.append(f'        u32 target = ctx->{reg} & ~3u;')
    if not i.d & 4:
        lines.append('        ctx->ctr--;')
    lines.append(f'        bool ctr_ok = {_ctr_test(i)};')
    lines.append(f'        bool cr_ok = {_cr_test(i)};')
    lines.append('        if (ctr_ok && cr_ok) {')
    if link:
        lines.append(f'            ctx->lr = 0x{(i.address + 4) & 0xFFFFFFFF:08X}u;')
    lines.append('            ctx->pc = target;')
    lines.append(f'            goto return_dispatch_{dispatch_symbol};' if dispatch_symbol and reg == 'lr' else '            return;')
    lines.append('        }')
    lines.append('    }')
    return '\n'.join(lines)


def _walk(nodes):
    for node in nodes:
        yield node
        if node.op == 'if':
            yield from _walk(node.args[1])
            yield from _walk(node.args[2] or ())


def _branch_kind(row):
    """The IR's decision for a direct branch: a jump to a label inside the function, or an exit."""
    i = row.instruction
    jumps = [n for n in _walk(row.nodes) if n.op == 'jump']
    if not jumps:
        return 'exit'
    return 'loop' if i.target <= i.address else 'goto'


def _row(out, row, dispatch, label=True, loop=None):
    """loop: None in the function body; 'head' or 'body' inside an outlined loop, where only the head charges
    the cycle cost (the loop's mid-block charges are skipped while it iterates, as cprint's n_cycle guard does)."""
    i = row.instruction
    if label:
        out.append(f'label_{i.address:08X}:')
    pc = row.materialize_pc or i.embedded
    if loop == 'head':
        if row.cost:
            out.append(f'    ctx->downcount -= {row.cost};')
        if pc:
            out.append(f'    ctx->pc = 0x{i.address:08X}u;')
    else:
        if pc:
            out.append(f'    ctx->pc = 0x{i.address:08X}u;')
        if row.cost and loop is None:
            out.append(f'    ctx->downcount -= {row.cost};')
    name = mnemonic(i)
    if name in BRANCHES:
        direct = name.rstrip('la') in ('b', 'bc')
        out.append(branch(i, _branch_kind(row) if direct else 'exit', dispatch))
    elif i.embedded:
        # Preserve data as data. Never silently execute it as a no-op.
        out.append(_comment(i, f'0x{i.word:08X}'))
        out.append('    __builtin_trap();')
    elif table_covers(i, name):
        out.append(statement(i))
    else:
        out.append(ir_statement(row))
    out.append('')


def emit(function):
    """The chain-form source of one function, from the same IR cprint prints.

    A cycle region (a single-block loop) is also written as `static void loop_HEAD`, ahead of the function; the
    function calls it at the loop head and continues at the instruction after the loop."""
    r = function.range
    dispatch = f'{r.start:08X}' if function.return_points else None
    rows = function.instructions
    regions = {head: last for head, last in function.cycle_regions}
    out = ['// Nimbus: recompiled guest function', '#include "../generated.h"', '']
    for head, last in sorted(regions.items()):
        out.append(f'static void loop_{head:08X}(CPUState* ctx) {{')
        for row in rows:
            if head <= row.instruction.address <= last:
                first = row.instruction.address == head
                _row(out, row, dispatch, label=first, loop='head' if first else 'body')
        out += [f'    ctx->pc = 0x{(last + 4) & 0xFFFFFFFF:08X}u;', '}', '']
    out += [f'void {r.symbol}(CPUState* ctx) {{', '    switch (ctx->pc) {']
    for row in rows:
        a = row.instruction.address
        out.append(f'    case 0x{a:08X}u: goto label_{a:08X};')
    out += ['    default: return;', '    }']
    for row in rows:
        a = row.instruction.address
        if a in regions:
            after = (regions[a] + 4) & 0xFFFFFFFF
            out += [f'label_{a:08X}:', f'    loop_{a:08X}(ctx);']
            if after < r.end:   # a loop that ends the function has no instruction to continue at
                out.append(f'    if (ctx->pc == 0x{after:08X}u) goto label_{after:08X};')
            out.append('    return;')
            continue
        _row(out, row, dispatch)
    out.append(f'    ctx->pc = 0x{r.end & 0xFFFFFFFF:08X}u;')
    if dispatch:
        out.append('    return;')
        out.append(f'return_dispatch_{dispatch}:')
        out.append(f'    if (ctx->downcount <= -(s64){BUDGET}) return;')
        out.append('    switch (ctx->pc) {')
        for a in function.return_points:
            out.append(f'    case 0x{a:08X}u: goto label_{a:08X};')
        out += ['    default: return;', '    }']
    out += ['}', '']
    return '\n'.join(out) + '\n'


# Primary opcodes (the top six bits of a word) that Gekko does not have. 30, 58 and 62 are 64-bit instructions.
NO_OPCODE = frozenset((0, 1, 2, 5, 6, 9, 22, 30, 58, 62))


def check_entries(image, regions, known_stops=()):
    """Decide execution from guest edges, not from a section's tiling.

    Text includes padding, pointer tables and strings. A tentative discovery
    range after a return or a data pointer alone is not an execution edge.
    A reachable unknown, including a branch into another tile, must fail, with one
    exception: a word whose primary opcode does not exist on the processor, such as an
    all-zero word. It is an illegal instruction, so the console stops there; games use
    one as an assertion. The walk ends, the word is written as a trap and reported on
    stderr. Unreachable embedded data stays identified in the manifest.
    That includes a word outside the instruction set (a constant in read-only data
    linked into text): it is written as data that traps, never as an instruction.
    A known stop (ADDR:WORD from the game's profile) is an exact word the console itself stops on: the walk
    ends there, the word must be the one named, and every listed stop must be reached.
    """
    import struct
    import sys
    from ..frontend.decode import decode
    sections = image.text
    halts = {}
    stops = {int(a, 16): int(w, 16) for a, w in (s.split(':') for s in known_stops)}
    reached = set()
    seen = set()
    pending = [image.entry]
    pending.extend(r.start for r in regions if r.kind == 'map' and r.name and r.name != r.symbol)
    while pending:
        pc = pending.pop()
        while pc not in seen:
            section = next((s for s in sections if s.address<=pc<s.end),None)
            if section is None:
                break
            seen.add(pc)
            word = struct.unpack_from('>I',section.data,pc-section.address)[0]
            if pc in stops:
                if word != stops[pc]:
                    raise ValueError(f'known stop at {pc:08X} holds {word:08X}, not {stops[pc]:08X}')
                reached.add(pc)
                break
            if word >> 26 in NO_OPCODE:
                halts[pc] = word
                break
            ins = decode(word,pc)
            if ins.name == 'unknown':
                raise ValueError(f'unknown PowerPC opcode at {pc:08X} ({ins.word:08X})')
            if ins.name in ('b','bc'):
                pending.append(ins.target)
            if ins.name == 'rfi' or (not ins.link and (ins.name == 'b' or
                    (ins.name in ('bc','bclr','bcctr') and (ins.d & 20) == 20))):
                break
            pc += 4
    if halts:
        print('note: words the game can reach that are no instruction, written as halts: ' + ' '.join(f'{a:08X}:{w:08X}' for a, w in sorted(halts.items())), file=sys.stderr)
    if set(stops) - reached:
        raise ValueError('known stops never reached: ' + ' '.join(f'{a:08X}' for a in sorted(set(stops) - reached)))
    return len(seen)


def _write_range(region):
    import hashlib
    from ..ir.build import build
    from ..ir.verify import verify
    image, target, effects, budget = _work
    fn = build(image, region, budget, native_system=True, unknown_is_data=True)   # after check_entries
    verify(fn, effects)
    text = emit(fn)
    if 'fallback_instruction(' in text:
        raise ValueError('untranslated opcode in ' + region.symbol)
    (target / 'funcs' / (region.symbol + '.c')).write_text(text, encoding='utf-8')
    return dict(symbol=region.symbol, start=region.start, end=region.end, kind=region.kind,
                name=region.name, sha256=hashlib.sha256(text.encode()).hexdigest(),
                data_words=sum(r.instruction.embedded for r in fn.instructions))


def _begin(image, target, effects, budget):
    global _work
    _work = image, target, effects, budget


def declarations(regions, entry, identity, budget):
    from . import header, replacements
    lo = regions[0].start & ~4095
    pages = (regions[-1].end - lo + 4095) >> 12
    if pages > 16384:
        raise ValueError('direct-call table spans more than 64 MiB, use the plain emitter')
    # Compatibility names are part of the interface used by the original
    # source passes. All actual lookup and CPU work is Nimbus's.
    names = f'''
#define DOLRECOMP_LOOKUP_BASE 0x{lo:08X}u
#define DOLRECOMP_LOOKUP_PAGE_SHIFT 12
#define DOLRECOMP_LOOKUP_PAGES {pages}u
#define DOLRECOMP_ENTRY_POINT NIMBUS_ENTRY_POINT
#define DOLRECOMP_C_LOOP_CYCLE_BUDGET NIMBUS_LOOP_BUDGET
#define DolRecompFunction NimbusFunction
#define dolrecomp_find_original nimbus_lookup
#define dolrecomp_call_original nimbus_call_original
#define dolrecomp_call nimbus_call
'''
    return (f'#define NIMBUS_LOOP_BUDGET {budget}\n' +
            header.emit(regions, entry, identity, (), replacements.declarations(chain=True) + names))


def write_tree(args, image, regions, image_identity, discovery):
    """Emit the unoptimized input consumed by the console's source passes."""
    from concurrent.futures import ProcessPoolExecutor
    import csv
    import hashlib
    import multiprocessing
    from ..ir.effects import runtime_table
    from .. import VERSION
    out = Path(args.out)
    if out.exists() and any(out.iterdir()):
        raise ValueError('chain output must be empty')
    (out / 'funcs').mkdir(parents=True, exist_ok=False)
    budget = args.budget or 256
    meta = dict(schema=1, version=VERSION, image=image_identity, entry=image.entry,
                cpu_namespace='nimbus-r2', function_count=len(regions), budget=budget)
    meta['reachable_words'] = check_entries(image, regions, getattr(args, 'known_stops', ()))
    params = (image, out, runtime_table('nimbus-r2'), budget)
    if args.jobs > 1 and len(regions) > 16:
        with ProcessPoolExecutor(max_workers=args.jobs, mp_context=multiprocessing.get_context('fork'),
                                 initializer=_begin, initargs=params) as pool:
            results = list(pool.map(_write_range, regions, chunksize=24))
    else:
        _begin(*params)
        results = list(map(_write_range, regions))
    from ..__main__ import guest_hash
    for r, row in zip(regions, results):
        row['guest_hash'] = guest_hash(image.read(r.start, r.end - r.start))
    meta['functions'] = results
    if discovery:
        (out/'discovery.json').write_text(json.dumps(discovery.report(), indent=1)+'\n')
    identity = hashlib.sha256(json.dumps(meta, sort_keys=True).encode()).hexdigest()
    meta['options_hash'] = identity
    (out / 'generated.h').write_text(declarations(regions, image.entry, identity, budget))
    with (out / 'ranges.tsv').open('w', newline='') as stream:
        writer = csv.writer(stream, delimiter='\t', lineterminator='\n')
        writer.writerow(['addr', 'end', 'kind', 'name'])
        for r in regions:
            writer.writerow([f'{r.start:08X}', f'{r.end:08X}', r.kind, r.name])
    (out / 'manifest.json').write_text(json.dumps(meta, indent=1, sort_keys=True)+'\n')
    print(json.dumps(dict(functions=len(results), options_hash=identity)))
