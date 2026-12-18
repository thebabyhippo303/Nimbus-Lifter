#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""build_game.py --plan PLAN.json --out DIR [--mode plain|generate|use] [--profile P] [--stage native|batches|link|all]
                 [--opt O2] [--march x86-64-v3] [--cflags "..."] [--jobs N] [--print-commands] [build.py's other args]

llvm-core-20261022/build.py for a game made with kit/chain (game_runtime.py writes PLAN.json): the same compile flags,
the same batch pipeline (the r2-prelude generated.h prepended, visibility default, Clang parse to bitcode with no LLVM
passes, then -O2 ThinLTO objects) and the same LLD ThinLTO link (--emit-relocs, --gc-sections, the five FP --defsym
aliases), with the game's PLAN in place of Sagas's: its runtime jobs (C19B's compiled sources with the game's values)
and its unity batches, its function count and tree id, its generated directory on the include path where Sagas's was.
The direct-IR selection is not used (C15B onward prefer the generated C for every function). Output: DIR/GAME.so,
DIR/BUILD.json, DIR/inputs.rsp, DIR/link.log, DIR/objects/. --print-commands writes every compile command to
DIR/COMMANDS.txt and stops (nothing is compiled). Remote builds: rbuild.py --plan.
"""
import argparse, concurrent.futures, hashlib, json, os, re, resource, shutil, subprocess, sys, time
from pathlib import Path

W = Path(os.environ.get('NIMBUS_CORE_BUILD', Path.home() / 'sagas-gpu-test/llvm-core-20261022'))
SAGAS_GEN_DIR = '/home/charles-ruble/agentlab/luna-01-disk/workspace/dbzsagas/experiments/dolrecomp_hybrid_20261019/store/dolrecomp_static/pf-20261019T0702-492c899d/generated'
ap = argparse.ArgumentParser()
ap.add_argument('--plan', required=True); ap.add_argument('--out', required=True)
ap.add_argument('--mode', choices=['generate', 'use', 'plain', 'csgen', 'gcov'], default='plain')
ap.add_argument('--stage', choices=['native', 'batches', 'link', 'all'], default='all')
ap.add_argument('--opt', default='O2'); ap.add_argument('--split', action='store_true'); ap.add_argument('--cflags', default='')
ap.add_argument('--profile'); ap.add_argument('--jobs', type=int, default=2); ap.add_argument('--march', default='x86-64-v3')
ap.add_argument('--cpu-header', default=str(Path.home() / 'nimbus/runtime/nimbus-cpu-r2/include/cpu/cpu.h'))
ap.add_argument('--runtime-c'); ap.add_argument('--fast-header'); ap.add_argument('--unity'); ap.add_argument('--generated-functions')
ap.add_argument('--source-override'); ap.add_argument('--print-commands', action='store_true')
# Android / AArch64 (2026-10-31, notes/ANDROID_RP5_STATUS.md): --target aarch64-linux-android30 compiles and links with the NDK's
# clang (+ its lld) instead of clang-20 / ld.lld-20; --march then names an ARM ISA (armv8-a: the determinism policy keeps
# +fp16/+dotprod/+rdm off, every FP op is the base ARMv8 IEEE set); -fsigned-char makes `char` the x86 type on AArch64 (where it
# is unsigned by default). --boost-archive replaces the plan's frozen x86 libboost_context.a (the arm64 one: kit/chain/arm).
# --det-id 0x<u64> emits the determinism id (plan C1) into the core as the exported symbols nimbus_det_id / nimbus_det_id_text.
ap.add_argument('--target', default=''); ap.add_argument('--ndk', default=str(Path.home() / 'sagas-gpu-test/codex-android-20261023/toolchain/android-ndk-r29'))
ap.add_argument('--boost-archive'); ap.add_argument('--det-id', default='')
# Android release recipe (2026-11-01): --compile-root keeps the batch sources' paths the same for the generate and use builds, because
# static functions' profile keys contain the source path. --link-extra adds link flags (the layout fallback).
ap.add_argument('--compile-root', default=''); ap.add_argument('--link-extra', default='')
a = ap.parse_args()
NDK_BIN = Path(a.ndk) / 'toolchains/llvm/prebuilt/linux-x86_64/bin'
if a.target:
    for t in ('clang', 'clang++'):
        assert (NDK_BIN / t).is_file(), f'no NDK compiler {NDK_BIN / t}'
CC = [str(NDK_BIN / 'clang'), '--target=' + a.target] if a.target else ['clang-20']
CXX = [str(NDK_BIN / 'clang++'), '--target=' + a.target] if a.target else ['clang++-20']
def cc_version():
    return subprocess.run([*CC, '--version'], capture_output=True, text=True).stdout.split('\n')[0]
P = json.loads(Path(a.plan).read_text()); O = Path(a.out).resolve(); O.mkdir(exist_ok=True, parents=True)
game = P['game']
SP = json.loads((W / 'PLAN.json').read_text())
incs = [P['generated'] if d == SAGAS_GEN_DIR else d for d in SP['include_dirs']]
if SAGAS_GEN_DIR in incs or P['generated'] not in incs:
    sys.exit('include dirs: Sagas generated dir not replaced')
sha = lambda p: hashlib.sha256(Path(p).read_bytes()).hexdigest()
# Android: PIE code generation with direct access to externs, which -Bsymbolic resolves inside the core. No GOT load per global and
# no blr per call. The one imported data symbol, stderr, is weak in nimbus_arm_force.h and keeps its GOT entry.
pic = ['-fPIE', '-fdirect-access-external-data'] if a.target else ['-fPIC']
flags = ['-' + a.opt, '-std=gnu11', *pic, '-march=' + a.march, '-fno-strict-aliasing', '-ffp-contract=off', '-fno-fast-math',
         '-fexcess-precision=standard', '-fno-semantic-interposition', *([] if a.target else ['-fno-plt']), '-ffunction-sections', '-fdata-sections',
         '-flto=thin', '-fvisibility=hidden', '-w', '-DNDEBUG', '-DDOLRECOMP_ENABLE_REPLACEMENTS',
         '-DSAGAS_TREE_FUNCTIONS=%d' % P['tree_functions'], '-DSAGAS_TREE_ID="%s"' % P['tree_id']] + \
        (['-fsigned-char', '-mtune=cortex-a76', '-fomit-frame-pointer', '-momit-leaf-frame-pointer'] if a.target else []) + \
        ['-I' + str(W / 'sources/support')] + ['-I' + p for p in incs]
flags += ['-DDOLRECOMP_CPU_HEADER="' + str(Path(a.cpu_header).resolve()) + '"']
profileflags = ['-fprofile-generate'] if a.mode == 'generate' else ['-fprofile-use=' + str(Path(a.profile).resolve())] if a.mode == 'use' \
    else ['-fprofile-use=' + str(Path(a.profile).resolve()), '-fcs-profile-generate'] if a.mode == 'csgen' else []
if a.split:
    flags += ['-fsplit-machine-functions']
# gcov (kit/chain inline profile, Sagas's calls/gcall step): line coverage of the batches - line tables in the parsed
# bitcode, --coverage when it is compiled (BATCH.c.gcno there, BATCH.c.gcda where the core runs), no ThinLTO for the
# batches; natives as in a plain build; the link adds the coverage runtime. Other modes are unchanged.
gcov = a.mode == 'gcov'
if a.cflags:
    flags += a.cflags.split()
R2 = Path(a.cpu_header).resolve().parent.parent.parent
COMPILE_TIMEOUT = int(os.environ.get('NIMBUS_COMPILE_TIMEOUT', '600')); LINK_TIMEOUT = int(os.environ.get('NIMBUS_LINK_TIMEOUT', '1800'))
def limits(): resource.setrlimit(resource.RLIMIT_AS, (2400 * 1024 ** 2, 2400 * 1024 ** 2))
def run(cmd, log):
    with log.open('a') as f:
        subprocess.run(['nice', '-n', '10', *cmd], stdout=f, stderr=subprocess.STDOUT, check=True, timeout=COMPILE_TIMEOUT,
                       preexec_fn=limits if 'NIMBUS_LINK_AS_GIB' not in os.environ else None)
commands = []
def native_cmd(job, out):
    src = Path(job['source']); cxx = src.suffix == '.cpp'; cc = CXX if cxx else CC
    fl = [f for f in flags if not f.startswith('-std=')] if cxx else list(flags)
    if cxx:
        fl += ['-std=c++17', '-fno-exceptions', '-fno-rtti']
    rt = ['-iquote', str(R2 / 'include'), '-iquote', str(R2 / 'src')] if src.name == 'nimbus_cpu.c' else []
    return [*cc, *fl, *rt, *profileflags, '-c', str(src), '-o', str(out)]
def native(job):
    out = O / job['output']; out.parent.mkdir(exist_ok=True, parents=True)
    if job['kind'] == 'assembly_archive':
        shutil.copy2(a.boost_archive if a.boost_archive else job['frozen'], out); return str(out)
    if job['kind'] == 'det_id':   # the determinism id source, generated here (see --det-id)
        Path(job['source']).write_text('#include <stdint.h>\n__attribute__((visibility("default"), used)) const uint64_t nimbus_det_id = %sull;\n'
                                       '__attribute__((visibility("default"), used)) const char nimbus_det_id_text[] = "%s";\n'
                                       # BOLT instrumentation needs DT_INIT and DT_FINI to hook; the link names these no-ops
                                       '__attribute__((visibility("default"), used)) void nimbus_dt_init(void) {}\n'
                                       '__attribute__((visibility("default"), used)) void nimbus_dt_fini(void) {}\n' % (a.det_id, a.det_id)
                                       + ('extern int __llvm_profile_write_file(void);\n__attribute__((visibility("default"), used)) int nimbus_prof_flush(void) { return __llvm_profile_write_file(); }\n' if a.mode == 'generate' else ''))
    cmd = native_cmd(job, out); key = hashlib.sha256((sha(job['source']) + ' '.join(cmd)).encode()).hexdigest()
    cache = out.with_suffix('.key')
    if out.exists() and cache.exists() and cache.read_text() == key:
        return str(out)
    log = out.with_suffix('.log'); log.write_text(' '.join(cmd) + '\n'); run(cmd, log); cache.write_text(key); return str(out)
def batch_src(job):
    s = '#include "' + P['nprelude'] + '"\n' + Path(job['source']).read_text()
    src = (Path(a.compile_root).resolve() if a.compile_root else O) / 'compile_sources/generated' / (job['batch'] + '.c'); src.parent.mkdir(exist_ok=True, parents=True)
    src.write_text('#pragma GCC visibility push(default)\n' + s + '\n#pragma GCC visibility pop\n')
    return src, s
def batch_cmds(job, src, out):
    parse = [f for f in flags if f not in ['-' + a.opt, '-flto=thin', '-fsplit-machine-functions']] + (['-gline-tables-only'] if gcov else [])
    cpart = out.with_suffix('.cpart.bc'); raw = out.with_suffix('.merged.bc')
    # Parsed at -O2, passes off. At -O0 clang marks every function that is not always_inline noinline, which survives into the -O2 step, so
    # no helper or guest function could inline, profile or not (every core before 2026-11-01). This gained 15% on BK1 on x86 and on ARM.
    return ([*CC, *parse, '-O2', '-Xclang', '-disable-llvm-passes', '-emit-llvm', '-c', str(src), '-o', str(cpart)],
            [*CC, '-O2', '-march=' + a.march, *pic, *([] if gcov else ['-flto=thin']), '-ffp-contract=off', '-fno-fast-math', *profileflags,
             *(['--coverage', '-Xclang', '-coverage-notes-file=' + str(out.with_suffix('.gcno')), '-Xclang',
                '-coverage-data-file=' + str(out.with_suffix('.gcda'))] if gcov else []),  # notes / counts next to the object
             '-Wno-override-module', '-c', str(raw), '-o', str(out)], cpart, raw)
def batch(job):
    out = O / job['output']; out.parent.mkdir(exist_ok=True, parents=True)
    src, s = batch_src(job)
    c1, c2, cpart, raw = batch_cmds(job, src, out)
    incs_sha = ''.join(sha(m) for m in re.findall(r'#include "([^"]+)"', s) if Path(m).is_file())
    key = hashlib.sha256((str(src) + s + ' '.join(flags + profileflags) + (' gcov' if gcov else '') + incs_sha).encode()).hexdigest(); cache = out.with_suffix('.key')
    if out.exists() and cache.exists() and cache.read_text() == key:
        return str(out)
    log = out.with_suffix('.log'); log.write_text('clang C (no direct IR); O2/strict FP/ThinLTO\n')
    run(c1, log); shutil.copy2(cpart, raw); run(c2, log); cache.write_text(key); return str(out)

jobs = list(P['jobs'])
if a.det_id:
    assert re.fullmatch(r'0x[0-9a-f]{16}', a.det_id), '--det-id 0x<16 hex digits>'
    jobs.append({'kind': 'det_id', 'source': str(O / 'compile_sources/det_id.c'), 'output': 'objects/det_id.o'})
    (O / 'compile_sources').mkdir(exist_ok=True, parents=True)
if a.print_commands:
    with (O / 'COMMANDS.txt').open('w') as f:
        for j in jobs:
            out = O / j['output']
            if j['kind'] == 'native':
                f.write(' '.join(native_cmd(j, out)) + '\n')
            elif j['kind'] == 'batch':
                src = (Path(a.compile_root).resolve() if a.compile_root else O) / 'compile_sources/generated' / (j['batch'] + '.c'); c1, c2, _, _ = batch_cmds(j, src, out)
                f.write(' '.join(c1) + '\n' + ' '.join(c2) + '\n')
    print('commands ->', O / 'COMMANDS.txt'); sys.exit(0)
start = time.monotonic()
for stage, subset, fn in [('native', [j for j in jobs if j['kind'] != 'batch'], native), ('batches', [j for j in jobs if j['kind'] == 'batch'], batch)]:
    if a.stage not in [stage, 'all']:
        continue
    print('START', stage, len(subset), 'mode', a.mode, 'jobs', a.jobs, flush=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool:
        for k, path in enumerate(pool.map(fn, subset), 1):
            if k % 10 == 0 or k == len(subset):
                print(stage, k, '/', len(subset), Path(path).name, 'seconds', round(time.monotonic() - start), flush=True)
LTO_JOBS = int(os.environ.get('NIMBUS_THINLTO_JOBS', '2')); LINK_AS_GIB = int(os.environ.get('NIMBUS_LINK_AS_GIB', '7'))
if a.stage in ['link', 'all']:
    objects = [O / j['output'] for j in jobs]; missing = [str(p) for p in objects if not p.is_file()]
    assert not missing, missing[:4]
    so = O / (game + '.so')
    (O / 'inputs.rsp').write_text('\n'.join(map(str, objects)) + '\n')
    # Android: -mcpu keeps clang from adding lld's Cortex-A53 843419 patches. BOLT leaves those stubs behind and long-branches out of them through
    # x16, which is live there. Only old A53 parts have the erratum. The plugin option puts the LTO default CPU back, so the code stays armv8-a.
    cmd = [*CXX, *(['-static-libstdc++', '-mcpu=cortex-a76', '-Wl,-plugin-opt=mcpu=generic'] if a.target else ['--ld-path=' + shutil.which('ld.lld-20')]), '-shared', '-flto=thin', '-march=' + a.march, *profileflags,
           *(['--coverage'] if gcov else []),
           '-Wl,-z,defs', '-Wl,-Bsymbolic', '-Wl,--emit-relocs', '-Wl,--gc-sections', '-Wl,--build-id=sha1',
           '-Wl,--thinlto-jobs=' + str(LTO_JOBS), '-Wl,--thinlto-cache-dir=' + str(O / 'thin-cache'),
           '-Wl,-plugin-opt,' + ('O3' if a.opt == 'O3' else 'O2'), *(['-Wl,-mllvm,-enable-split-machine-functions'] if a.split else []),
           *(['-Wl,--pack-dyn-relocs=none', '-Wl,-init=nimbus_dt_init', '-Wl,-fini=nimbus_dt_fini', '-Wl,-mllvm,-enable-machine-outliner=never'] if a.target else []),
           *a.link_extra.split(),
           '-o', str(so), '@' + str(O / 'inputs.rsp'), '-lm']
    rt_text = next((Path(j['source']).read_text() for j in jobs if j.get('source', '').endswith('nimbus_cpu.c')), '')
    for name in ['ppc_fadds', 'ppc_fsubs', 'ppc_fmuls', 'ppc_fcmp', 'ppc_fma']:
        cmd.insert(-1, '-Wl,--defsym=' + name + '=' + ('nimbus_' if 'nimbus_' + name + '_ool' in rt_text else '') + name + '_ool')
    def link_limits(): resource.setrlimit(resource.RLIMIT_AS, (LINK_AS_GIB * 1024 ** 3, LINK_AS_GIB * 1024 ** 3))
    print('LINK', len(objects), 'objects; ThinLTO jobs ' + str(LTO_JOBS), flush=True)
    with (O / 'link.log').open('w') as f:
        subprocess.run(['nice', '-n', '10', *cmd], stdout=f, stderr=subprocess.STDOUT, check=True, timeout=LINK_TIMEOUT, preexec_fn=link_limits)
    report = dict(game=game, plan=str(Path(a.plan).resolve()), module=str(so), module_sha256=sha(so),
                  compiler=cc_version() if a.target else 'Clang20', linker=('NDK lld (' + cc_version() + ')') if a.target else 'LLD20',
                  thinlto=True, pgo=a.mode, profile=a.profile, tree=P['tree'], tree_functions=P['tree_functions'], emit_relocs=True,
                  compile_flags=flags, object_sha256={str(p): sha(p) for p in objects})
    if a.target:
        report.update(target=a.target, ndk=str(Path(a.ndk).resolve()), march=a.march, boost_archive=a.boost_archive and str(Path(a.boost_archive).resolve()),
                      boost_archive_sha256=a.boost_archive and sha(a.boost_archive), det_id=a.det_id or None, link_command=cmd,
                      fp_policy='-ffp-contract=off -fno-fast-math -fexcess-precision=standard; -march=%s (no +fp16/+dotprod/+rdm); -fsigned-char; FPSCR[NI] -> FPCR.FZ (nimbus_cpu.c)' % a.march)
    (O / 'BUILD.json').write_text(json.dumps(report, indent=2) + '\n'); print('BUILT', report['module_sha256'], flush=True)
