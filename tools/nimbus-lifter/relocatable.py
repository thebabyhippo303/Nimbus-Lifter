# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A REL module that runs wherever the game links it.

A module is lifted at one address. The game links it where its heap has room, and that can be another place every time. The addresses a
module's C code holds are its own code and data, its BSS, and addresses of the main executable, which never move. apply() adds
nimbus_rel_delta to the first kind and nimbus_rel_bss_delta to the second. The host sets both before it runs the module: where the module
is, minus where it was lifted. nimbus_rel_place says where that was.

Case labels and the dispatch tables keep the lifted addresses, and an incoming address is moved back before it meets them. A lifted
address has to be recognizable for that, so modules are lifted at CODE and BSS, where a GameCube has no memory.
"""
from pathlib import Path
import re

# CODE is right behind the console's 24 MiB: a module calls the main executable with branches that reach 32 MiB.
# BSS is far from it, so no 64 KiB page belongs to both.
CODE, BSS = 0x81800000, 0x8A000000
_HEX = re.compile(r'(?<!\w)0x([0-9A-Fa-f]{8})[uU]?\b')
_LIS = re.compile(r'\(\(u32\)\(s32\)\((-?\d+)\) << 16\)')
_DECIMAL = re.compile(r'(?<![\w.])-?\d{9,10}(?![\w.])')


def _pages(start, size):
    """The upper halves that lis loads for an address in this range: the lower half is added as a signed number."""
    return range((start + 0x8000) >> 16, ((start + max(size, 1) - 1 + 0x8000) >> 16) + 1)


def _insert(path, after, text):
    body = path.read_text(encoding='utf-8')
    if body.count(after) != 1:
        raise ValueError(f'{path.name}: expected one {after.strip()[:60]!r}, found {body.count(after)}')
    path.write_text(body.replace(after, after + text), encoding='utf-8')


def apply(folder, base, size, bss=0, bss_size=0):
    """Rewrite the C tree of a module lifted at base. size: bytes of the module file. Returns how many addresses can move now."""
    folder = Path(folder)
    if base != CODE or bss_size and bss != BSS:
        raise ValueError(f'a relocatable module is lifted at {CODE:#x}, its BSS at {BSS:#x}')
    if size > 0x00800000 or bss_size > 0x01800000:
        raise ValueError('the module is too large to move')
    areas = [(base, size, _pages(base, size), 'nimbus_rel_delta')]
    if bss_size:
        areas.append((bss, bss_size, _pages(bss, bss_size), 'nimbus_rel_bss_delta'))
    moved = 0

    def area(address):
        # one past the end is a valid address too: loops compare with it
        return next((name for start, length, _, name in areas if start <= address <= start + length), None)

    def literal(match):
        nonlocal moved
        name = area(int(match[1], 16))
        text = match.string
        if (name is None or text.endswith('case ', max(match.start() - 5, 0), match.start())
                or text.startswith(' - DOLRECOMP_LOOKUP_BASE', match.end())):
            return match[0]
        moved += 1
        return f'(0x{match[1]}u + {name})'

    def upper(match):
        nonlocal moved
        page = int(match[1]) & 0xFFFF
        name = next((n for _, _, pages, n in areas if page in pages), None)
        if name is None:
            return match[0]
        moved += 1
        return f'({match[0]} + {name})'

    for path in sorted((folder / 'funcs').glob('*.c')):
        if path.name.startswith('sagas_dc_'):    # their targets are lifted addresses, and only meet the tables
            continue
        body = path.read_text(encoding='utf-8')
        lines = body.splitlines(keepends=True)
        for i, line in enumerate(lines):
            if line.lstrip().startswith(('//', '#')):
                continue
            for match in _DECIMAL.finditer(line):
                if area(int(match[0]) & 0xFFFFFFFF):
                    raise ValueError(f'{path.name}:{i + 1}: an address of the module in a form that cannot move: {match[0]}')
            line = _HEX.sub(literal, _LIS.sub(upper, line))
            lines[i] = line.replace('switch (ctx->pc)', 'switch (nimbus_rel_lifted(ctx->pc))')
        path.write_text(''.join(lines), encoding='utf-8')

    header = folder / 'generated.h'
    header.write_text(header.read_text(encoding='utf-8').rstrip('\n') + f'''

#ifndef NIMBUS_REL_PLACE
#define NIMBUS_REL_PLACE
extern u32 nimbus_rel_delta, nimbus_rel_bss_delta;
/* An address of this module as it was lifted. Every other address stays. */
static inline __attribute__((always_inline, unused)) u32 nimbus_rel_lifted(u32 address) {{
    return (u32)(address - (0x{base:08X}u + nimbus_rel_delta)) < 0x{size:X}u ? address - nimbus_rel_delta : address;
}}
#endif
''', encoding='utf-8')
    module = folder / 'module.c'
    module.write_text(module.read_text(encoding='utf-8').rstrip('\n') + f'''
#pragma GCC visibility push(default)
__attribute__((used)) u32 nimbus_rel_delta = 0, nimbus_rel_bss_delta = 0;
__attribute__((used)) const u32 nimbus_rel_place[4] = {{0x{base:08X}u, 0x{size:X}u, 0x{bss if bss_size else 0:08X}u, 0x{bss_size:X}u}};
#pragma GCC visibility pop
''', encoding='utf-8')

    # what comes in from outside or from a register is a real address: moved back before it is looked up
    direct = folder / 'direct.c'
    _insert(direct, 'void (*sagas_dispatch_lookup(u32 address))(CPUState*) {\n', '    address = nimbus_rel_lifted(address);\n')
    _insert(direct, 'int sagas_dispatch(CPUState* ctx, u32 address) {\n', '    address = nimbus_rel_lifted(address);\n')
    _insert(folder / 'dispatch.c', 'static int nimbus_try_call(NimbusCPU *cpu, u32 address, unsigned route) {\n', '    address = nimbus_rel_lifted(address);\n')
    calls = folder / 'funcs/sagas_dc.h'
    if calls.is_file():
        body = calls.read_text(encoding='utf-8')
        for start in ('int cp_icall_body(CPUState* ctx, u32 target, u32 ret, cp_ic_t* ic) {\n',
                      'u32 sagas_dc_site_resolve(u32 target, sagas_dc_site_t* s) {\n'):
            if body.count(start) != 1:
                raise ValueError('funcs/sagas_dc.h: ' + start.split('(')[0] + ' is not where it was')
            body = body.replace(start, start + '    target = nimbus_rel_lifted(target);\n')
        calls.write_text(body, encoding='utf-8')
    return moved
