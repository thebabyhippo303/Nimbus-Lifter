# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Bounded compilation scheduling preserves link order and stops on failure."""

import threading
import unittest

from recomp.build_core import compile_bounded, compile_priority_first


class CompileBoundedTests(unittest.TestCase):
    def test_success_returns_original_link_order_after_out_of_order_finish(self):
        third_started = threading.Event()
        completion = []

        def worker(index):
            if index == 0:
                self.assertTrue(third_started.wait(2))
            if index == 2:
                completion.append(index)
                third_started.set()
            else:
                completion.append(index)
            return f"object_{index}.o"

        jobs = list(range(7))
        objects = compile_bounded(jobs, worker, 3)
        self.assertEqual(objects, [f"object_{index}.o" for index in jobs])
        self.assertLess(completion.index(2), completion.index(0))

    def test_first_failure_never_submits_remaining_jobs(self):
        started = []
        lock = threading.Lock()
        release = threading.Event()

        def worker(index):
            with lock:
                started.append(index)
            if index == 0:
                raise RuntimeError("synthetic compile failure")
            release.wait(0.2)
            return index

        with self.assertRaisesRegex(RuntimeError, "synthetic compile failure"):
            compile_bounded(list(range(100)), worker, 2)
        release.set()
        self.assertIn(0, started)
        self.assertTrue(set(started) <= {0, 1}, started)

    def test_external_sources_launch_first_without_changing_link_order(self):
        jobs = ["unity_0", "external_0", "unity_1", "external_1"]
        launched = []

        def worker(job):
            launched.append(job)
            return job + ".o"

        objects = compile_priority_first(jobs, worker, 1, (1, 3))
        self.assertEqual(launched, ["external_0", "external_1", "unity_0", "unity_1"])
        self.assertEqual(objects, [job + ".o" for job in jobs])

    def test_external_failure_prevents_unity_launch(self):
        jobs = ["unity_0", "external_bad", "unity_1"]
        launched = []

        def worker(job):
            launched.append(job)
            if job == "external_bad":
                raise RuntimeError("external ABI compile error")
            return job + ".o"

        with self.assertRaisesRegex(RuntimeError, "external ABI compile error"):
            compile_priority_first(jobs, worker, 1, (1,))
        self.assertEqual(launched, ["external_bad"])


if __name__ == "__main__":
    unittest.main()
