# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""CLI boundary for unqualified, opt-in IR candidate passes."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from recomp.tests.test_frontend import image_bytes
from recomp.backend import cprint
from recomp.frontend import dol, ranges
from recomp.ir.build import build
from recomp.ir.verify import verify


class CandidateCliTests(unittest.TestCase):
    def invoke(self, *args):
        return subprocess.run([sys.executable, "-m", "recomp", "emit", *map(str, args)],
                              capture_output=True, text=True)

    def fixture(self, root):
        image = root / "small.dol"
        mapping = root / "small.map"
        # addi r3,r3,1; blr: the candidate has a real GPR slot to promote.
        image.write_bytes(image_bytes((0x38630001, 0x4E800020)))
        mapping.write_text("80001000 8 increment\n")
        return image, mapping

    def test_promote_candidate_and_raw_default(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            image, mapping = self.fixture(root)
            raw = root / "raw"
            candidate = root / "candidate"
            common = ("--dol", image, "--map", mapping)
            result = self.invoke(*common, "--out", raw)
            self.assertEqual(result.returncode, 0, result.stderr)
            raw_c = (raw / "funcs/func_80001000.c").read_bytes()
            raw_manifest = json.loads((raw / "manifest.json").read_text())
            loaded = dol.load(image.read_bytes())
            function_range = ranges.tile(loaded, ranges.read_map(mapping.read_text()))[0]
            raw_function = build(loaded, function_range)
            verify(raw_function)
            expected_raw, _ = cprint.emit(raw_function, raw_manifest["options_hash"])
            self.assertEqual(raw_c, expected_raw.encode())

            result = self.invoke(*common, "--out", candidate, "--candidate-pass", "promote")
            self.assertEqual(result.returncode, 0, result.stderr)
            promoted_c = (candidate / "funcs/func_80001000.c").read_text()
            manifest = json.loads((candidate / "manifest.json").read_text())
            self.assertNotIn(b"n_gpr_3", raw_c)
            self.assertIn("u32 n_gpr_3 = cpu->gpr[3];", promoted_c)
            self.assertEqual((raw / "funcs/func_80001000.c").read_bytes(), raw_c)
            self.assertEqual(raw_manifest["options"]["functions"]["func_80001000"]["passes"], [])
            self.assertNotIn("candidate_passes", raw_manifest["options"])
            self.assertNotIn("candidate_passes", raw_manifest["validation"])
            self.assertEqual(manifest["options"]["candidate_passes"], ["promote"])
            self.assertEqual(manifest["options"]["functions"]["func_80001000"]["candidate_passes"],
                             ["promote"])
            self.assertNotEqual(manifest["options_hash"], raw_manifest["options_hash"])
            self.assertEqual(manifest["validation"], {
                "status": "not_gated", "passes": [], "hand_units": [], "candidate_passes": ["promote"]})
            line_index = json.loads((candidate / "lines.json").read_text())
            self.assertTrue(any(
                row["producer"] == "promote"
                for record in line_index["files"].values()
                for row in json.loads((candidate / record["path"]).read_text())))

    def test_mutable_function_is_excluded(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            image, mapping = self.fixture(root)
            game = root / "game.yaml"
            game.write_text(json.dumps({"schema": 1, "game": "GZEE70",
                                        "defaults": {"passes": [], "mutable": True}}))
            out = root / "mutable"
            result = self.invoke("--game", game, "--dol", image, "--map", mapping,
                                 "--out", out, "--candidate-pass", "promote")
            self.assertEqual(result.returncode, 0, result.stderr)
            manifest = json.loads((out / "manifest.json").read_text())
            self.assertEqual(manifest["options"]["functions"]["func_80001000"]["candidate_passes"], [])
            self.assertNotIn("n_gpr_3", (out / "funcs/func_80001000.c").read_text())

    def test_unknown_or_repeated_candidate_is_rejected(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            image, mapping = self.fixture(root)
            for arguments in (("--candidate-pass", "unknown"),
                              ("--candidate-pass", "promote", "--candidate-pass", "promote")):
                out = root / ("unknown" if "unknown" in arguments else "repeated")
                result = self.invoke("--dol", image, "--map", mapping, "--out", out, *arguments)
                self.assertNotEqual(result.returncode, 0)
                self.assertFalse(out.exists())


if __name__ == "__main__":
    unittest.main()
