# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Defaults: the Sagas production setup. Every value can be overridden on the command line or with GCOPT_* env vars.
For a new game, point these at that game's difftest copy, fast header and cpu.o (see README "Porting gc-opt")."""
import os

H = os.path.expanduser
X = H('~/agentlab/luna-01-disk/workspace/dbzsagas/experiments/core-opt-20261021')


def env(name, default):
    return os.environ.get('GCOPT_' + name, default)


DIFFTEST = env('DIFFTEST', X + '/cgwp/callproto/difftest/difftest.py')
CPU_HEADER = env('CPU_HEADER', X + '/inc-opt9/cpu/cpu.h')
CPU_OBJ = env('CPU_OBJ', X + '/cpuobj/cpu_v3.o')
FASTMEM_ADAPTER = env('FASTMEM_ADAPTER', X + '/cgwp/fastmem_test.o')
WRAP_FLAGS = '-Wl,--wrap=fork -Wl,--wrap=mmap -Wl,--wrap=mprotect -Wl,--wrap=sigaction'
CORE_SOURCES = env('CORE_SOURCES', H('~/sagas-gpu-test/llvm-core-20261022/sources'))
SEEDS = (101, 202)
CASES = 2000
SCRATCH = env('SCRATCH', H('~/.claude/jobs/15e6df6a/tmp/gcopt'))
CACHE = env('CACHE', os.path.join(SCRATCH, 'cache'))
# clang syntax check of every changed file (the core compiles the tree with Clang 20)
CLANG = env('CLANG', 'clang-20')
_WS = H('~/agentlab/luna-01-disk/workspace')
COMPILE_INCLUDES = env('COMPILE_INCLUDES', ':'.join([
    _WS + '/dbzsagas/experiments/dolrecomp_hybrid_20261019/store/dolrecomp_static/pf-20261019T0702-492c899d/generated',
    _WS + '/dbzsagas/experiments/sagas_port_20261019/port/core/tree',
    _WS + '/dbzsagas/experiments/sagas_port_20261019/port/core/cpu'])).split(':')
COMPILE_FLAGS = ['-std=gnu11', '-w', '-march=x86-64-v3', '-fno-strict-aliasing', '-DNDEBUG', '-DDOLRECOMP_ENABLE_REPLACEMENTS',
                 '-DSAGAS_TREE_FUNCTIONS=9969', '-DSAGAS_TREE_ID="182e6db7d4a1"']
