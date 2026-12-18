# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import json
from pathlib import Path
import tempfile
import unittest

from recomp.tests.production_adapter import read_timing_profile, schedule_batches


def symbols(count):
    return [f'func_{0x80000000 + index * 4:08X}' for index in range(count)]


class GateScheduleTests(unittest.TestCase):
    def test_reorders_only_whole_blocks_by_summed_time(self):
        names=symbols(70)
        timings={name:1.0 for name in names[:32]}
        timings.update({name:2.0 for name in names[32:64]})
        timings.update({name:3.0 for name in names[64:]})

        ordered,details=schedule_batches(names,timings,32)

        self.assertEqual(ordered,names[32:64]+names[:32]+names[64:])
        self.assertEqual([len(row['functions']) for row in details],[32,32,6])
        self.assertEqual([row['estimated_ms'] for row in details],[64.0,32.0,18.0])
        self.assertEqual(details[0]['functions'],names[32:64])

    def test_unknown_times_are_zero_and_keep_stable_block_order(self):
        names=symbols(70)
        timings={names[40]:5.0}
        ordered,details=schedule_batches(names,timings,32)
        self.assertEqual(ordered,names[32:64]+names[:32]+names[64:])
        self.assertEqual([row['estimated_ms'] for row in details],[5.0,0.0,0.0])
        ordered,details=schedule_batches(names,{},32)
        self.assertEqual(ordered,names)
        self.assertEqual([row['original_index'] for row in details],[0,1,2])

    def test_highest_timing_partial_tail_stays_last_and_rechunking_preserves_membership(self):
        names=symbols(70)
        timings={name:1.0 for name in names[:32]}
        timings.update({name:2.0 for name in names[32:64]})
        timings.update({name:100.0 for name in names[64:]})

        ordered,details=schedule_batches(names,timings,32)
        rechunked=[ordered[index:index+32] for index in range(0,len(ordered),32)]

        self.assertEqual(ordered,names[32:64]+names[:32]+names[64:])
        self.assertEqual(rechunked,[names[32:64],names[:32],names[64:]])
        self.assertEqual(details[-1]['original_index'],2)

    def test_reads_only_valid_function_stats_ms_metadata(self):
        names=symbols(2)
        with tempfile.TemporaryDirectory() as temporary:
            path=Path(temporary)/'summary.json'
            path.write_text(json.dumps({'functions':{
                names[0]:{'stats':{'ms':12.5},'detail':'ignored'},
                names[1]:{'status':'pass'},
            }}),encoding='utf-8')
            self.assertEqual(read_timing_profile(path),{names[0]:12.5})

    def test_rejects_malformed_profile_and_invalid_times(self):
        with tempfile.TemporaryDirectory() as temporary:
            path=Path(temporary)/'summary.json'
            for value in ({}, {'functions':[]}, {'functions':{'bad':{'stats':{'ms':1}}}},
                          {'functions':{symbols(1)[0]:{'stats':{'ms':-1}}}},
                          {'functions':{symbols(1)[0]:{'stats':{'ms':float('nan')}}}}):
                with self.subTest(value=value):
                    path.write_text(json.dumps(value),encoding='utf-8')
                    with self.assertRaises(ValueError):read_timing_profile(path)

    def test_invalid_batch_size_and_duplicate_selection_are_rejected(self):
        names=symbols(2)
        with self.assertRaises(ValueError):schedule_batches(names,{},0)
        with self.assertRaises(ValueError):schedule_batches([names[0],names[0]],{},1)


if __name__=='__main__':unittest.main()
