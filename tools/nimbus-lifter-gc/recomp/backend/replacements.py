# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Emit replacement dispatch from metadata; wrapper implementations are external."""

from ..replacements import Registry


def declarations(*, chain=False):
    """Public declarations for inclusion in generated.h or a sibling header."""
    return '''/* One enable table covers matched C and hand/native units. */
#define NIMBUS_CONTROL_PRIMARY 0u
#define NIMBUS_CONTROL_HAND 1u
extern unsigned nimbus_control_count, nimbus_hand_count;
extern const u32 nimbus_control_addresses[];
extern const unsigned char nimbus_control_roles[];
int nimbus_hand_index(u32 address);
int nimbus_control_index(u32 address, unsigned role);
int nimbus_control_set_role(u32 address, unsigned role, int enabled);
void nimbus_control_disable_address(u32 address);
extern unsigned nimbus_replacement_count;
extern const u32 nimbus_replacement_addresses[];
extern unsigned char nimbus_replacement_enabled_flags[];
extern unsigned long nimbus_replacement_hits[];
void nimbus_replacements_init(void);
int nimbus_dispatch_replacement(NimbusCPU *cpu, u32 address);
int nimbus_replacement_index(u32 address);
int nimbus_replacement_enabled(u32 address);
int nimbus_replacement_has_calls(u32 address);
int nimbus_replacement_allow_direct(u32 address);
int nimbus_replacement_leaf_kind(u32 address);
extern ''' + ('const ' if chain else '') + '''unsigned hy_repl_count;
extern const u32 hy_repl_addrs[];
extern unsigned char hy_enabled[];
extern const unsigned char sagas_hybrid_has_calls[];
extern unsigned long hy_repl_hits[];
extern const u32 hy_range_starts[];
'''


def _array(name, ctype, values, const=False):
    rows = list(values)
    length = max(1, len(rows))
    body = ", ".join(rows) if rows else "0"
    return f'NIMBUS_REPL_EXPORT {"const " if const else ""}{ctype} {name}[{length}] = {{{body}}};\n'


def emit(registry: Registry, range_starts=(), *, chain=False):
    """Standalone C unit; caller links declared wrapper source files separately.

    range_starts is the complete emitted function-start list. It is kept distinct
    from replacement addresses because old consumers use both tables.
    """
    entries = registry.entries
    controls = registry.controls
    hybrid_bridge = bool(registry.context.get('bridge_inputs'))
    matched = entries[:registry.legacy_count]
    starts = tuple(range_starts)
    if any(type(x) is not int or x < 0 or x > 0xFFFFFFFF or x & 3 for x in starts):
        raise ValueError("range starts must be aligned u32 addresses")
    starts = tuple(sorted(set(starts)))
    if registry.legacy_count and not starts:
        raise ValueError("legacy replacement dispatch needs the emitted function range starts")
    lines = ['/* Nimbus replacement dispatch. Generated from metadata, not wrapper bodies. */',
             '#include "generated.h"', '#include <ctype.h>', '#include <stdlib.h>',
             '#include <string.h>',
             '#define NIMBUS_REPL_EXPORT __attribute__((visibility("default")))',
             '#ifndef NIMBUS_CONTROL_PRIMARY', '#define NIMBUS_CONTROL_PRIMARY 0u',
             '#define NIMBUS_CONTROL_HAND 1u', '#endif',
             'void nimbus_control_disable_address(u32 address);', '']
    lines.extend(f'extern int {e.wrapper}(NimbusCPU *cpu);' for e in entries if e.needs_dispatch)
    lines.append('')
    lines.append(f'NIMBUS_REPL_EXPORT unsigned nimbus_replacement_count = {len(entries)}u;')
    qualifier = 'const ' if chain else ''
    lines.append(f'NIMBUS_REPL_EXPORT {qualifier}unsigned hy_repl_count = {len(matched)}u;')
    lines.append(f'NIMBUS_REPL_EXPORT unsigned nimbus_control_count = {len(controls)}u;')
    lines.append(f'NIMBUS_REPL_EXPORT unsigned nimbus_hand_count = {len(registry.raw_hands)}u;')
    lines.append(_array('nimbus_control_addresses', 'u32',
                        (f'0x{e.address:08X}u' for e in controls), True))
    # Role bytes identify primary/suffix table regions. A historical kind=hand
    # primary row keeps its old byte; HAND lookup also aliases that same byte.
    lines.append(_array('nimbus_control_roles', 'unsigned char',
                        ['0'] * len(entries) + ['1'] * len(registry.hand_attachments), True))
    lines.append(_array('nimbus_replacement_addresses', 'u32',
                        (f'0x{e.address:08X}u' for e in entries), True))
    lines.append(_array('hy_repl_addrs', 'u32',
                        (f'0x{e.address:08X}u' for e in matched), True))
    lines.append(_array('hy_range_starts', 'u32',
                        (f'0x{x:08X}u' for x in starts), True))
    lines.append(f'NIMBUS_REPL_EXPORT unsigned nimbus_range_start_count = {len(starts)}u;')
    lines.append(_array('nimbus_replacement_enabled_flags', 'unsigned char',
                        ('1' if e.default_enabled else '0' for e in controls)))
    lines.append(f'extern unsigned char hy_enabled[{max(1,len(matched))}] '
                 '__attribute__((alias("nimbus_replacement_enabled_flags"),visibility("default")));')
    lines.append(_array('nimbus_replacement_has_calls_flags', 'unsigned char',
                        ('1' if e.has_calls else '0' for e in entries), True))
    lines.append(_array('sagas_hybrid_has_calls', 'unsigned char',
                        ('1' if e.has_calls else '0' for e in matched), True))
    lines.append(_array('nimbus_replacement_leaf_flags', 'unsigned char',
                        ('1' if e.leaf else '0' for e in entries), True))
    lines.append(_array('nimbus_replacement_dispatch_flags', 'unsigned char',
                        ('1' if e.needs_dispatch else '0' for e in entries), True))
    lines.append(_array('nimbus_replacement_hits', 'unsigned long',
                        ('0' for _ in entries)))
    lines.append(f'extern unsigned long hy_repl_hits[{max(1,len(entries))}] '
                 '__attribute__((alias("nimbus_replacement_hits"),visibility("default")));')
    if hybrid_bridge:
        lines.append('extern void sagas_hybrid_init(void);')
        lines.append('extern int sagas_hybrid_dispatch(NimbusCPU *, u32);')
    lines.append('''
static int nimbus_replacements_ready;
NIMBUS_REPL_EXPORT void nimbus_replacements_init(void) {
    if (nimbus_replacements_ready) return;
    nimbus_replacements_ready = 1;
    const char *disable = getenv("HY_DISABLE");
    if (!disable || !*disable) return;
    while (*disable && (isspace((unsigned char)*disable) || *disable == ',' || *disable == ';'))
        ++disable;
    if (strncmp(disable, "all", 3) == 0) {
        const char *tail = disable + 3;
        while (*tail && (isspace((unsigned char)*tail) || *tail == ',' || *tail == ';')) ++tail;
        if (!*tail) {
            for (unsigned i = 0; i < nimbus_control_count; ++i)
                nimbus_replacement_enabled_flags[i] = 0;
            return;
        }
    }
    while (*disable) {
        while (*disable && (isspace((unsigned char)*disable) || *disable == ',' || *disable == ';'))
            ++disable;
        if (!*disable) break;
        const char *token = disable;
        while (*disable && !isspace((unsigned char)*disable) && *disable != ',' && *disable != ';')
            ++disable;
        const char *digits = token;
        if (disable - token >= 2 && token[0] == '0' && (token[1] == 'x' || token[1] == 'X'))
            digits += 2;
        if (digits == disable || disable - digits > 8) continue;
        const char *check = digits;
        while (check < disable && isxdigit((unsigned char)*check)) ++check;
        if (check != disable) continue;
        const u32 value = (u32)strtoul(digits, NULL, 16);
        nimbus_control_disable_address(value);
    }
}
/* The host may inspect hy_enabled before the first guest dispatch. */
static void __attribute__((constructor)) nimbus_replacements_start(void) {
    nimbus_replacements_init();
'''+('    sagas_hybrid_init();\n' if hybrid_bridge else '')+'''}
NIMBUS_REPL_EXPORT int nimbus_replacement_index(u32 address) {
    switch (address) {
''')
    lines.extend(f'    case 0x{entry.address:08X}u: return {index};'
                 for index, entry in enumerate(entries))
    lines.append('    default: return -1;\n    }\n}\n')
    lines.append('NIMBUS_REPL_EXPORT int nimbus_hand_index(u32 address) {\n    switch (address) {')
    lines.extend(f'    case 0x{entry.address:08X}u: return {registry.hand_control_index(entry.address)};'
                 for entry in registry.raw_hands)
    lines.append('    default: return -1;\n    }\n}\n')
    lines.append('''
NIMBUS_REPL_EXPORT int nimbus_control_index(u32 address, unsigned role) {
    if (role == NIMBUS_CONTROL_PRIMARY) return nimbus_replacement_index(address);
    if (role == NIMBUS_CONTROL_HAND) return nimbus_hand_index(address);
    return -1;
}
NIMBUS_REPL_EXPORT int nimbus_control_set_role(u32 address, unsigned role, int enabled) {
    nimbus_replacements_init();
    const int i = nimbus_control_index(address, role);
    if (i < 0) return 0;
    nimbus_replacement_enabled_flags[i] = (unsigned char)(enabled != 0);
    return 1;
}
NIMBUS_REPL_EXPORT void nimbus_control_disable_address(u32 address) {
    for (unsigned i = 0; i < nimbus_control_count; ++i)
        if (nimbus_control_addresses[i] == address) nimbus_replacement_enabled_flags[i] = 0;
}
NIMBUS_REPL_EXPORT int nimbus_replacement_enabled(u32 address) {
    nimbus_replacements_init();
    int i = nimbus_replacement_index(address);
    return i >= 0 && nimbus_replacement_enabled_flags[i];
}
NIMBUS_REPL_EXPORT int nimbus_replacement_has_calls(u32 address) {
    int i = nimbus_replacement_index(address);
    return i >= 0 && nimbus_replacement_has_calls_flags[i];
}
NIMBUS_REPL_EXPORT int nimbus_replacement_allow_direct(u32 address) {
    int i = nimbus_replacement_index(address);
    if (i < 0) return 1;
    nimbus_replacements_init();
    return !nimbus_replacement_enabled_flags[i] || !nimbus_replacement_dispatch_flags[i];
}
NIMBUS_REPL_EXPORT int nimbus_replacement_leaf_kind(u32 address) {
    int i = nimbus_replacement_index(address);
    if (i < 0) return 0;
    nimbus_replacements_init();
    return nimbus_replacement_enabled_flags[i] && nimbus_replacement_leaf_flags[i];
}
''')
    if hybrid_bridge:
        lines.append('''NIMBUS_REPL_EXPORT int nimbus_dispatch_replacement(NimbusCPU *cpu, u32 address) {
    /* The bridge owns has-calls fibers, leaf calls, hit counts and fallback. */
    if (!nimbus_replacement_enabled(address)) return 0;
    cpu->pc = address;
    return sagas_hybrid_dispatch(cpu, address);
}
''')
    else:
        lines.append('''NIMBUS_REPL_EXPORT int nimbus_dispatch_replacement(NimbusCPU *cpu, u32 address) {
    nimbus_replacements_init();
    (void)cpu;
    switch (address) {
''')
        for index, entry in enumerate(entries):
            if not entry.needs_dispatch:
                continue
            lines.append(f'    case 0x{entry.address:08X}u:\n'
                         f'        if (nimbus_replacement_enabled_flags[{index}] && {entry.wrapper}(cpu)) {{\n'
                         f'#if defined(SAGAS_BRIDGE_STATS) || defined(NIMBUS_REPLACEMENT_STATS)\n'
                         f'            ++nimbus_replacement_hits[{index}];\n'
                         f'#endif\n'
                         f'            return 1;\n'
                         f'        }}\n'
                         f'        return 0;')
        lines.append('    default: return 0;\n    }\n}\n')
    return '\n'.join(lines)
