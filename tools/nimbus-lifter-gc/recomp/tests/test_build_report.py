# Copyright (c) 2026 The Nimbus Project. All rights reserved.
from pathlib import Path
import unittest
from unittest.mock import patch

from recomp.build_report import object_sizes, batch_sizes, build_identity


class BuildReportTests(unittest.TestCase):
    def manifest(self):
        return {'version':'test1','options_hash':'options','options':{'compiler_sha256':'source'},
                'batches':[{'file':'batch_0000.c','functions':['func_80001000','func_80001004']}]}

    def test_size_parser_requires_full_ordered_roster(self):
        output='text data bss dec hex filename\n10 2 3 15 f /tmp/batch_0000.c.o\n4 5 6 15 f /tmp/module.c.o\n'
        with patch('recomp.build_report.subprocess.check_output',return_value=output):
            sizes=object_sizes([Path('/tmp/batch_0000.c.o'),Path('/tmp/module.c.o')])
            self.assertEqual(sizes[0]['text'],10)
            with self.assertRaises(ValueError):object_sizes([Path('/tmp/module.c.o')])
        report=batch_sizes(self.manifest(),sizes)
        self.assertEqual(report['function_count'],2)
        self.assertEqual(report['batch_totals'],{'text':10,'data':2,'bss':3})
        self.assertEqual(report['support_objects'][0]['object'],'module.c.o')
        with self.assertRaises(ValueError):batch_sizes(self.manifest(),sizes[1:])

    def test_build_identity_binds_version_options_and_flags(self):
        manifest=self.manifest()
        args=('clang test',['-O2'],'aarch64',{'manifest':'r2'},'builder')
        baseline=build_identity(manifest,*args)['sha256']
        self.assertNotEqual(baseline,build_identity(manifest|{'version':'test2'},*args)['sha256'])
        self.assertNotEqual(baseline,build_identity(manifest|{'options_hash':'other'},*args)['sha256'])
        self.assertNotEqual(baseline,build_identity(manifest,'clang test',['-O3'],*args[2:])['sha256'])
        self.assertNotEqual(build_identity(manifest,*args,dependencies={'hand.h':'before'})['sha256'],
                            build_identity(manifest,*args,dependencies={'hand.h':'after'})['sha256'])
