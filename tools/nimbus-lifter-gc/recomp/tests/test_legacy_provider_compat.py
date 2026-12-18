# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compatibility spellings stay confined to external legacy provider units."""

import unittest
from pathlib import Path

from recomp.build_core import namespace_compile_flags


class LegacyProviderCompatTests(unittest.TestCase):
    def test_aliases_are_forced_only_for_canonical_compatibility_units(self):
        prelude = Path("/owned/runtime/include/nimbus_prelude.h")
        expected = [
            "-include", str(prelude),
            "-Ddolrecomp_f32_from_bits=nimbus_f64_from_f32_bits",
            "-Ddolrecomp_f32_to_bits=nimbus_f32_bits_from_f64",
        ]
        self.assertEqual(namespace_compile_flags([], canonical=True, compatibility=True, prelude=prelude),
                         expected)
        self.assertEqual(namespace_compile_flags([], canonical=True, compatibility=False),
                         ["-DNIMBUS_NO_LEGACY_NAMES"])
        self.assertEqual(namespace_compile_flags([], canonical=False, compatibility=True, prelude=prelude), [])
        with self.assertRaisesRegex(ValueError, "owned Nimbus prelude"):
            namespace_compile_flags([], canonical=True, compatibility=True, prelude=None)


if __name__ == "__main__":
    unittest.main()
