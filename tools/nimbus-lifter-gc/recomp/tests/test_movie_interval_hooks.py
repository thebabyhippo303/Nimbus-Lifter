# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Focused checks for the typed movie interval instrumentation policy."""
import unittest

from recomp.frontend.decode import decode
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import Lifter, build
from recomp.ir.effects import runtime_table
from recomp.ir.verify import verify


class Image:
    def __init__(self, words):
        self.data=b''.join(word.to_bytes(4,'big') for word in words)
    def read(self, address, size):
        return self.data[:size]


def calls(nodes, name):
    found=[]
    for node in nodes:
        if node.op=='call' and node.args[0]==name:
            found.append(node)
        elif node.op=='if':
            found.extend(calls(node.args[1],name))
            found.extend(calls(node.args[2],name))
    return found


class MovieIntervalHookTests(unittest.TestCase):
    def test_entry_hook_is_first_instruction_and_effects_verify(self):
        function_range=FunctionRange(0x801D9420,0x801D9428,'Fmv__PlaybackThreadMain')
        function=build(Image([0x48000005,0x60000000]),function_range,movie_interval=True)
        self.assertEqual(function.instructions[0].nodes[0].args[0],
                         'sagas_movie_interval_enter')
        verify(function,runtime_table('nimbus-r2'))
        without_hook=build(Image([0x48000005,0x60000000]),function_range)
        self.assertFalse(calls(without_hook.instructions[0].nodes,
                               'sagas_movie_interval_enter'))

    def test_only_taken_external_nonlink_return_calls_sidecar_before_pc_write(self):
        function_range=FunctionRange(0x1000,0x1004,'fixture')
        instruction=decode(0x4E800020,0x1000)  # blr
        lifter=Lifter(instruction,function_range,frozenset(),(0x2000,0x3000),256,
                      movie_interval=True)
        nodes=lifter.lower()
        self.assertEqual(len(calls(nodes,'sagas_movie_interval_return')),1)
        # The dynamic target SSA value is correctly materialized before the
        # taken-branch condition, so find the governing conditional by op.
        outer=next(node for node in nodes if node.op=='if')
        self.assertEqual(outer.op,'if')
        body=outer.args[1]
        guard=body[0]
        self.assertEqual(guard.op,'if')
        self.assertEqual(guard.args[0].op,'&&')
        self.assertEqual(guard.args[1][0].args[0],
                         'sagas_movie_interval_return')
        pc_index=next(i for i,node in enumerate(body)
                      if node.op=='write' and node.args[0]=='pc')
        self.assertLess(body.index(guard),pc_index)
        # Check the guard's meaning instead of indexing its expression tree.
        # Its only SSA input is the already-masked branch target.
        from recomp.ir.ops import Value
        def evaluate(value, target):
            if isinstance(value, Value):
                return target
            if value.op == 'constant':
                return value.args[0]
            left, right = (evaluate(arg, target) for arg in value.args)
            if value.op == '!=':
                return left != right
            if value.op == '&&':
                return bool(left and right)
            self.fail('unexpected guard operation: ' + value.op)
        for target in (0, 0x2000, 0x2004, 0x2400, 0x3000, 0xFFFFFFFC):
            with self.subTest(target=target):
                self.assertEqual(evaluate(guard.args[0], target),
                                 target not in (0x2000, 0x3000))

    def test_link_bclr_never_runs_return_sidecar(self):
        instruction=decode(0x4E800021,0x1000)  # blrl
        lifter=Lifter(instruction,FunctionRange(0x1000,0x1004,'fixture'),
                      frozenset(),(0x2000,),256,movie_interval=True)
        self.assertFalse(calls(lifter.lower(),'sagas_movie_interval_return'))

    def test_instrumented_function_requires_proven_return_points(self):
        with self.assertRaisesRegex(ValueError,'proven linked return point'):
            build(Image([0x60000000]),FunctionRange(0x801D9420,0x801D9424,
                  'Fmv__PlaybackThreadMain'),movie_interval=True)


if __name__=='__main__':
    unittest.main()
