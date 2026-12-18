#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import pathlib, subprocess, sys, tempfile, unittest
from agb_input_walk import walk, phases, DEFAULT_PHASES, KEYS
TOOL = str(pathlib.Path(__file__).with_name('agb_input_walk.py'))
class InputWalkTests(unittest.TestCase):
 def test_same_seed_same_script_and_bounds(self):
  plan = phases(DEFAULT_PHASES)
  a = walk(7, 9000, (600, 1000), plan, (6, 80), (4, 40)); b = walk(7, 9000, (600, 1000), plan, (6, 80), (4, 40))
  self.assertEqual(a, b); self.assertNotEqual(a, walk(8, 9000, (600, 1000), plan, (6, 80), (4, 40)))
  self.assertEqual(a[0][2], 'START'); self.assertTrue(600 <= a[0][0] <= 1000 and 6 <= a[0][1] - a[0][0] <= 14)
  for (f0, f1, k), (g0, _, _) in zip(a, a[1:]):
   self.assertTrue(6 <= g0 - f0 <= 80); self.assertTrue(set(k.split('+')) <= KEYS)
  for f0, f1, k in a[1:]:
   self.assertTrue(f1 < 9000 and 0 <= f1 - f0 <= 40)
   self.assertIn(k, plan[0][1] if f0 < 2600 else plan[1][1])
 def test_no_start_and_cli(self):
  self.assertNotEqual(walk(1, 2000, None, phases(['0:A']), (100, 100), (5, 5))[0][2], 'START')
  with tempfile.TemporaryDirectory() as tmp:
   out = pathlib.Path(tmp) / 'w.in'
   subprocess.run([sys.executable, '-I', TOOL, str(out), '--seed', '3', '--frames', '3000', '--phase', '1500:A,UP', '--phase', '0:RIGHT+A'], check=True, stdout=subprocess.PIPE)
   rows = [l.split() for l in out.read_text().splitlines() if not l.startswith('#')]
   self.assertTrue(rows and all(r[2] in ('START', 'A', 'UP', 'RIGHT+A') for r in rows))
   bad = subprocess.run([sys.executable, '-I', TOOL, str(out), '--seed', '3', '--phase', '0:JUMP'], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
   self.assertNotEqual(bad.returncode, 0)
   zero = subprocess.run([sys.executable, '-I', TOOL, str(out), '--seed', '3', '--gap', '0:0'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=20)
   self.assertNotEqual(zero.returncode, 0)
if __name__ == '__main__': unittest.main()
