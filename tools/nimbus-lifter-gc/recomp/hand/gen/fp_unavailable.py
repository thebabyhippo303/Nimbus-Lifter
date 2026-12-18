# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Exact c16n FP-unavailable entry prefixes, derived from owned typed IR.

Only rows whose first semantic operation is the real runtime FP check qualify.
Retain entry PC materialization and the entire block charge before that check.
An unavailable FP unit exits there, before any numeric or memory operation.
"""
from recomp.backend.cprint import Printer
from recomp.ir.ops import Expr, Node
from recomp.ir.verify import verify
from recomp.ir.effects import runtime_table

VERSION = 1


def selected_rows(function):
    rows = []
    for row in function.instructions:
        if not row.instruction.spec.floating:
            continue
        nodes = row.nodes
        if len(nodes) < 2:
            raise ValueError('floating entry lacks FP availability prefix')
        check, exit_ = nodes[:2]
        if (check.op != 'call' or check.args[0] != 'nimbus_ppc_fp_available_inline' or
                check.result is None or exit_.op != 'if' or
                not isinstance(exit_.args[0], Expr) or exit_.args[0].op != '!' or
                exit_.args[0].args != (check.result,) or
                len(exit_.args[1]) != 1 or exit_.args[1][0].op != 'return' or exit_.args[2]):
            raise ValueError('floating entry no longer has an immediate unavailable exit')
        rows.append(row)
    if not rows:
        raise ValueError('no unavailable entries')
    return rows


def generate(function, option_hash, effects=None, *, version=1):
    if version != VERSION or function.range.start != 0x802D5780:
        raise ValueError('FP-unavailable generator is bound to ReverbSTDCallback version1')
    effects = runtime_table() if effects is None else effects
    verify(function, effects)
    if function.promoted_slots or function.dc_local or function.cycle_regions:
        raise ValueError('FP-unavailable generator requires raw cycle accounting')
    rows = selected_rows(function)
    p = Printer()
    p.line('/* Owned IR FP-unavailable prefixes; identity ' + option_hash + ' */')
    p.line('#include "nimbus_hand.h"')
    p.line('#ifndef NIMBUS_HAND_TX_AUDIT')
    p.line('#define NIMBUS_HAND_TX_AUDIT(cpu, accepted) ((void)0)')
    p.line('#endif')
    symbol = function.range.symbol
    p.line(f'void {symbol}(NimbusCPU *cpu) {{'); p.indent += 1
    p.line('if (NIMBUS_HAND_FORCE_FALLBACK || (cpu->msr & NIMBUS_MSR_FP) || cpu->exception ||')
    p.line('        nimbus_ppc_mem_write_journal || cpu->ram_write_counter) {'); p.indent += 1
    p.line('NIMBUS_HAND_TX_AUDIT(cpu, 0);'); p.line(f'{symbol}_base(cpu);'); p.line('return;')
    p.indent -= 1; p.line('}')
    p.line('switch (cpu->pc) {'); p.indent += 1
    for row in rows:
        at = row.instruction.address
        p.metadata = {'address': f'{at:08X}', 'producer': 'hand-fp-unavailable'}
        p.line(f'case 0x{at:08X}u: {{'); p.indent += 1
        p.line('NIMBUS_HAND_TX_AUDIT(cpu, 1);')
        if row.materialize_pc: p.line(f'cpu->pc = 0x{at:08X}u;')
        if row.cost: p.line(f'cpu->downcount -= {row.cost};')
        p.nodes(row.nodes[:2]); p.line('return;')
        p.indent -= 1; p.line('}')
    p.line('default: NIMBUS_HAND_TX_AUDIT(cpu, 0);')
    p.line(f'{symbol}_base(cpu); return;')
    p.indent -= 1; p.line('}'); p.indent -= 1; p.line('}')
    return '\n'.join(p.lines) + '\n', p.mapping
