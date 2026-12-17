# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Small declarations header; lookup data is emitted once, outside unity batches."""
from .. import VERSION


def fpfast_helpers():
    return '''/* FP mode is the existing module/host ABI flag, also set by E1. */
extern int sagas_fp_fast;
NIMBUS_HOT bool nimbus_recomp_fast_fp(void) { return sagas_fp_fast != 0; }
NIMBUS_HOT f64 nimbus_recomp_fp_operand(f64 value) {
    volatile f64 operand = value;
    return operand;
}'''


def movie_interval_declarations():
    """Canonical ABI declarations for the marker-gated movie observer."""
    return ('void sagas_movie_interval_enter(NimbusCPU *cpu);\n'
            'void sagas_movie_interval_return(NimbusCPU *cpu);')


def sc_hle_declarations():
    return ('extern int (*sagas_sc_hle)(NimbusCPU *cpu, u32 cia);\n'
            'static inline int nimbus_sc_hle_try(NimbusCPU *cpu, u32 cia) {\n'
            '    return sagas_sc_hle ? sagas_sc_hle(cpu, cia) : 0;\n'
            '}')


def emit(ranges,entry,option_hash,bases=(),extra_declarations=''):
    lines=["#ifndef NIMBUS_GENERATED_H","#define NIMBUS_GENERATED_H",
           '#include "nimbus_prelude.h"',f'#define NIMBUS_EMITTER_VERSION "{VERSION}"',
           f'#define NIMBUS_OPTIONS_HASH "{option_hash}"',f"#define NIMBUS_ENTRY_POINT 0x{entry:08X}u",
           "#ifndef NIMBUS_TEST_INDIRECT", "#define NIMBUS_TEST_INDIRECT(target, continuation) ((void)0)","#endif",
           "typedef void (*NimbusFunction)(NimbusCPU *);",
           "NimbusFunction nimbus_lookup(u32 address);",
           "int nimbus_call_original(NimbusCPU *cpu, u32 address);",
           "int nimbus_call(NimbusCPU *cpu, u32 address);",
           "u32 nimbus_run_blocks(NimbusCPU *cpu, u32 limit);",fpfast_helpers()]
    lines.extend(f"void {r.symbol}(NimbusCPU *cpu);" for r in ranges)
    lines.extend(f'__attribute__((visibility("hidden"))) void {s}_base(NimbusCPU *cpu);' for s in bases)
    if extra_declarations:lines.append(extra_declarations)
    lines.extend(["#endif",""])
    return "\n".join(lines)
