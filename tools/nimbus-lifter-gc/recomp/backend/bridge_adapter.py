# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Adapt independently owned hybrid bridge sources to the Nimbus module ABI.

Only interface includes and names are changed. The external bridge, callback
runtime, and Boost fiber implementation remain private build inputs. This module
contains no guest implementation or legacy generated replacement template.
"""

import hashlib
from pathlib import Path
import re


def _include(source, old_name, new_name):
    pattern = rf'^#include "(?:[^"\n]*/)?{re.escape(old_name)}"[ \t]*$'
    source, count = re.subn(pattern, f'#include "{new_name}"', source, flags=re.M)
    if count != 1:
        raise ValueError(f"expected one {old_name} include, found {count}")
    return source


def adapt_rt_header(source):
    """The owned fast callback declarations, with Nimbus CPU types."""
    return _include(source, "cpu.h", "generated.h")


def adapt_prelude_header(source):
    """Keep the owned wrapper helper rules but bind them to Nimbus interfaces."""
    source = _include(source, "cpu.h", "generated.h")
    return _include(source, "hy_rt.h", "nimbus_hy_rt.h")


def adapt_hy_rt(source):
    """Use the own module dispatcher for guest callbacks from matched C."""
    source = _include(source, "generated.h", "generated.h")
    source = _include(source, "hy_rt.h", "nimbus_hy_rt.h")
    source, count = re.subn(r'(?m)^#include <stdio\.h>$',
                            '#include <stdio.h>\n#include "nimbus_allocator_trace.h"', source)
    if count != 1:
        raise ValueError("callback runtime stdio include shape changed")
    source, count = re.subn(r'\bdolrecomp_call\b', "nimbus_call", source)
    if count != 1:
        raise ValueError(f"expected one callback dispatcher call, found {count}")
    marshal_index = [0]
    def trace_marshal(match):
        marshal_index[0] += 1
        phase = "callback-marshal" if marshal_index[0] == 1 else "direct-marshal"
        return match[0] + f'\n    NIMBUS_ALLOC_TRACE(ctx, target, "{phase}");'
    source, count = re.subn(r'(?m)^    hy_marshal_args\(ctx, nint, iargs, nflt, fargs\);$',
                            trace_marshal, source)
    if count != 2:
        raise ValueError("callback/direct marshalling shape changed")
    restore_index = [0]
    def trace_restore(match):
        restore_index[0] += 1
        phase = "callback" if restore_index[0] == 1 else "direct"
        return (f'    NIMBUS_ALLOC_TRACE(ctx, target, "{phase}-return");\n' +
                match[0] + f'\n    NIMBUS_ALLOC_TRACE(ctx, target, "{phase}-restored");')
    source, count = re.subn(r'(?m)^    hy_depth--;\n    ctx->lr = save_lr;$',
                            trace_restore, source)
    if count != 2:
        raise ValueError("callback/direct return shape changed")
    return source


def adapt_bridge(source):
    """Remove old generated metadata and old CPU-header paths from owned bridge."""
    source = _include(source, "cpu.h", "generated.h")
    source = _include(source, "hy_rt_fast.h", "nimbus_hy_rt.h")
    source = _include(source, "dc_yield_reach.h", "dc_yield_reach.h")
    source, count = re.subn(r'(?m)^#include <stddef\.h>$',
                            '#include <stddef.h>\n#include "nimbus_allocator_trace.h"', source)
    if count != 1:
        raise ValueError("bridge stddef include shape changed")
    replacements = (
        (r'^typedef struct \{ void\* context; void\* data; \} SagasTransfer;$',
         'typedef struct SagasTransfer {\n    void *context;\n    void *data;\n} SagasTransfer;'),
        (r'^typedef struct \{ void\* uc; void\* stack; int state, depth; u32 parked_fpscr; unsigned dcdepth; \} Fiber;[^\n]*$',
         'typedef struct Fiber {\n    void *uc;\n    void *stack;\n    int state;\n    int depth;\n    u32 parked_fpscr;\n    unsigned dcdepth;\n} Fiber;'),
        (r'^typedef struct \{ u32 target; unsigned char is_repl; int r; void\* fn; \} HyDlEntry;$',
         'typedef struct HyDlEntry {\n    u32 target;\n    unsigned char is_repl;\n    int r;\n    void *fn;\n} HyDlEntry;'),
    )
    for pattern, replacement in replacements:
        source, count = re.subn(pattern, replacement, source, flags=re.M)
        if count != 1:
            raise ValueError(f"bridge declaration shape changed: {pattern}")
    source, count = re.subn(
        r'(?m)^static Fiber fibers\[MAX_FIBERS\];$',
        'static Fiber fibers[MAX_FIBERS];\nstatic unsigned char nimbus_fiber_handled[MAX_FIBERS];', source)
    if count != 1:
        raise ValueError("bridge fiber-result storage shape changed")
    source, count = re.subn(r'(?m)^ default:return 0;\n \}\n\}',
                            ' default: break;\n }\n return 0;\n}', source)
    if count != 1:
        raise ValueError("bridge yield-point default changed")
    # The selected core exports these bytes from our registry unit instead.
    source, count = re.subn(
        r'(?m)^const unsigned char sagas_hybrid_has_calls\[\]\s*=\s*\{[^}]*\};\n',
        '', source)
    if count != 1:
        raise ValueError("bridge call-metadata definition changed")
    source, count = re.subn(
        r'(?m)^_Static_assert\(sizeof\(sagas_hybrid_has_calls\)==\d+,"replacement call metadata"\);\n',
        '', source)
    if count != 1:
        raise ValueError("bridge call-metadata assertion changed")
    # The old sagas_dispatch entered replacements itself. Our compatibility
    # dispatcher intentionally owns only host/generated fallback, so the first
    # fiber entry must call the selected wrapper before that fallback.
    source, count = re.subn(
        r'(?m)^  sagas_dispatch\(guest,guest->pc\);\n  fibers\[active\]\.state=0;',
        '''  const u32 entry_pc=guest->pc;
  const int entry_replacement=replacement(entry_pc);
  int handled;
  if(entry_replacement>=0){
   BSTAT(hy_repl_hits[entry_replacement]++);
   handled=hy_fn_table[entry_replacement](guest);
   if(!handled)handled=sagas_dispatch(guest,entry_pc);
  }else handled=sagas_dispatch(guest,entry_pc);
  nimbus_fiber_handled[active]=(unsigned char)handled;
  fibers[active].state=0;''', source)
    if count != 1:
        raise ValueError("bridge fiber entry dispatch shape changed")
    source, count = re.subn(
        r'(?m)^ active=-1;hy_depth=0;sagas_dc_depth=dd;\n return 1;\n}',
        ''' const int handled=fibers[k].state==0 ? nimbus_fiber_handled[k] : 1;
 active=-1;hy_depth=0;sagas_dc_depth=dd;
 return handled;
}''', source)
    if count != 1:
        raise ValueError("bridge fiber return shape changed")
    source, count = re.subn(r'hy_fn_table\[([^\]]+)\]\((ctx|guest)\)',
                            r'NIMBUS_BRIDGE_CALL(\2,hy_fn_table[\1])', source)
    if count != 7:
        raise ValueError(f"bridge wrapper call count changed: {count}")
    source, count = re.subn(r'\(\(int \(\*\)\(CPUState\*\)\)fn\)\(ctx\)',
                            'NIMBUS_BRIDGE_CALL(ctx,((int (*)(CPUState*))fn))', source)
    if count != 1:
        raise ValueError("bridge direct wrapper call shape changed")
    return source


def emit_fn_table(registry):
    """Bridge function pointers in the exact legacy replacement index order."""
    entries = registry.entries[:registry.legacy_count]
    lines = ['/* Nimbus bridge function table; declarations only, bodies external. */',
             '#include "generated.h"']
    lines.extend(f'extern int {entry.wrapper}(CPUState *);' for entry in entries)
    count = max(1, len(entries))
    values = ',\n'.join(f'    {entry.wrapper}' for entry in entries) if entries else '    0'
    lines.append(f'int (*const hy_fn_table[{count}])(CPUState *) = {{\n{values}\n}};')
    return '\n'.join(lines) + '\n'


def emit_allocator_trace_header():
    return '''/* Diagnostic allocator trace; compiled away completely by default. */
#ifndef NIMBUS_ALLOCATOR_TRACE_H
#define NIMBUS_ALLOCATOR_TRACE_H
#ifdef NIMBUS_ALLOCATOR_TRACE
void nimbus_allocator_trace_event(CPUState *, u32, const char *);
static inline int nimbus_allocator_trace_wrapper_call(CPUState *cpu, int (*fn)(CPUState *)) {
    const u32 target = cpu->pc;
    nimbus_allocator_trace_event(cpu, target, "wrapper-enter");
    const int handled = fn(cpu);
    nimbus_allocator_trace_event(cpu, target, handled ? "wrapper-return" : "wrapper-declined");
    return handled;
}
#define NIMBUS_BRIDGE_CALL(cpu, fn) nimbus_allocator_trace_wrapper_call((cpu), (fn))
#define NIMBUS_ALLOC_TRACE(cpu, target, phase) nimbus_allocator_trace_event((cpu), (target), (phase))
#else
#define NIMBUS_BRIDGE_CALL(cpu, fn) ((fn)(cpu))
#define NIMBUS_ALLOC_TRACE(cpu, target, phase) ((void)0)
#endif
#endif
'''


def emit_allocator_trace_impl():
    return '''
#ifdef NIMBUS_ALLOCATOR_TRACE
#include <stdio.h>
#include <string.h>
static unsigned nimbus_allocator_trace_count;
static int nimbus_allocator_trace_target(u32 target) {
    switch (target) {
    case 0x800E04B4u: case 0x801842C4u:
    case 0x80184348u: case 0x80181960u: case 0x80183B0Cu:
    case 0x80185CF8u: case 0x80185D44u: case 0x801821FCu: return 1;
    default: return 0;
    }
}
static int nimbus_allocator_trace_global(CPUState *cpu, u32 address, u32 *value) {
    const u32 offset = ppc_ram_offset(address);
    if (!cpu || !cpu->ram || cpu->ram_size < 4 || offset > cpu->ram_size - 4) return 0;
    const unsigned char *bytes = cpu->ram + offset;
    *value = ((u32)bytes[0] << 24) | ((u32)bytes[1] << 16) |
             ((u32)bytes[2] << 8) | (u32)bytes[3];
    return 1;
}
void nimbus_allocator_trace_event(CPUState *cpu, u32 target, const char *phase) {
    if (!nimbus_allocator_trace_target(target) || nimbus_allocator_trace_count >= 262144u) return;
    u32 heap_active = 0, heap_id = 0, arena_lo = 0;
    unsigned valid = 0;
    valid |= (unsigned)nimbus_allocator_trace_global(cpu, 0x80372A00u, &heap_active) << 0;
    valid |= (unsigned)nimbus_allocator_trace_global(cpu, 0x803DCBB0u, &heap_id) << 1;
    valid |= (unsigned)nimbus_allocator_trace_global(cpu, 0x803DCA08u, &arena_lo) << 2;
    const unsigned seq = nimbus_allocator_trace_count++;
    fprintf(stderr, "[nimbus-allocator-trace] seq=%u phase=%s target=%08X pc=%08X lr=%08X "
                    "r3=%08X r4=%08X r30=%08X downcount=%lld "
                    "heap=%08X heapid=%08X arena=%08X valid=%X\\n",
            seq, phase, target, cpu->pc, cpu->lr,
            cpu->gpr[3], cpu->gpr[4], cpu->gpr[30], (long long)cpu->downcount,
            heap_active, heap_id, arena_lo, valid);
    if (target == 0x800E04B4u &&
            (!strcmp(phase, "wrapper-enter") || !strcmp(phase, "fallback-enter"))) {
        const u32 descriptor = cpu->gpr[4];
        u32 word0 = 0, word4 = 0, word12 = 0;
        unsigned descriptor_valid = 0;
        descriptor_valid |= (unsigned)nimbus_allocator_trace_global(cpu, descriptor, &word0) << 0;
        descriptor_valid |= (unsigned)nimbus_allocator_trace_global(cpu, descriptor + 4u, &word4) << 1;
        descriptor_valid |= (unsigned)nimbus_allocator_trace_global(cpu, descriptor + 12u, &word12) << 2;
        fprintf(stderr, "[nimbus-curve-input] seq=%u ptr=%08X word0=%08X count4=%08X word12=%08X valid=%X\\n",
                seq, descriptor, word0, word4, word12, descriptor_valid);
    }
}
#endif
'''


def emit_compat():
    """Old bridge entry points over the own dispatcher; direct leafs stay gated off.

    The bridge calls these exports while callbacks are running. A zero allow
    table causes old direct-link attempts to return to its full dispatch path;
    the Nimbus call-lowering pass can later supply an independently gated fast
    policy. No generated function or replacement body is duplicated here.
    """
    return '''/* Nimbus ABI for the owned hybrid fiber bridge. */
#include "generated.h"
#include "nimbus_allocator_trace.h"

extern void nimbus_replacements_init(void);

/* The old bridge indexes either 0x80000000 or 0x80003000 word offsets. */
unsigned char sagas_dc_allow[0x00100000u];
unsigned sagas_dc_depth;

static int sagas_dispatch_one(CPUState *cpu, u32 address) {
    NIMBUS_ALLOC_TRACE(cpu, address, "fallback-enter");
    if (ppc_host_call(cpu, address)) {
        NIMBUS_ALLOC_TRACE(cpu, address, "fallback-host");
        return 1;
    }
    const int handled = nimbus_call_original(cpu, address);
    NIMBUS_ALLOC_TRACE(cpu, address, handled ? "fallback-original" : "fallback-miss");
    return handled;
}
int sagas_dispatch(CPUState *cpu, u32 address) {
    if (sagas_dispatch_one(cpu, address)) return 1;
    return address < cpu->ram_size ? sagas_dispatch_one(cpu, address | 0x80000000u) : 0;
}
void hy_replacements_init(void) {
    nimbus_replacements_init();
}
void sagas_dispatch_direct_calls(int enabled) {
    (void)enabled;
}
void sagas_dispatch_no_direct(u32 address) {
    (void)address;
}
'''+emit_allocator_trace_impl()


def emit_support(registry, *, bridge_source, runtime_source, runtime_header,
                 prelude_header):
    """Return output filenames/text for a private hybrid build directory."""
    return {
        "nimbus_hy_rt.h": adapt_rt_header(runtime_header),
        "nimbus_allocator_trace.h": emit_allocator_trace_header(),
        "tw_prelude.h": adapt_prelude_header(prelude_header),
        "hy_rt_nimbus.c": adapt_hy_rt(runtime_source),
        "bridge_fcontext_nimbus.c": adapt_bridge(bridge_source),
        "hy_fn_table_nimbus.c": emit_fn_table(registry),
        "bridge_compat_nimbus.c": emit_compat(),
    }


def emit_support_from_registry(registry, base):
    """Verify pinned own inputs, then return adapted units for the private build dir.

    The manifest stores only original source paths and hashes; the emitted units
    are derived build outputs. The builder must also compile the recorded fiber
    source, stage bridge_yield_header beside these units, and link its recorded
    Boost archive after target and license verification.
    """
    records = registry.context.get("bridge_inputs")
    if not isinstance(records, dict) or set(records) != {
            "bridge_source", "runtime_source", "runtime_header", "prelude_header"}:
        raise ValueError("hybrid bridge needs four pinned owned source inputs")
    base = Path(base)
    content = {}
    for name, record in records.items():
        if not isinstance(record, dict):
            raise ValueError(f"invalid hybrid bridge input: {name}")
        raw_path, expected = record.get("path"), record.get("sha256")
        if not isinstance(raw_path, str) or not raw_path or not isinstance(expected, str) or \
                not re.fullmatch(r"[0-9a-f]{64}", expected):
            raise ValueError(f"hybrid bridge input lacks path and SHA-256: {name}")
        path = Path(raw_path)
        if not path.is_absolute():
            path = base / path
        if not path.is_file():
            raise ValueError(f"missing hybrid bridge input: {raw_path}")
        data = path.read_bytes()
        if hashlib.sha256(data).hexdigest() != expected:
            raise ValueError(f"hybrid bridge input SHA-256 mismatch: {raw_path}")
        content[name] = data.decode("utf-8")
    yield_path = registry.context.get("bridge_yield_header")
    yield_records = [source for source in registry.external_sources
                     if source.path == yield_path and source.role == "header"]
    if len(yield_records) != 1:
        raise ValueError("hybrid bridge yield header lacks source metadata")
    header_path = Path(yield_path)
    if not header_path.is_absolute():
        header_path = base / header_path
    if not header_path.is_file():
        raise ValueError(f"missing hybrid bridge yield header: {yield_path}")
    header_data = header_path.read_bytes()
    if hashlib.sha256(header_data).hexdigest() != yield_records[0].sha256:
        raise ValueError(f"hybrid bridge yield header SHA-256 mismatch: {yield_path}")
    result = emit_support(registry, **content)
    result["dc_yield_reach.h"] = header_data.decode("utf-8")
    return result
