#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# Plain core for a DOL-only game on the c19 plain lineage: O2, x86-64-v3, ThinLTO,
# nimbus-cpu-r2, -DNIMBUS_FM_NAKED. No matched functions, no PGO, no BOLT.
# Uses the hy_emit tree already at ~/agentlab/.../nimbus-fixtures/ID/pf/generated.
# Usage: c19_plain.sh GD7E70|GZ3E70
set -euo pipefail
ID=$1
N=$HOME/nimbus
G=$N/games/$ID
GEN=$HOME/agentlab/luna-01-disk/workspace/nimbus-fixtures/$ID/pf/generated
RT=$N/runtime/nimbus-cpu-r2
OUT=$G/core/c19-plain
CC=${NIMBUS_CC:-clang-20}
JOBS=${JOBS:-4}
[ -f "$GEN/generated.h" ] && [ -f "$GEN/ranges.tsv" ] || { echo "missing generated tree $GEN"; exit 1; }
mkdir -p "$OUT/batches" "$OUT/obj"
python3 - "$ID" "$GEN" "$OUT" << 'PY'
import sys
from pathlib import Path
game, gen, out = sys.argv[1:]
gen, out = Path(gen), Path(out)
rows = [l.split('\t') for l in (gen / 'ranges.tsv').read_text().splitlines()[1:] if l.strip()]
ranges = ',\n'.join('    {0x%su, 0x%su}' % (r[0], r[1]) for r in rows)
mod = r'''/* Nimbus plain core. No matched functions. c19 plain lineage. */
#include "cpu/cpu.h"
#include <stddef.h>
#include <stdio.h>
#include "%s/generated.h"
typedef struct { u32 start, end; } Range;
typedef struct {
    u32 abi_version, cpu_abi_version, cpu_state_size; char game_id[8]; u32 entry_point;
    int (*dispatch)(NimbusCPU*, u32); void (*on_loaded)(NimbusCPU*);
    const Range* code_ranges; u32 num_code_ranges; const Range* smc_ranges; u32 num_smc_ranges;
    const Range* chunk_ranges; u32 num_chunk_ranges; const u64* hashes;
    const void* rel_modules; u32 num_rel_modules;
} Desc;
static unsigned long long dispatches;
static void loaded(NimbusCPU* s) { nimbus_ppc_fpscr_updated(s); }
static int dispatch(NimbusCPU* s, u32 pc) {
    if (!dispatches++) fprintf(stderr, "NIMBUS PLAIN CORE %%s: %%u ranges\\n", "%s", %uu);
    dolrecomp_call_depth = 0;
    return dolrecomp_call(s, pc);
}
static const Range ranges[] = {
%s
};
static Desc desc = {3, 4, offsetof(NimbusCPU, ram_write_counter), "%s", DOLRECOMP_ENTRY_POINT, dispatch, loaded,
                    ranges, %uu, NULL, 0, ranges, %uu, NULL, NULL, 0};
__attribute__((visibility("default"))) const Desc* staticrecomp_get_module(void) { return &desc; }
''' % (gen, game, len(rows), ranges, game[:6], len(rows), len(rows))
(out / 'module.c').write_text(mod)
funcs = sorted((gen / 'funcs').glob('*.c'))
for i in range(0, len(funcs), 96):
    b = out / 'batches' / ('batch_%04d.c' % (i // 96))
    text = ''.join('#include "%s"\n' % f for f in funcs[i:i + 96])
    if not b.exists() or b.read_text() != text:
        b.write_text(text)
print('%s: %d functions, %d batches' % (game, len(funcs), (len(funcs) + 95) // 96))
PY
cat > "$OUT/fast_rt.c" << 'EOF'
#include "cpu/cpu.h"
const unsigned long long sagas_fixed_ram_base = NIMBUS_FIXED_RAM_BASE;
unsigned char sagas_gp_buf[NIMBUS_GP_CAP + 8];
unsigned sagas_gp_n;
int sagas_gp_direct;
unsigned char* sagas_vmem;
const unsigned sagas_gp_cap = NIMBUS_GP_CAP;
char sagas_fm_dep;
const unsigned long long sagas_fastmem_base = 0x40000000ull;
extern const int __start_cg_extable[] __attribute__((weak, visibility("hidden")));
extern const int __stop_cg_extable[] __attribute__((weak, visibility("hidden")));
const int* sagas_fastmem_extable(const int** end) { *end = __stop_cg_extable; return __start_cg_extable; }
int sagas_fp_fast;
/* hy_emit's generated.h still names the call-depth counter the old way. The r2 runtime's counter is nimbus_call_depth. */
unsigned dolrecomp_call_depth;
EOF
LOG=$OUT/build.log
: > "$LOG"
mapfile -t SRCS < <(printf '%s\n' "$RT/src/nimbus_cpu.c" "$OUT/module.c" "$OUT/fast_rt.c"; ls "$OUT"/batches/batch_*.c)
python3 - "$CC" "$RT" "$OUT" "$JOBS" "$LOG" "${SRCS[@]}" << 'PY'
import subprocess, sys
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
cc, rt, out, jobs, log, *srcs = sys.argv[1:]
jobs = int(jobs)
out = Path(out)
flags = ['-O2', '-flto=thin', '-march=x86-64-v3', '-fPIC', '-ffunction-sections', '-fdata-sections',
         '-ffp-contract=off', '-fno-fast-math', '-fno-strict-aliasing', '-w',
         '-I' + rt + '/include', '-DNIMBUS_FM_NAKED']
objs = []
def one(src):
    o = out / 'obj' / (Path(src).stem + '.o')
    r = subprocess.run([cc, *flags, '-c', src, '-o', str(o)], capture_output=True, text=True)
    if r.returncode:
        Path(log).write_text(src + '\n' + r.stderr[-4000:])
        raise SystemExit('compile failed: ' + src)
    return o
print('compile %d files, %d jobs' % (len(srcs), jobs), flush=True)
with ThreadPoolExecutor(jobs) as ex:
    objs = list(ex.map(one, srcs))
cmd = [cc, '-flto=thin', '-shared', '-fuse-ld=lld', '-Wl,-z,defs', '-Wl,-Bsymbolic', '-Wl,--gc-sections',
       '-o', str(out / 'core.so'), *map(str, objs), '-lm']
print('link', flush=True)
r = subprocess.run(cmd, capture_output=True, text=True)
if r.returncode:
    Path(log).write_text(r.stderr[-8000:])
    raise SystemExit('link failed, see ' + log)
PY
ls -l "$OUT/core.so"
nm -D --defined-only "$OUT/core.so" | awk '$3=="staticrecomp_get_module" || $3=="sagas_fastmem_base" {print}'
