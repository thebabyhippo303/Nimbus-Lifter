# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from recomp.config import Game,load
from recomp.tests.test_frontend import image_bytes
from recomp.tests import test_rel


class PipelineTests(unittest.TestCase):
    def invoke(self,*args):
        return subprocess.run([sys.executable,'-m','recomp','emit',*map(str,args)],
                              capture_output=True,text=True)

    def test_game_configurations(self):
        for name in ('GZEE70','GZ3E70','GD7E70'):
            game=load(name)
            self.assertEqual(game.data['game'],name)
            self.assertEqual(game.options('func_80001000').budget,256)
            self.assertTrue(Path(game.input('dol')).is_absolute())
        with tempfile.TemporaryDirectory() as temporary:
            path=Path(temporary)/'game.yaml'
            path.write_text(json.dumps({'schema':1,'game':'GZEE70','defaults':{'passes':['imaginary']}}))
            with self.assertRaises(ValueError):Game(path)

    def test_deterministic_threads_and_partition_validation(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);image=root/'input.dol';mapping=root/'input.map'
            image.write_bytes(image_bytes((0x38600001,0x4E800020,0x38800002,0x4E800020)))
            mapping.write_text('80001000 8 one\n80001008 8 two\n')
            for count in (1,4):
                result=self.invoke('--dol',image,'--map',mapping,'--out',root/str(count),'--jobs',count)
                self.assertEqual(result.returncode,0,result.stderr)
            def files(path):return {str(p.relative_to(path)):p.read_bytes() for p in path.rglob('*') if p.is_file()}
            self.assertEqual(files(root/'1'),files(root/'4'))
            from recomp.tests.verify_layout import compare
            layout=compare(root/'1',root/'4',2,1)
            self.assertTrue(layout['pass'])
            self.assertEqual(layout['coverage']['instructions'],4)
            partition=root/'batches.json'
            partition.write_text(json.dumps({'batches':[{'file':'../bad.c','functions':['func_80001000','func_80001008']}]}))
            result=self.invoke('--dol',image,'--map',mapping,'--out',root/'bad','--batches',partition)
            self.assertNotEqual(result.returncode,0)
            self.assertFalse((root/'bad').exists())

    def test_rel_cli(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);image=root/'input.rel';mapping=root/'input.map'
            image.write_bytes(test_rel.RelTests().fixture(3));mapping.write_text('80500080 10 linked\n')
            result=self.invoke('--rel',image,'--rel-base','0x80500000','--map',mapping,'--out',root/'out')
            self.assertEqual(result.returncode,0,result.stderr)
            manifest=json.loads((root/'out/manifest.json').read_text())
            self.assertEqual(manifest['entry'],0x80500080)
            self.assertEqual(manifest['options']['image']['format'],'rel')
            self.assertEqual(manifest['function_count'],1)


if __name__=='__main__':unittest.main()
