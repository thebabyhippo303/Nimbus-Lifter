# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Generate guarded branchy units from owned typed IR, never generated C text.

The published runtime guarantees that main-RAM aliases share backing storage.
The guarded transaction rejects journals/counters before its first read, retains
accessor calls, buffers stores with byte-accurate overlap forwarding, and restores
host FP state on refusal. Reservation-changing instructions, unknown helpers,
dispatcher hooks and non-RAM accesses cannot commit. No unit is activated here.
"""
from pathlib import Path
import re

from recomp.backend.cprint import Printer, emit, expression
from recomp.ir.effects import Effects, runtime_table
from recomp.ir.ops import Node
from recomp.ir.verify import verify
from recomp.passes.promote import _walk
from recomp.passes.promote_state import promote_state
from recomp.passes.dcpromote import dcpromote

VERSION = 1
SUPPORTED_VERSIONS = (1, 2)
MEMORY = re.compile(r'nimbus_mem_(read|write)(8|16|32|64)(?:_io|_nogp)?\Z')
FP_CHECKS = {'nimbus_ppc_fp_available', 'nimbus_ppc_fp_available_inline'}
PURE = Effects(frozenset(), frozenset(), False, False, False)


class TransactionEffects:
    def __init__(self, original):
        self.original = original
    def lookup(self, name):
        self.original.lookup(name)  # Missing effects never become pure.
        return PURE if MEMORY.fullmatch(name) or name in FP_CHECKS else self.original.lookup(name)


def permitted_call(name, effects):
    effect = effects.lookup(name)
    return (name.startswith(('nimbus_ppc_f', 'nimbus_ppc_ps_')) or name == 'nimbus_ppc_set_xer_ov') and \
           '*' not in effect.reads and '*' not in effect.writes and not effect.may_dispatch and not effect.gather_pipe


def printer_type(effects, version=1):
    frame = 'NimbusHandTx' if version == 1 else 'NimbusHandTx2'
    prefix = 'nimbus_hand_tx' if version == 1 else 'nimbus_hand_tx2'
    class TransactionPrinter(Printer):
        def refuse(self):
            self.line(f'(({frame} *)cpu)->failed = true;', producer='hand-gen-br', ir_op='hand_refuse')
            self.line('return;', producer='hand-gen-br', ir_op='hand_refuse')

        def nodes(self, nodes):
            for node in nodes:
                if node.op == 'observe_indirect':
                    if version == 1:
                        self.refuse()
                    else:
                        target, continuation, low, high = node.args
                        self.line(f'if ((u32)({expression(target)} - 0x{low:08X}u) > 0x{high-low:X}u) {{',
                                  producer='hand-gen-br', ir_op='hand_defer_indirect')
                        self.indent += 1
                        self.line(f'(({frame} *)cpu)->indirect = true;')
                        self.line(f'(({frame} *)cpu)->indirect_target = {expression(target)};')
                        self.line(f'(({frame} *)cpu)->indirect_return = {expression(continuation)};')
                        self.indent -= 1; self.line('}')
                    continue
                if node.op != 'call':
                    super().nodes([node])
                    continue
                name, args = node.args
                memory = MEMORY.fullmatch(name)
                if memory:
                    direction, bits = memory.groups(); width = int(bits) // 8
                    address = expression(args[0])
                    if direction == 'read':
                        if node.result is None or len(args) != 1:
                            raise ValueError('unexpected memory read IR signature')
                        temporary = 'n_tx_' + expression(node.result)
                        self.line(f'u64 {temporary};', producer='hand-gen-br', ir_op='hand_read')
                        self.line(f'if (!{prefix}_read(({frame} *)cpu, {address}, {width}u, &{temporary})) return;',
                                  producer='hand-gen-br', ir_op='hand_read')
                        self.line(f'const {node.result.type.value} {expression(node.result)} = ({node.result.type.value}){temporary};',
                                  producer='hand-gen-br', ir_op='hand_read')
                    else:
                        if node.result is not None or len(args) != 2:
                            raise ValueError('unexpected memory write IR signature')
                        self.line(f'if (!{prefix}_write(({frame} *)cpu, {address}, {width}u, (u64)({expression(args[1])}))) return;',
                                  producer='hand-gen-br', ir_op='hand_write')
                elif name in FP_CHECKS:
                    if node.result is None:
                        raise ValueError('FP check must produce a result')
                    # A preceding exact FP helper can change MSR on an
                    # exception path. Entry FP availability alone is not enough.
                    self.line('if (!(cpu->msr & NIMBUS_MSR_FP)) {', producer='hand-gen-br', ir_op='hand_fp_guard')
                    self.indent += 1; self.refuse(); self.indent -= 1
                    self.line('}', producer='hand-gen-br', ir_op='hand_fp_guard')
                    self.line(f'const {node.result.type.value} {expression(node.result)} = true;',
                              producer='hand-gen-br', ir_op='hand_fp_guard')
                elif permitted_call(name, effects):
                    super().nodes([node])
                else:
                    if node.result is not None:
                        self.line(f'const {node.result.type.value} {expression(node.result)} = ({node.result.type.value})0;',
                                  producer='hand-gen-br', ir_op='hand_refuse')
                    self.refuse()
    return TransactionPrinter


def generate(function, option_hash, effects=None, *, version=1, entry_guard=None, prefix_source='', handled_entries=None):
    if version not in SUPPORTED_VERSIONS:
        raise ValueError('unsupported gen_br version')
    effects = runtime_table() if effects is None else effects
    verify(function, effects)
    if function.promoted_slots or function.dc_local:
        raise ValueError('hand generator takes raw owned IR; it owns its local-state lowering')
    def validate_observers(nodes):
        for index, node in enumerate(nodes):
            if node.op == 'observe_indirect':
                target, continuation, low, high = node.args
                if (len(nodes[index+1:]) != 1 or nodes[index+1].op != 'resume' or index < 2 or
                        nodes[index-1].op != 'write' or nodes[index-1].args != ('pc', target) or
                        nodes[index-2].op != 'write' or nodes[index-2].args != ('lr', continuation) or
                        not function.return_points or low != min(function.return_points) or high != max(function.return_points)):
                    raise ValueError('indirect observer is not a proven immediate-resume tail')
            if node.op == 'if':
                validate_observers(node.args[1]); validate_observers(node.args[2])
    for row in function.instructions:
        if version == 2:
            if any(isinstance(node, Node) and node.op == 'observe_indirect' for node in _walk(row.nodes)) and (
                    row.instruction.name != 'bclr' or not row.instruction.link):
                raise ValueError('indirect observer is not a linked-bclr observation')
            validate_observers(row.nodes)
        for item in _walk(row.nodes):
            if isinstance(item, Node) and item.op == 'write' and item.args[0] in (
                    'msr', 'ram', 'ram_size', 'ram_write_counter', 'reserve_addr', 'reserve_valid'):
                raise ValueError('transaction cannot speculate this state mutation')
    transaction_effects = TransactionEffects(effects)
    promoted = dcpromote(promote_state(function, transaction_effects), transaction_effects)
    symbol = function.range.symbol
    body, mapping = emit(promoted, option_hash, 'nimbus_hand_br_' + symbol,
                         printer_factory=printer_type(effects, version), include_header=False, linkage='static')
    runtime = Path(__file__).with_name('transaction_runtime.h' if version == 1 else 'transaction_runtime_v2.h').read_text()
    prefix = '#include "nimbus_hand.h"\n' + runtime + '\n'
    if prefix_source: prefix += prefix_source + '\n'
    frame = 'NimbusHandTx' if version == 1 else 'NimbusHandTx2'
    helper = 'nimbus_hand_tx' if version == 1 else 'nimbus_hand_tx2'
    marker = '' if version == 1 else '    if (frame.indirect) NIMBUS_TEST_INDIRECT(frame.indirect_target, frame.indirect_return);\n'
    if entry_guard is not None and not re.fullmatch(r'[A-Za-z_][A-Za-z_0-9]*', entry_guard):
        raise ValueError('entry guard must be an owned C function name')
    guard = '' if entry_guard is None else f' || !{entry_guard}(cpu)'
    entry_test = f'cpu->pc != 0x{function.range.start:08X}u'
    if handled_entries is not None:
        entries = tuple(handled_entries)
        if not entries or len(set(entries)) != len(entries) or any(
                not isinstance(at, int) or at % 4 or not function.range.start <= at < function.range.end
                for at in entries):
            raise ValueError('handled entries must be unique aligned addresses inside the function')
        entry_test = '(' + ' && '.join(f'cpu->pc != 0x{at:08X}u' for at in entries) + ')'
    wrapper = f'''
void {symbol}(NimbusCPU *cpu) {{
    {frame} frame;
    if ({entry_test}{guard} || !{helper}_begin(&frame, cpu)) {{
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        {symbol}_base(cpu);
        return;
    }}
    nimbus_hand_br_{symbol}(&frame.cpu);
    if (frame.failed) {{
        {helper}_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        {symbol}_base(cpu);
        return;
    }}
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    {helper}_commit(cpu, &frame);
{marker}}}
'''
    shift = prefix.count('\n')
    mapping = [dict(row, line=row['line'] + shift, line_end=row['line_end'] + shift) for row in mapping]
    return prefix + body + wrapper, mapping
