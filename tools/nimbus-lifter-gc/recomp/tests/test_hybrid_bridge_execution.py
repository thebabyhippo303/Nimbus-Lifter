# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compile the actual owned fiber bridge against small synthetic guest entries."""

from recomp.workspace import SOURCE_ROOT
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from recomp import VERSION
from recomp.backend import dispatch, header, module, replacements
from recomp.backend.bridge_adapter import emit_support_from_registry
from recomp.frontend.ranges import FunctionRange
from recomp.replacements import Entry, Registry, load


SAGAS = Path.home() / "sagas-gpu-test"
BASE = SAGAS / "nimbus-registry-audit-q3_sau7k/registry.json"
RUNTIME = SOURCE_ROOT / "runtime/nimbus-cpu-r2"

DRIVER = r'''
#include "generated.h"
#include <assert.h>
#include <stdbool.h>
#include <string.h>

static int wrapper_calls, child_calls, original_calls, leaf_calls, leaf_originals;
static int absent_wrapper_calls;
static int host_calls, low_host_calls, reject_leaf;
static bool host(CPUState *cpu, u32 address) {
    (void)cpu;
    ++host_calls;
    if (address == 0x1000u) ++low_host_calls;
    return false;
}
extern u32 hy_call_i(CPUState *, u32, int, const u32 *, int, const f64 *);
extern unsigned char nimbus_replacement_enabled_flags[];
extern unsigned long nimbus_replacement_hits[];
int hy_80001000(CPUState *cpu) {
    ++wrapper_calls;
    const u32 child = hy_call_i(cpu, 0x80002000u, 0, 0, 0, 0);
    cpu->gpr[3] = child + 1u;
    cpu->pc = cpu->lr & ~3u;
    return 1;
}
int hy_80003000(CPUState *cpu) {
    ++leaf_calls;
    if (reject_leaf) return 0;
    cpu->gpr[3] = 33u;
    cpu->pc = cpu->lr & ~3u;
    return 1;
}
int hy_80005000(CPUState *cpu) {
    (void)cpu;
    ++absent_wrapper_calls;
    return 0;
}
void func_80001000(CPUState *cpu) {
    ++original_calls;
    cpu->gpr[3] = 91u;
    cpu->pc = cpu->lr & ~3u;
}
void func_80002000(CPUState *cpu) {
    ++child_calls;
    cpu->gpr[3] = 7u;
    cpu->pc = cpu->lr & ~3u;
}
void func_80003000(CPUState *cpu) {
    ++leaf_originals;
    cpu->gpr[3] = 44u;
    cpu->pc = cpu->lr & ~3u;
}
extern int sagas_bridge_run(void (*loop)(void));
static CPUState *strand_cpu;
static int strand_wrapper_before, strand_child_before;
static void synthetic_host_loop(void) {
    assert(nimbus_call(strand_cpu, 0x80001000u));
    assert(wrapper_calls == strand_wrapper_before + 1);
    assert(child_calls == strand_child_before + 1);
    assert(strand_cpu->gpr[3] == 8u && strand_cpu->pc == strand_cpu->lr);
}
int main(int argc, char **argv) {
    (void)argv;
    CPUState cpu;
    memset(&cpu, 0, sizeof cpu);
    cpu.ram_size = 0x01800000u;
    cpu.lr = 0x80004000u;
    cpu.host_call = host;
    if (argc > 1) {
        strand_cpu = &cpu;
        strand_wrapper_before = wrapper_calls;
        strand_child_before = child_calls;
        assert(sagas_bridge_run(synthetic_host_loop));
        return 0;
    }

    /* A has-calls replacement must acquire a real fiber before hy_call_i. */
    assert(nimbus_call(&cpu, 0x80001000u));
    assert(wrapper_calls == 1 && child_calls == 1 && original_calls == 0);
    assert(cpu.gpr[3] == 8u && cpu.pc == cpu.lr && !cpu.exception);

    /* Interior entry resumes generated guest code, never the wrapper. */
    host_calls = 0;
    assert(nimbus_call(&cpu, 0x80001004u));
    assert(wrapper_calls == 1 && original_calls == 1 && host_calls == 1);
    assert(cpu.gpr[3] == 91u);

    /* An enabled leaf still uses the bridge's direct leaf path. */
    host_calls = 0;
    assert(nimbus_call(&cpu, 0x80003000u));
    assert(leaf_calls == 1 && leaf_originals == 0 && host_calls == 0);
    assert(cpu.gpr[3] == 33u);

    /* A failed leaf falls through once to the host/generated path. */
    reject_leaf = 1; host_calls = 0;
    assert(nimbus_call(&cpu, 0x80003000u));
    assert(leaf_calls == 2 && leaf_originals == 1 && host_calls == 1);
    assert(cpu.gpr[3] == 44u);

    /* Disabled entries skip the wrapper and enter the original once. */
    nimbus_replacement_enabled_flags[0] = 0;
    host_calls = 0;
    assert(nimbus_call(&cpu, 0x80001000u));
    assert(wrapper_calls == 1 && original_calls == 2 && host_calls == 1);

    /* Physical alias: low host sees it once, high alias uses the bridge. */
    nimbus_replacement_enabled_flags[0] = 1;
    host_calls = 0; low_host_calls = 0;
    assert(nimbus_call(&cpu, 0x1000u));
    assert(low_host_calls == 1 && wrapper_calls == 2 && child_calls == 2);
    assert(cpu.gpr[3] == 8u);
    /* A has-calls wrapper and its original can both decline; report failure. */
    host_calls = 0;
    assert(!nimbus_call(&cpu, 0x80005000u));
    assert(absent_wrapper_calls == 1 && host_calls == 1);

    (void)nimbus_replacement_hits;
    return 0;
}
'''


class HybridBridgeExecutionTests(unittest.TestCase):
    def test_owned_bridge_callout_interior_and_fallback(self):
        cc = shutil.which("clang-20") or shutil.which("clang")
        cxx = shutil.which("clang++-20") or shutil.which("clang++")
        if cc is None or cxx is None:
            self.skipTest("Clang C and C++ are required")
        pinned = load(BASE, VERSION)
        entries = (
            Entry(0x80001000, "matched_c", "hy_80001000", True, True, "synthetic charge", {}),
            Entry(0x80003000, "matched_c", "hy_80003000", True, False, "synthetic charge", {}),
            Entry(0x80005000, "matched_c", "hy_80005000", True, True, "synthetic charge", {}),
        )
        yield_header = pinned.context["bridge_yield_header"]
        external = [source for source in pinned.external_sources if source.path == yield_header]
        self.assertEqual(len(external), 1)
        registry = Registry(entries, external_sources=external, context=pinned.context)
        ranges = (FunctionRange(0x80001000, 0x80001008),
                  FunctionRange(0x80002000, 0x80002004),
                  FunctionRange(0x80003000, 0x80003004))

        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            bridge = root / "bridge"
            bridge.mkdir()
            for name, content in emit_support_from_registry(registry, root).items():
                (bridge / name).write_text(content)
            (root / "generated.h").write_text(header.emit(
                ranges, 0x80001000, "synthetic-hybrid-bridge", extra_declarations=replacements.declarations()))
            (root / "replacements.c").write_text(replacements.emit(
                registry, [item.start for item in ranges]))
            (root / "dispatch.c").write_text(dispatch.emit(
                ranges, replacements_enabled=True, hybrid_bridge=True))
            (root / "module.c").write_text(module.emit(
                {"cpu_namespace": "nimbus-r2",
                 "functions": [{"start": item.start, "end": item.end} for item in ranges],
                 "entry": 0x80001000}, "GZEE70"))
            (root / "driver.c").write_text(DRIVER)
            c_sources = [root / name for name in ("replacements.c", "dispatch.c", "module.c", "driver.c")]
            c_sources += list(bridge.glob("*.c"))
            c_sources.append(RUNTIME / "src/nimbus_cpu.c")
            objects = []
            flags = ["-O2", "-fPIC", "-Wall", "-Wextra", "-Werror", "-DNIMBUS_NO_FASTMEM",
                     "-iquote", str(RUNTIME / "include"), "-iquote", str(RUNTIME / "src"),
                     "-I" + str(root), "-I" + str(RUNTIME / "include"), "-I" + str(bridge)]
            strict_sources = {"replacements.c", "dispatch.c", "module.c", "nimbus_cpu.c"}
            for source in c_sources:
                obj = root / (source.name + ".o")
                strict = ["-DNIMBUS_NO_LEGACY_NAMES"] if source.name in strict_sources else []
                result = subprocess.run([cc, "-std=c11", *flags, *strict,
                                         "-c", str(source), "-o", str(obj)],
                                        capture_output=True, text=True)
                self.assertEqual(result.returncode, 0, f"{source.name}: {result.stderr}")
                objects.append(obj)
            boost_source = next(source.path for source in pinned.external_sources if source.role == "fiber")
            boost_obj = root / "context_boost.o"
            result = subprocess.run([cxx, "-std=c++17", "-O2", "-fPIC", "-fno-exceptions",
                                     "-fno-rtti", "-c", boost_source, "-o", str(boost_obj)],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            objects.append(boost_obj)
            archive = pinned.external_libraries[0].path
            result = subprocess.run([cxx, *map(str, objects), archive, "-lm", "-o", str(root / "driver")],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            env = dict(os.environ)
            env.pop("HY_DISABLE", None)
            execution = subprocess.run([str(root / "driver")], env=env,
                                       capture_output=True, text=True, timeout=30)
            self.assertEqual(execution.returncode, 0, execution.stderr)
            strand = subprocess.run([str(root / "driver"), "--strand"], env=env,
                                    capture_output=True, text=True, timeout=30)
            self.assertEqual(strand.returncode, 0, strand.stderr)


if __name__ == "__main__":
    unittest.main()
