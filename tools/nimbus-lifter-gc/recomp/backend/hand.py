# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Attach a hand implementation and its hidden emitted base in one C unit."""
from pathlib import Path
import re

from ..source_paths import source_suffix


_INCLUDES={'nimbus_prelude.h','nimbus_cpu.h','cpu/cpu.h','nimbus_fp_inline.h','nimbus_hand.h'}


def validate_sources(entry):
    if not entry.sources:raise ValueError('hand unit has no source')
    for source in entry.sources:
        path=Path(source)
        if source_suffix(path) not in ('.c','.inc'):raise ValueError('hand attachment requires C source')
        if any(c in str(path) for c in ('"','\\','\n','\r')):raise ValueError('unsupported character in hand source path')
        for include in re.findall(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]',path.read_text(),re.MULTILINE):
            if include not in _INCLUDES:raise ValueError('hand source includes an unsupported header: '+include)


def attach(source,mapping,entry,index):
    """The outer guard runs before any hand code can write state.

    The unit owns its semantic preconditions. The emitted guard owns the enable
    switch and arbitrary-entry fallback, including entries used by the host.
    """
    symbol=entry.symbol;implementation='nimbus_hand_'+symbol
    entries=getattr(entry,'handled_entries',(entry.address,))
    refused=' && '.join(f'cpu->pc != 0x{address:08X}u' for address in entries)
    if len(entries)>1:refused='('+refused+')'
    lines=source.splitlines()
    # Preserve a caller's symbol override (notably production difftest's
    # -Dfunc_X=D_func_X). The unit has a private implementation name, while
    # the public wrapper must retain the caller's original macro context.
    lines.extend([f'#pragma push_macro("{symbol}")', f'#undef {symbol}',
                  f'#define {symbol} {implementation}'])
    for path in entry.sources:lines.append(f'#include "{path}"')
    lines.append(f'#undef {symbol}')
    lines.append(f'#pragma pop_macro("{symbol}")')
    first=len(lines)+1
    lines.extend([f'void {symbol}(NimbusCPU *cpu) {{',
                  f'    if ({refused} || !nimbus_replacement_enabled_flags[{index}]) {{',
                  f'        {symbol}_base(cpu);',
                  '        return;',
                  '    }',f'    {implementation}(cpu);','}'])
    mapping=list(mapping)
    metadata={'function':symbol,'symbol':symbol,'address':f'{entry.address:08X}',
              'block':f'{entry.address:08X}','opcode':None,'block_cost':0,
              'producer':'hand','ir_op':'hand_guard','op_class':'branch','memory':None}
    mapping.append(dict(metadata,source=f'funcs/{symbol}.c',line=first,line_end=len(lines)))
    for path in entry.sources:
        mapping.append(dict(metadata,source=path,line=1,line_end=max(1,len(Path(path).read_text().splitlines())),
                            symbol=implementation,ir_op='hand_body',op_class='hand'))
    return '\n'.join(lines)+'\n',mapping
