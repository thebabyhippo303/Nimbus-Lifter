# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Only replacement wrappers may ignore generated unused constructs."""

import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from recomp.build_core import load_wrapper_warning_review, source_compile_flags


class BuildCoreDiagnosticTests(unittest.TestCase):
    def test_unused_wrapper_constructs_are_scoped_and_real_errors_still_fail(self):
        clang = shutil.which("clang-20") or shutil.which("clang")
        if clang is None:
            self.skipTest("Clang is unavailable")
        with tempfile.TemporaryDirectory() as temporary:
            source = Path(temporary) / "sample.c"
            base = ["-std=c11", "-Wall", "-Wextra", "-Werror"]

            def check(wrapper):
                return subprocess.run([clang, *source_compile_flags(base, source,
                                       replacement_wrapper=wrapper), "-fsyntax-only", str(source)],
                                      capture_output=True, text=True)

            source.write_text("int callback(int unused) { return 1; }\n")
            self.assertNotEqual(check(False).returncode, 0)  # emitted/runtime/bridge policy
            wrapper = check(True)
            self.assertEqual(wrapper.returncode, 0, wrapper.stderr)  # selected wrapper policy

            source.write_text("int callback(void) { int unused_local = 4; 1 + 2; return 1; }\n")
            self.assertNotEqual(check(False).returncode, 0)  # unused variable and value
            wrapper = check(True)
            self.assertEqual(wrapper.returncode, 0, wrapper.stderr)

            source.write_text('int callback(int a) { if ((a == 1)) return 1; return 0; }\n')
            self.assertNotEqual(check(False).returncode, 0)
            wrapper = check(True)
            self.assertEqual(wrapper.returncode, 0, wrapper.stderr)

            source.write_text("int callback(int unused) { return missing_symbol; }\n")
            actual_error = check(True)
            self.assertNotEqual(actual_error.returncode, 0)
            self.assertIn("missing_symbol", actual_error.stderr)

            source.write_text("int callback(unsigned a, int b) { return a < b; }\n")
            other_warning = check(True)
            self.assertNotEqual(other_warning.returncode, 0)
            self.assertIn("sign-compare", other_warning.stderr)

            clangxx = shutil.which("clang++-20") or shutil.which("clang++")
            if clangxx is not None:
                fiber = Path(temporary) / "fiber.cpp"
                fiber.write_text("int callback(int unused) { return 1; }\n")
                fiber_check = subprocess.run(
                    [clangxx, *source_compile_flags(base, fiber), "-fsyntax-only", str(fiber)],
                    capture_output=True, text=True)
                self.assertNotEqual(fiber_check.returncode, 0)  # recorded fiber remains strict

    def test_warning_review_is_exact_source_bound_and_cannot_allow_uninitialized(self):
        with tempfile.TemporaryDirectory() as temporary:
            source = Path(temporary) / 'wrapper.c'
            source.write_text('int probe(unsigned a, int b) { return a < b; }\n')
            digest = hashlib.sha256(source.read_bytes()).hexdigest()
            external = [{'path':str(source),'sha256':digest,'role':'wrapper'}]
            review_path = Path(temporary) / 'review.json'
            row = {'path':str(source),'sha256':digest,'warnings':['sign-compare'],
                   'reason':'Preserve the accepted C usual arithmetic conversions.'}
            review_path.write_text(json.dumps({'schema':1,'sources':[row]}))
            policies, receipt = load_wrapper_warning_review(review_path,external)
            self.assertEqual(policies[str(source)],('-Wno-error=sign-compare',))
            self.assertEqual(receipt['sha256'],hashlib.sha256(review_path.read_bytes()).hexdigest())
            clang = shutil.which('clang-20') or shutil.which('clang')
            if clang:
                flags = source_compile_flags(['-std=c11','-Wall','-Wextra','-Werror'],source,
                                             replacement_wrapper=True,
                                             reviewed_warnings=policies[str(source)])
                result = subprocess.run([clang,*flags,'-fsyntax-only',str(source)],capture_output=True,text=True)
                self.assertEqual(result.returncode,0,result.stderr)
                self.assertIn('warning:',result.stderr)  # still visible in the build log
            for change in ({'sha256':'0'*64},{'warnings':['sometimes-uninitialized']},
                           {'path':str(source.with_name('other.c'))}):
                review_path.write_text(json.dumps({'schema':1,'sources':[dict(row,**change)]}))
                with self.assertRaises(ValueError):
                    load_wrapper_warning_review(review_path,external)


if __name__ == "__main__":
    unittest.main()
