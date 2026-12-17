# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Original C ABI adapter; only field layout and exported symbol names are ABI facts."""
import re


def validate_native_provider_support(manifest):
    if manifest.get('context', {}).get('native_provider_support') is None:
        return False
    from .legacy_provider import validate_native_provider_support as validate
    return validate(manifest)


def _emit_provider_independent_support():
    from .legacy_provider import _emit_provider_independent_support as emit_support
    return emit_support()


def emit_sagas_native_support(manifest, *, canonical=None):
    context = manifest.get('context', {})
    if 'legacy_table_count' not in context and context.get('native_provider_support') is None:
        return ''
    from .legacy_provider import emit_sagas_native_support as emit_support
    return emit_support(manifest, canonical=canonical)


def emit(manifest,game, *, chain=False):
    if not re.fullmatch('[A-Z0-9]{6}',game):raise ValueError('game ID must be six uppercase letters/digits')
    canonical=manifest.get('cpu_namespace')=='nimbus-r2'
    native_provider_support=validate_native_provider_support(manifest)
    rows=manifest['functions']
    movie_sync_proto='extern void sagas_movie_interval_sync(NimbusCPU *);\n' if native_provider_support else ''
    movie_sync_call='    sagas_movie_interval_sync(cpu);\n' if native_provider_support else ''
    sc_hle_definition=('__attribute__((visibility("default"))) int (*sagas_sc_hle)(NimbusCPU *, u32);\n'
                       if 'schle' in manifest.get('options',{}).get('candidate_passes',[]) else '')
    text='''#include "generated.h"
#include <stddef.h>
''' + movie_sync_proto + '''
typedef struct { u32 begin, limit; } NimbusCodeRange;
typedef struct {
    u32 module_version, state_version, state_bytes;
    char game[8];
    u32 entry;
    int (*execute)(NimbusCPU *, u32);
    void (*restore)(NimbusCPU *);
    const NimbusCodeRange *code;
    u32 code_count;
    const NimbusCodeRange *mutable_code;
    u32 mutable_count;
    const NimbusCodeRange *functions;
    u32 function_count;
    const u64 *hashes;
    const void *relocations;
    u32 relocation_count;
} NimbusModule;
'''
    if not chain:
        text+='''
unsigned char sagas_gp_buf[NIMBUS_GP_CAP + 8];
unsigned sagas_gp_n;
int sagas_gp_direct;
unsigned char *sagas_vmem;
char sagas_fm_dep;
int sagas_fp_fast;
''' + sc_hle_definition + '''const unsigned sagas_gp_cap = NIMBUS_GP_CAP;
const unsigned long long sagas_fixed_ram_base = NIMBUS_FIXED_RAM_BASE;
#if !defined(NIMBUS_NO_FASTMEM)
const unsigned long long sagas_fastmem_base = NIMBUS_FM_BASE;
extern const int __start_cg_extable[] __attribute__((weak,visibility("hidden")));
extern const int __stop_cg_extable[] __attribute__((weak,visibility("hidden")));
const int *sagas_fastmem_extable(const int **end) {
    *end = __stop_cg_extable;
    return __start_cg_extable;
}
#endif
'''
    else:
        text+='int sagas_dispatch(NimbusCPU*, u32);\n'
    text+='''static void nimbus_restore(NimbusCPU *cpu) {
''' + movie_sync_call + '''
    nimbus_ppc_fpscr_updated(cpu);
}
static int nimbus_execute(NimbusCPU *cpu, u32 address) {
    nimbus_call_depth = 0;
''' + movie_sync_call + '''
    return ''' + ('sagas_dispatch' if chain else 'nimbus_call') + '''(cpu, address);
}
static const NimbusCodeRange nimbus_code[] = {
'''
    text+=''.join(f"    {{0x{r['start']:08X}u, 0x{r['end']:08X}u}},\n" for r in rows)
    text+='};\n'
    hashes='NULL'
    if all('guest_hash' in row for row in rows):
        text+='static const u64 nimbus_hashes[] = {\n'
        text+=''.join(f"    0x{r['guest_hash']}ull,\n" for r in rows)+'};\n'
        hashes='nimbus_hashes'
    mutable=[r for r in rows if r.get('mutable',False)]
    if mutable:
        text+='static const NimbusCodeRange nimbus_mutable[] = {\n'
        text+=''.join(f"    {{0x{r['start']:08X}u, 0x{r['end']:08X}u}},\n" for r in mutable)+'};\n'
    text+=f'''static const NimbusModule nimbus_module = {{
    3, 4, offsetof(NimbusCPU, ram_write_counter), "{game}", 0x{manifest['entry']:08X}u,
    nimbus_execute, nimbus_restore, nimbus_code, {len(rows)}, {'nimbus_mutable' if mutable else 'NULL'}, {len(mutable)},
    nimbus_code, {len(rows)}, {hashes}, NULL, 0
}};
const NimbusModule *nimbus_get_module(void) {{ return &nimbus_module; }}
const NimbusModule *staticrecomp_get_module(void) {{ return nimbus_get_module(); }}
'''
    text += emit_sagas_native_support(manifest,canonical=canonical)
    if not canonical:
        # Only this owned module string is versioned. Historical raw manifests
        # have no namespace marker and retain their old R1 source ABI.
        text=text.replace('NimbusCPU','CPUState').replace(
            'nimbus_ppc_fpscr_updated','ppc_fpscr_updated')
        text=text.replace('#if !defined(NIMBUS_NO_FASTMEM)\n',
                          '#if !defined(NIMBUS_NO_FASTMEM) && !defined(SAGAS_NO_FASTMEM)\n')
    return text
