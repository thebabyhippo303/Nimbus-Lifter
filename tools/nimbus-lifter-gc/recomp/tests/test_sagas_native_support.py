# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compiled host boundary checks for emitted Sagas native support."""

import ctypes
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from recomp.backend.module import emit_sagas_native_support


TARGETS = (0x80240FFC, 0x802412E8, 0x80241310, 0x80241404,
           0x80241420, 0x8024143C, 0x802499AC, 0x802499B4, 0x80244C6C)
MANIFEST = {"cpu_namespace": "nimbus-r2",
            "context": {"game": "GZEE70", "legacy_table_count": 5935},
            "replacements": [{"address": address} for address in TARGETS]}


class Mesh(ctypes.Structure):
    _fields_ = [(name, ctypes.c_uint32) for name in (
        "abi_size", "abi_version", "instance", "node", "matrix", "positions",
        "texcoords", "list_address", "list_size", "flags")]


PREFIX = """
#include <stdint.h>
typedef uint32_t u32;
typedef double f64;
typedef struct NimbusCPU { u32 marker; } NimbusCPU;
"""

HARNESS = """
static u32 seen_target, seen_first, seen_second;
static int seen_nint, callback_calls;
u32 hy_call_i(NimbusCPU *cpu, u32 target, int nint, const u32 *args, int nflt, const f64 *fargs) {
    (void)cpu; (void)nflt; (void)fargs;
    seen_target = target; seen_nint = nint; seen_first = args[0];
    seen_second = nint == 2 ? args[1] : 0;
    ++callback_calls;
    return target ^ seen_first ^ seen_second;
}
u32 test_target(void) { return seen_target; }
u32 test_first(void) { return seen_first; }
u32 test_second(void) { return seen_second; }
int test_nint(void) { return seen_nint; }
int test_callback_calls(void) { return callback_calls; }
"""


class SagasNativeSupportTests(unittest.TestCase):
    def test_fallback_counters_and_mesh_publisher_payload(self):
        clang = shutil.which("clang-20") or shutil.which("clang")
        if clang is None:
            self.skipTest("Clang is unavailable")
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "native_support.c"
            source.write_text(PREFIX + emit_sagas_native_support(MANIFEST) + HARNESS)
            library = root / "native_support.so"
            result = subprocess.run([clang, "-std=c11", "-O2", "-fPIC", "-shared",
                                     "-Wall", "-Wextra", "-Werror", str(source), "-o", str(library)],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)

            prior_native = os.environ.pop("SAGAS_NATIVE_MODULES", None)
            prior_disable = os.environ.pop("HY_DISABLE", None)
            try:
                module = ctypes.CDLL(str(library))
            finally:
                if prior_native is not None:
                    os.environ["SAGAS_NATIVE_MODULES"] = prior_native
                if prior_disable is not None:
                    os.environ["HY_DISABLE"] = prior_disable
            enabled = ctypes.c_int.in_dll(module, "native_modules_enabled")
            direct = ctypes.c_ulonglong.in_dll(module, "native_modules_direct_calls")
            boundary = ctypes.c_ulonglong.in_dll(module, "native_modules_boundary_calls")
            fallbacks = ctypes.c_ulonglong.in_dll(module, "native_draw_prepare_fallbacks")
            delivered = ctypes.c_ulonglong.in_dll(module, "native_mesh_descriptors_published")
            self.assertEqual(enabled.value, 1)
            self.assertEqual(direct.value, 0)
            self.assertEqual(ctypes.c_int.in_dll(module, "native_draw_prepare_enabled").value, 0)

            disabled_library = root / "native_support_disabled.so"
            shutil.copyfile(library, disabled_library)
            prior_native = os.environ.get("SAGAS_NATIVE_MODULES")
            os.environ["SAGAS_NATIVE_MODULES"] = "0"
            try:
                disabled_module = ctypes.CDLL(str(disabled_library))
                self.assertEqual(ctypes.c_int.in_dll(disabled_module,
                                                     "native_modules_enabled").value, 0)
            finally:
                if prior_native is None:
                    os.environ.pop("SAGAS_NATIVE_MODULES", None)
                else:
                    os.environ["SAGAS_NATIVE_MODULES"] = prior_native

            call = module.sagas_draw_prepare_call
            call.argtypes = (ctypes.c_void_p, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_uint32)
            call.restype = ctypes.c_uint32
            for name in ("test_target", "test_first", "test_second"):
                getattr(module, name).restype = ctypes.c_uint32
            enabled.value = 0
            self.assertEqual(call(None, 0x802499AC, 7, 9), 0x802499AC ^ 7)
            self.assertEqual(module.test_target(), 0x802499AC)
            self.assertEqual(module.test_nint(), 1)
            self.assertEqual(module.test_first(), 7)
            self.assertEqual(call(None, 0x80240FFC, 6, 0x1234), 0x80240FFC ^ 6 ^ 0x1234)
            self.assertEqual(module.test_nint(), 2)
            self.assertEqual(module.test_second(), 0x1234)
            self.assertEqual(module.test_callback_calls(), 2)
            self.assertEqual((boundary.value, fallbacks.value, direct.value), (2, 2, 0))

            callback_type = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.c_void_p, ctypes.POINTER(Mesh))
            seen = []
            mesh = Mesh(ctypes.sizeof(Mesh), 1, 2, 3, 4, 5, 6, 7, 8, 9)

            def publish(user, value):
                seen.append((user, ctypes.addressof(value.contents), value.contents.node,
                             value.contents.list_address))
                return 1

            publisher = callback_type(publish)
            setter = module.sagas_set_native_mesh_publisher
            setter.argtypes = (ctypes.c_void_p, callback_type)
            deliver = module.sagas_publish_native_mesh
            deliver.argtypes = (ctypes.POINTER(Mesh),)
            setter(ctypes.c_void_p(0x4321), publisher)
            deliver(ctypes.byref(mesh))
            self.assertEqual(seen, [(0x4321, ctypes.addressof(mesh), 3, 7)])
            self.assertEqual(delivered.value, 1)
            setter(None, callback_type())
            deliver(ctypes.byref(mesh))
            self.assertEqual(delivered.value, 1)  # absent publisher leaves legacy path available
            self.assertEqual(len(seen), 1)


if __name__ == "__main__":
    unittest.main()
