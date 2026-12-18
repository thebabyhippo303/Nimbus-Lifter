# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compiler include search and GPL boundary checks for private hybrid inputs."""

from recomp.workspace import SOURCE_ROOT
import hashlib
from pathlib import Path
import shutil
import subprocess
import tempfile
from types import SimpleNamespace
import unittest

from recomp.backend.include_overlay import preflight, preflight_registry, prepare_depfile_verifier, verify_depfile


def record(path):
    return {"path": str(path), "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
            "ownership": "owner"}


class IncludeOverlayTests(unittest.TestCase):
    def test_native_standard_headers_allowed_without_broadening_foreign_headers(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);interfaces,stage=self.interfaces(root)
            source=root/'wrapper.c'
            source.write_text('#include <sys/stat.h>\n#include <stdatomic.h>\n#include <cstddef>\n')
            plan=preflight([record(source)],include_dirs=[stage],
                           approved_sources=[record(source)],interfaces=interfaces)
            self.assertEqual(len(plan.audit['sources']),1)
            source.write_text('#include <vendor/arbitrary.h>\n')
            with self.assertRaises(ValueError):
                preflight([record(source)],include_dirs=[stage],
                          approved_sources=[record(source)],interfaces=interfaces)

    def interfaces(self, directory):
        stage = directory / "stage"
        stage.mkdir()
        result = {}
        for name in ("cpu", "types", "generated", "runtime", "prelude", "mesh"):
            path = stage / f"nimbus_{name}.h"
            path.write_text("/* synthetic own interface */\n")
            result[name] = path
        return result, stage

    def test_nested_quoted_legacy_cpu_is_mapped_before_read(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            interfaces, stage = self.interfaces(root)
            src = root / "wrapper.c"
            nested = root / "native_modules.h"
            old_cpu = root / "cpu.h"
            src.write_text('#include "native_modules.h"\n')
            nested.write_text('#include "cpu.h"\n')
            old_cpu.write_bytes(b"\xff\xfe legacy file must never be decoded")
            plan = preflight([record(src)], include_dirs=[stage],
                             approved_sources=[record(src), record(nested)],
                             interfaces=interfaces)
            self.assertEqual(plan.audit["mapped_interfaces"][0]["virtual"], str(old_cpu))
            self.assertEqual(plan.audit["mapped_interfaces"][0]["target"],
                             str(interfaces["cpu"]))
            self.assertIn('"external-contents"', plan.overlay_json())

    def test_source_directory_precedes_first_include_directory(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            interfaces, stage = self.interfaces(root)
            src = root / "wrapper.c"
            sibling = root / "native_modules.h"
            staged = stage / "native_modules.h"
            src.write_text('#include "native_modules.h"\n')
            sibling.write_bytes(b"\xff\xfe unapproved content must not be decoded")
            staged.write_text("/* first -I directory is not enough */\n")
            with self.assertRaisesRegex(ValueError, "unapproved local include.*native_modules"):
                preflight([record(src)], include_dirs=[stage],
                          approved_sources=[record(src), record(staged)],
                          interfaces=interfaces)

    def test_native_mesh_api_maps_to_owned_interface_before_legacy_read(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            interfaces, stage = self.interfaces(root)
            source = root / "drawmesh_adapter.h"
            old_api = root / "native_mesh_api.h"
            source.write_text('#include "native_mesh_api.h"\n')
            old_api.write_bytes(b"\xff\xfe unapproved legacy bytes")
            plan = preflight([record(source)], include_dirs=[stage],
                             approved_sources=[record(source)], interfaces=interfaces)
            self.assertEqual(plan.audit["mapped_interfaces"][0]["virtual"], str(old_api))
            self.assertEqual(plan.audit["mapped_interfaces"][0]["target"],
                             str(interfaces["mesh"]))
            self.assertNotIn(str(old_api), {row["path"] for row in plan.audit["sources"]})

    def test_r2_registry_overlay_uses_the_published_legacy_type_shim(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            stage = root / 'stage'; stage.mkdir()
            generated = stage / 'generated.h'; generated.write_text('/* generated */\n')
            (stage / 'nimbus_hy_rt.h').write_text('/* runtime */\n')
            (stage / 'tw_prelude.h').write_text('/* prelude */\n')
            source = root / 'wrapper.c'
            source.write_text('#include "cpu/nimbus_types.h"\n')
            record = SimpleNamespace(path=str(source), sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
                                     ownership='owner', role='wrapper')
            registry = SimpleNamespace(external_sources=[record], legacy_count=1)
            plan = preflight_registry(registry, stage_dir=stage, generated_header=generated,
                                      runtime_root=SOURCE_ROOT/'runtime/nimbus-cpu-r2')
            mapping = next(row for row in plan.audit['mapped_interfaces']
                           if row['target'].endswith('/include/cpu/nimbus_types.h'))
            self.assertEqual(mapping['target'], str(SOURCE_ROOT/
                                                    'runtime/nimbus-cpu-r2/include/cpu/nimbus_types.h'))

    def test_registry_preflight_seeds_support_translation_units_and_binds_mesh_target(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            stage = root / "stage"
            stage.mkdir()
            generated = stage / "generated.h"
            generated.write_text("/* generated */\n")
            (stage / "nimbus_hy_rt.h").write_text("/* runtime */\n")
            (stage / "tw_prelude.h").write_text("/* prelude */\n")
            wrapper = root / "wrapper.c"
            wrapper.write_text("/* legacy wrapper seed */\n")
            support = root / "native_mesh_provider.c"
            support.write_text('#include "native_mesh_api.h"\n')
            virtual_api = root / "native_mesh_api.h"
            virtual_api.write_bytes(b"\xff\xfe unapproved legacy bytes must be shadowed")
            rows = [SimpleNamespace(path=str(wrapper), sha256=hashlib.sha256(wrapper.read_bytes()).hexdigest(),
                                    ownership="game_derived", role="wrapper"),
                    SimpleNamespace(path=str(support), sha256=hashlib.sha256(support.read_bytes()).hexdigest(),
                                    ownership="game_derived", role="support")]
            registry = SimpleNamespace(external_sources=rows, legacy_count=1)
            runtime = SOURCE_ROOT / "runtime/nimbus-cpu-r2"
            plan = preflight_registry(registry, stage_dir=stage, generated_header=generated,
                                      runtime_root=runtime)
            mapping = next(row for row in plan.audit["mapped_interfaces"]
                           if row["target"].endswith("/runtime/nimbus_native_mesh_api.h"))
            target = Path(mapping["target"])
            self.assertEqual(mapping["virtual"], str(virtual_api.resolve()))
            self.assertEqual(mapping["sha256"], hashlib.sha256(target.read_bytes()).hexdigest())
            verifier = prepare_depfile_verifier(plan)
            self.assertEqual(verifier.mapped[virtual_api.resolve()].resolved, target.resolve())
            self.assertEqual(verifier.mapped[virtual_api.resolve()].sha256, mapping["sha256"])

            hidden = root / "unlisted_private.h"
            hidden.write_text("/* present, but not manifest-approved */\n")
            support.write_text('#include "unlisted_private.h"\n')
            rows[1] = SimpleNamespace(path=str(support), sha256=hashlib.sha256(support.read_bytes()).hexdigest(),
                                     ownership="game_derived", role="support")
            with self.assertRaisesRegex(ValueError, "unapproved local include"):
                preflight_registry(registry, stage_dir=stage, generated_header=generated,
                                   runtime_root=runtime)

            missing_wrapper_registry = SimpleNamespace(external_sources=[rows[1]], legacy_count=1)
            with self.assertRaisesRegex(ValueError, "no wrapper source records"):
                preflight_registry(missing_wrapper_registry, stage_dir=stage, generated_header=generated,
                                   runtime_root=runtime)

    def test_nested_include_c_is_audited_and_forbidden_template_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            interfaces, stage = self.interfaces(root)
            src = root / "wrapper.c"
            nested = root / "included.c"
            src.write_text('#include "included.c"\n')
            nested.write_text('#include "generated.h"\n')
            plan = preflight([record(src)], include_dirs=[stage],
                             approved_sources=[record(src), record(nested)],
                             interfaces=interfaces)
            self.assertEqual(len(plan.audit["sources"]), 2)
            self.assertEqual(plan.audit["mapped_interfaces"][0]["target"],
                             str(interfaces["generated"]))
            nested.write_text('#include "replacements.c"\n')
            with self.assertRaisesRegex(ValueError, "forbidden legacy implementation"):
                preflight([record(src)], include_dirs=[stage],
                          approved_sources=[record(src), record(nested)],
                          interfaces=interfaces)

    def test_clang_overlay_beats_nested_quoted_header(self):
        clang = shutil.which("clang-20") or shutil.which("clang")
        if clang is None:
            self.skipTest("clang is unavailable")
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            interfaces, stage = self.interfaces(root)
            interfaces["cpu"].write_text("#define NIMBUS_CPU_OK 1\n")
            src = root / "wrapper.c"
            nested = root / "native_modules.h"
            old_cpu = root / "cpu.h"
            src.write_text('#include "native_modules.h"\n'
                           'int wrapper(void) { return NIMBUS_CPU_OK; }\n')
            nested.write_text('#include "cpu.h"\n')
            old_cpu.write_text('#error "legacy CPU header reached"\n')
            plan = preflight([record(src)], include_dirs=[stage],
                             approved_sources=[record(src), record(nested)],
                             interfaces=interfaces)
            overlay = root / "overlay.json"
            overlay.write_text(plan.overlay_json())
            common = [clang, "-std=c11", "-Werror", "-fsyntax-only", "-I", str(stage), str(src)]
            without = subprocess.run(common, capture_output=True, text=True, check=False)
            self.assertNotEqual(without.returncode, 0)
            with_overlay = subprocess.run(common[:1] + ["-ivfsoverlay", str(overlay)] + common[1:],
                                          capture_output=True, text=True, check=False)
            self.assertEqual(with_overlay.returncode, 0, with_overlay.stderr)

    def test_depfile_rejects_unapproved_header(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            interfaces, stage = self.interfaces(root)
            src = root / "wrapper.c"
            src.write_text('#include "cpu.h"\n')
            plan = preflight([record(src)], include_dirs=[stage],
                             approved_sources=[record(src)], interfaces=interfaces)
            depfile = root / "wrapper.d"
            depfile.write_text(f"wrapper.o: {src} {root / 'cpu.h'}\n")
            self.assertEqual(len(verify_depfile(depfile, plan)), 2)
            interfaces["cpu"].write_text("/* staged target changed */\n")
            with self.assertRaisesRegex(ValueError, "mapped compiler dependency SHA-256 mismatch"):
                verify_depfile(depfile, plan)
            unknown = root / "unclassified.h"
            unknown.write_text("/* unknown */\n")
            depfile.write_text(f"wrapper.o: {src} {unknown}\n")
            with self.assertRaisesRegex(ValueError, "unapproved include"):
                verify_depfile(depfile, plan)

    def test_prepared_verifier_rechecks_approved_bytes_across_translation_units(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            interfaces, stage = self.interfaces(root)
            source = root / "wrapper.c"
            header = root / "local.h"
            source.write_text('#include "local.h"\n')
            header.write_text("#define LOCAL_VALUE 1\n")
            plan = preflight([record(source)], include_dirs=[stage],
                             approved_sources=[record(source), record(header)],
                             interfaces=interfaces)
            verifier = prepare_depfile_verifier(plan)
            first, second = root / "first.d", root / "second.d"
            for depfile in (first, second):
                depfile.write_text(f"object.o: {source} {header}\n")
            verifier.verify(first)
            header.write_text("#define LOCAL_VALUE 2\n")
            with self.assertRaisesRegex(ValueError, "compiler dependency SHA-256 mismatch"):
                verifier.verify(second)

    def test_prepared_verifier_rechecks_mapped_bytes_and_new_paths(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            interfaces, stage = self.interfaces(root)
            source = root / "wrapper.c"
            virtual = root / "cpu.h"
            source.write_text('#include "cpu.h"\n')
            plan = preflight([record(source)], include_dirs=[stage],
                             approved_sources=[record(source)], interfaces=interfaces)
            verifier = prepare_depfile_verifier(plan)
            first, second = root / "first.d", root / "second.d"
            for depfile in (first, second):
                depfile.write_text(f"object.o: {source} {virtual}\n")
            verifier.verify(first)
            interfaces["cpu"].write_text("/* changed mapped target */\n")
            with self.assertRaisesRegex(ValueError, "mapped compiler dependency SHA-256 mismatch"):
                verifier.verify(second)
            unknown = root / "unknown.h"
            second.write_text(f"object.o: {source} {unknown}\n")
            with self.assertRaisesRegex(ValueError, "unapproved include"):
                verifier.verify(second)

    def test_prepared_verifier_rejects_same_byte_symlink_retarget(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            interfaces, stage = self.interfaces(root)
            source = root / "wrapper.c"
            first_target, second_target = root / "first.h", root / "second.h"
            link = root / "local.h"
            first_target.write_text("#define SAME 1\n")
            second_target.write_text("#define SAME 1\n")
            link.symlink_to(first_target)
            source.write_text('#include "local.h"\n')
            plan = preflight([record(source)], include_dirs=[stage],
                             approved_sources=[record(source), record(link)],
                             interfaces=interfaces)
            verifier = prepare_depfile_verifier(plan)
            depfile = root / "wrapper.d"
            depfile.write_text(f"object.o: {source} {link}\n")
            verifier.verify(depfile)
            link.unlink()
            link.symlink_to(second_target)
            with self.assertRaisesRegex(ValueError, "target changed|unapproved include"):
                verifier.verify(depfile)


if __name__ == "__main__":
    unittest.main()
