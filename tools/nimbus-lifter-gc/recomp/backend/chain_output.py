"""Connect Nimbus's chain-form tree to the existing R2 and direct-dispatch interfaces."""
from pathlib import Path
import hashlib
import json
import re
import shutil

from . import chain_print, dispatch, module, replacements
from ..frontend import ranges
from ..replacements import Registry


def table(regions):
    """The dispatcher's original page ABI, one run per emitted function."""
    first = regions[0].start & ~4095
    pages = range(first, regions[-1].end, 4096)
    starts = []
    k = 0
    for pc in pages:
        while k < len(regions) and regions[k].end <= pc:
            k += 1
        starts.append(k)

    def array(name, values, kind='u32'):
        return 'static const ' + kind + ' ' + name + '[] = {\n' + ''.join(
            '    ' + ', '.join(values[j:j+8]) + ',\n' for j in range(0,len(values),8)) + '};\n'

    return ('#include "generated.h"\n#define DOLRECOMP_ENABLE_REPLACEMENTS 1\n'
            '#define dolrecomp_dispatch_replacement nimbus_dispatch_replacement\n'
            '#define dolrecomp_physical_pc_alias nimbus_physical_pc_alias\n'
            f'#define SAGAS_TREE_FUNCTIONS {len(regions)}u\n'
            f'#define DOLRECOMP_LOOKUP_RUNS {len(regions)}u\n'
            + array('dolrecomp_page_first',[str(i) for i in starts])
            + array('dolrecomp_run_chunks',[r.symbol for r in regions], 'NimbusFunction')
            + array('dolrecomp_run_start',[f'0x{r.start:08X}u' for r in regions])
            + array('dolrecomp_run_end',[f'0x{r.end:08X}u' for r in regions])
            + array('dolrecomp_run_base',[str(i) for i in range(len(regions))])
            + array('dolrecomp_run_stride',[str(r.end-r.start) for r in regions]))


# The port can install CPUState.host_call and reserve its entry points
# with sagas_dispatch_no_direct(). The built-in registry has zero entries.
HOOKS = '''
void sagas_dispatch_no_direct(u32);
void sagas_dispatch_direct_calls(int);
int sagas_dispatch_direct_calls_on(void);
int sagas_dispatch(NimbusCPU*, u32);
static inline int nimbus_physical_pc_alias(NimbusCPU* cpu, u32 pc, u32* alias) {
    if (pc >= cpu->ram_size) return 0;
    *alias = pc | 0x80000000u;
    return 1;
}
'''

SUPPORT = '''
#include "generated.h"
int hy_depth;
int (*const hy_fn_table[1])(NimbusCPU*) = {0};
int sagas_hybrid_dc_call(NimbusCPU* cpu, u32 pc) {
    return nimbus_dispatch_replacement(cpu, pc);
}
int sagas_hybrid_dc_call_r(NimbusCPU* cpu, u32 pc, int i, int (*fn)(NimbusCPU*)) {
    if (i < 0 || (unsigned)i >= hy_repl_count || !fn || hy_repl_addrs[i] != pc)
        return 0;
    return fn(cpu);
}
'''


def write(raw, final, output, chain, game, yields, graphics):
    """Keep the output relocatable. Remove only the build-tree include prefixes."""
    meta = json.loads((raw/'manifest.json').read_text())
    regions = ranges.read_ranges((raw/'ranges.tsv').read_text())
    if meta['function_count'] != len(regions):
        raise ValueError('incomplete emitter manifest')
    if len(yields) > 512:
        raise ValueError('too many direct-call exclusions for this CPU ABI')
    output.mkdir(parents=True, exist_ok=True)
    for name in ('ranges.tsv', 'discovery.json'):
        if (raw/name).is_file():
            shutil.copyfile(raw/name, output/name)
    funcs = output/'funcs'
    funcs.mkdir()
    original = f'#include "{raw}/generated.h"'
    for src in sorted((final/'funcs').iterdir()):
        if src.suffix not in ('.h','.c','.inc'):
            continue
        body = src.read_text()
        if src.name.startswith('func_') and src.suffix == '.c' and original not in body:
            raise ValueError('missing chain header in ' + src.name)
        body = body.replace(original, '#include "../generated.h"')
        # The existing regalloc pass emits a GCC-specific SLP attribute.
        gcc_only = '__attribute__((optimize("no-tree-slp-vectorize")))'
        body = body.replace(gcc_only+'\n', '#if defined(__GNUC__) && !defined(__clang__)\n'+gcc_only+'\n#endif\n')
        if re.search(r'^\s*#\s*include\s*["<]/', body, re.M) or 'fallback_instruction(' in body:
            raise ValueError('absolute include or fallback in ' + src.name)
        # Fast memory is a port option. The CPU-only kit never assumes a
        # process has mapped the fast-memory reservation.
        if src.name == 'sagas_dc_leaf.c':
            body = '#include "../generated.h"\n#include "sagas_dc.h"\n' + body
            body = body.replace('const unsigned long long sagas_fastmem_base = SAGAS_FM_BASE;',
                                '#ifdef SAGAS_FM_BASE\nconst unsigned long long sagas_fastmem_base = SAGAS_FM_BASE;\n#endif')
        (funcs/src.name).write_text(body)
    # Keep the original batch partition and order (including runtime and thunks).
    units = []
    included = []
    (output/'unity').mkdir()
    for src in sorted((final/'unity').glob('batch_*.c')):
        names = re.findall(r'^#include "[^"]*/funcs/([^"/]+)"',src.read_text(),re.M)
        if not names or any(not (funcs/name).is_file() for name in names):
            raise ValueError('invalid source batch '+src.name)
        included.extend(names)
        unit = 'unity/'+src.name
        (output/unit).write_text(''.join(f'#include "../funcs/{n}"\n' for n in names))
        units.append(unit)
    expected = [r.symbol+'.c' for r in regions]+['sagas_dc_leaf.c','sagas_dc_thunks.c']
    if sorted(included) != sorted(expected):
        raise ValueError('incomplete or repeated source batch entries')
    for row in meta['functions']:
        row['sha256'] = hashlib.sha256((funcs/(row['symbol']+'.c')).read_bytes()).hexdigest()
    header = chain_print.declarations(regions, meta['entry'], meta['options_hash'], meta['budget'])
    (output/'generated.h').write_text(header.removesuffix('#endif\n') + HOOKS + '#endif\n')
    (output/'lookup.h').write_text(table(regions))
    (output/'dispatch.c').write_text(dispatch.emit(regions, replacements_enabled=True))
    (output/'replacements.c').write_text(replacements.emit(Registry(), (r.start for r in regions), chain=True))
    (output/'module.c').write_text(module.emit(meta, game, chain=True))
    (output/'hooks.c').write_text(SUPPORT + '''
__attribute__((constructor)) static void nimbus_chain_init(void) {
''' + ''.join(f'    sagas_dispatch_no_direct(0x{pc:08X}u);\n' for pc in yields) +
                         '    sagas_dispatch_direct_calls(1);\n}\n')
    shutil.copyfile(chain/'c19-runtime/fast-6bdc87a35cf0/sagas_tree_dispatch.c',output/'direct.c')
    units += ['dispatch.c', 'replacements.c', 'module.c', 'hooks.c', 'direct.c']
    if graphics:
        for name in ('nimbus_gx_api.h','nimbus_hand_gx.h'):
            shutil.copyfile(chain/'interfaces'/name,output/name)
    meta['form'] = 'chain'
    meta['batches'] = len(units)-5
    (output/'MANIFEST.txt').write_text(''.join(n+'\n' for n in units))
    (output/'manifest.json').write_text(json.dumps(meta, indent=1, sort_keys=True)+'\n')
    return meta
