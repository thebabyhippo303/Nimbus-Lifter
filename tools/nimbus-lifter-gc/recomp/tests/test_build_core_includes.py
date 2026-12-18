# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Clang must resolve Nimbus CPU interfaces before legacy replacement -I roots."""

from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from recomp.build_core import owned_first_include_flags,namespace_compile_flags,verify_canonical_dependencies


class BuildCoreIncludeTests(unittest.TestCase):
    def test_canonical_flag_is_scoped_and_explicit_legacy_include_is_rejected(self):
        self.assertEqual(namespace_compile_flags([],canonical=True),['-DNIMBUS_NO_LEGACY_NAMES'])
        prelude=Path('/owned/runtime/include/nimbus_prelude.h')
        self.assertEqual(namespace_compile_flags([],canonical=True,compatibility=True,prelude=prelude),[
            '-include',str(prelude),
            '-Ddolrecomp_f32_from_bits=nimbus_f64_from_f32_bits',
            '-Ddolrecomp_f32_to_bits=nimbus_f32_bits_from_f64'])
        self.assertEqual(namespace_compile_flags([],canonical=False,compatibility=True,prelude=prelude),[])
        clang=shutil.which('clang-20') or shutil.which('clang')
        if clang is None:self.skipTest('Clang is unavailable')
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);runtime=root/'r2'
            include=runtime/'include';(include/'cpu').mkdir(parents=True)
            (include/'nimbus_cpu.h').write_text('typedef struct NimbusCPU { int pc; } NimbusCPU;\n')
            (include/'cpu/cpu.h').write_text('#include "nimbus_cpu.h"\ntypedef NimbusCPU CPUState;\n')
            source=root/'probe.c';depfile=root/'probe.d'
            source.write_text('#include "nimbus_cpu.h"\nNimbusCPU cpu;\n')
            command=[clang,'-DNIMBUS_NO_LEGACY_NAMES','-I'+str(include),'-MMD','-MF',str(depfile),
                     '-fsyntax-only',str(source)]
            subprocess.run(command,check=True,capture_output=True)
            verify_canonical_dependencies(depfile,runtime)
            # A direct shim include still compiles with the strict macro. Its
            # actual dependency, rather than the macro alone, must block it.
            source.write_text('#include "cpu/cpu.h"\nCPUState cpu;\n')
            subprocess.run(command,check=True,capture_output=True)
            with self.assertRaisesRegex(ValueError,'reached a legacy runtime shim'):
                verify_canonical_dependencies(depfile,runtime)
            virtual=root/'absent-virtual/cpu/cpu.h'
            depfile.write_text('probe.o: '+str(source)+' '+str(virtual)+'\n')
            with self.assertRaisesRegex(ValueError,'reached a legacy runtime shim'):
                verify_canonical_dependencies(depfile,runtime,
                                              {virtual:include/'cpu/cpu.h'})
            virtual.parent.mkdir(parents=True)
            virtual.write_text('/* physical file hidden by the VFS mapping */\n')
            (root/'other').mkdir()
            spelled=root/'other/../absent-virtual/cpu/cpu.h'
            depfile.write_text('probe.o: '+str(source)+' '+str(spelled)+'\n')
            with self.assertRaisesRegex(ValueError,'reached a legacy runtime shim'):
                verify_canonical_dependencies(depfile,runtime,
                                              {virtual:include/'cpu/cpu.h'})

    def test_owned_cpu_header_wins_for_c_and_cpp(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            owned, tree, hand, bridge, legacy, source_dir = (
                root / name for name in ("owned", "tree", "hand", "bridge", "legacy", "source"))
            for directory in (owned, tree, hand, bridge, legacy, source_dir):
                directory.mkdir()
            (owned / "cpu").mkdir()
            (legacy / "cpu").mkdir()
            (owned / "cpu/cpu.h").write_text("#define NIMBUS_CPU_PROBE 731\n")
            (legacy / "cpu/cpu.h").write_text('#error "legacy CPU header selected"\n')
            includes = owned_first_include_flags(owned, tree, hand, bridge, [legacy])
            for executable, suffix in ((shutil.which("clang-20") or shutil.which("clang"), ".c"),
                                       (shutil.which("clang++-20") or shutil.which("clang++"), ".cpp")):
                if executable is None:
                    continue
                with self.subTest(suffix=suffix):
                    source = source_dir / ("probe" + suffix)
                    source.write_text('#include "cpu/cpu.h"\nint probe = NIMBUS_CPU_PROBE;\n')
                    result = subprocess.run([executable, *includes, "-E", "-P", str(source)],
                                            capture_output=True, text=True)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertIn("int probe = 731;", result.stdout)
            if not (shutil.which("clang-20") or shutil.which("clang") or
                    shutil.which("clang++-20") or shutil.which("clang++")):
                self.skipTest("Clang is unavailable")

    def test_quoted_sibling_still_precedes_include_dirs(self):
        clang = shutil.which("clang-20") or shutil.which("clang")
        if clang is None:
            self.skipTest("Clang is unavailable")
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            owned = root / "owned"
            sibling = root / "source/cpu"
            owned.joinpath("cpu").mkdir(parents=True)
            sibling.mkdir(parents=True)
            owned.joinpath("cpu/cpu.h").write_text("#define NIMBUS_CPU_PROBE 731\n")
            sibling.joinpath("cpu.h").write_text("#define NIMBUS_CPU_PROBE 911\n")
            source = sibling.parent / "probe.c"
            source.write_text('#include "cpu/cpu.h"\nint probe = NIMBUS_CPU_PROBE;\n')
            result = subprocess.run([clang, *owned_first_include_flags(owned, root, root),
                                     "-E", "-P", str(source)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("int probe = 911;", result.stdout)

    def test_r2_quote_roots_precede_legacy_include_search_without_changing_default(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            runtime = root / 'nimbus-cpu-r2'
            include, source = runtime / 'include', runtime / 'src'
            include.mkdir(parents=True); source.mkdir()
            tree, hand = root / 'tree', root / 'hand'
            tree.mkdir(); hand.mkdir()
            legacy = root / 'legacy'; legacy.mkdir()
            default_flags = owned_first_include_flags(include, tree, hand, legacy_include_dirs=[legacy])
            self.assertEqual(default_flags, ['-I'+str(include), '-I'+str(tree), '-I'+str(hand),
                                             '-I'+str(legacy)])
            r2_flags = owned_first_include_flags(include, tree, hand, legacy_include_dirs=[legacy],
                                                 quoted_include_dirs=(include, source))
            self.assertEqual(r2_flags[:4], ['-iquote', str(include), '-iquote', str(source)])
            self.assertEqual(r2_flags[4:], default_flags)


if __name__ == "__main__":
    unittest.main()
