# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""P6 budget policy as existing input data; never a post-lift IR mutation."""
from dataclasses import replace
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

from recomp.backend.cprint import emit
from recomp.config import Game, FunctionOptions, load
from recomp.frontend.dol import Image, Section
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from recomp.passes.dcpromote import dcpromote
from recomp.tests.test_dcpromote import HEADER
from recomp.tests.test_frontend import image_bytes

BUDGET = 4096
LOOP = (0x38a50001, 0x4bfffffc)  # addi r5,r5,1; b -4
RESUME = (0x4800000d, 0x38a50001, 0x48000100, 0x4e800020)  # bl +12; addi; external b; blr


def lifted(words, budget=BUDGET):
    start = 0x80001000
    image = Image((Section(0, start, struct.pack('>'+str(len(words))+'I', *words), True),), start)
    return build(image, FunctionRange(start, start+4*len(words)), budget)


class Budget4096Tests(unittest.TestCase):
    def test_policy_is_input_data_and_invalid_values_fail(self):
        for words in (LOOP, RESUME):
            fn = lifted(words)
            self.assertEqual(fn.budget, BUDGET)
            raw, mapping = emit(fn, 'budget4096')
            opt, _ = emit(dcpromote(fn), 'budget4096')
            self.assertIn('-4096', raw)
            self.assertIn('-4096', opt)
            self.assertNotIn('-256', raw)
            self.assertNotIn('-256', opt)
            self.assertEqual(dcpromote(fn).budget, BUDGET)
        for budget in (0, -1, -4096):
            with self.assertRaisesRegex(ValueError, 'budget must be positive'): lifted(LOOP, budget)
        self.assertEqual(FunctionOptions().budget, 256)
        self.assertEqual(load('GZEE70').options(None).budget, 256)
        self.assertIn('-256', emit(lifted(LOOP, 256), 'raw-default')[0])

    def test_cli_manifest_mutability_and_policy_identity(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root/'input.dol').write_bytes(image_bytes(LOOP+RESUME))
            (root/'input.map').write_text('80001000 8 loop\n80001008 10 resume\n')
            config = {'schema':1,'game':'GZEE70','defaults':{'budget':256},
                      'functions':{'func_80001000':{'budget':512,'mutable':True},
                                   'func_80001008':{'budget':1024,'mutable':False}}}
            (root/'game.yaml').write_text(json.dumps(config))
            game = Game(root/'game.yaml')
            self.assertEqual(game.options('func_80001000').as_dict(),
                             {'budget':512,'mutable':True,'passes':[],'hand':None})
            commands = []
            for name, flags in (('base', []), ('candidate', ['--budget','4096']),
                                ('candidate-dc', ['--budget','4096','--candidate-pass','dcpromote'])):
                command = [sys.executable,'-m','recomp','emit','--dol',str(root/'input.dol'),
                           '--map',str(root/'input.map'),'--game',str(root/'game.yaml'),
                           '--out',str(root/name),*flags]
                commands.append(command)
                result = subprocess.run(command,capture_output=True,text=True)
                self.assertEqual(result.returncode,0,result.stderr)
                manifest = json.loads((root/name/'manifest.json').read_text())
                policies = manifest['options']['functions']
                for symbol, budget, mutable in (('func_80001000',512,True),('func_80001008',1024,False)):
                    self.assertEqual(policies[symbol]['budget'],budget if name=='base' else BUDGET)
                    self.assertEqual(policies[symbol]['mutable'],mutable)
                    if name=='candidate-dc':
                        self.assertEqual(policies[symbol]['candidate_passes'],[] if mutable else ['dcpromote'])
                    text=(root/name/'funcs'/f'{symbol}.c').read_text()
                    self.assertIn('-'+str(budget if name=='base' else BUDGET), text)
                    self.assertNotIn('-256',text)
            manifests = [json.loads((root/name/'manifest.json').read_text()) for name in ('base','candidate','candidate-dc')]
            self.assertEqual(len({m['options_hash'] for m in manifests}),3)
            self.assertEqual(Game(root/'game.yaml').options('func_80001000').budget,512)
            for invalid in ('0','-1','not-an-int'):
                command=commands[1][:-2]+['--budget',invalid]
                result=subprocess.run(command,capture_output=True,text=True)
                self.assertNotEqual(result.returncode,0)
            for invalid in (0,-1,1.5,'4096'):
                config['defaults']['budget']=invalid
                (root/'bad.yaml').write_text(json.dumps(config))
                with self.assertRaises(ValueError):Game(root/'bad.yaml')
            if os.environ.get('BUDGET_TEST_ARTIFACTS'):
                out=Path(os.environ['BUDGET_TEST_ARTIFACTS'])/'cli'
                shutil.copytree(root,out)
                (out/'commands.json').write_text(json.dumps(commands,indent=2)+'\n')

    def test_compiled_every_entry_boundaries_and_resume(self):
        loop, resume = lifted(LOOP), lifted(RESUME)
        self.assertEqual([row.cost for row in loop.instructions],[2,0])
        self.assertEqual([row.cost for row in resume.instructions],[1,2,0,1])
        self.assertEqual(resume.return_points,(0x80001004,))
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);(root/'funcs').mkdir()
            (root/'generated.h').write_text(HEADER)
            sources=[]
            for name,fn in (('loop',loop),('resume',resume)):
                for mode,body in (('raw',fn),('dc',dcpromote(fn))):
                    self.assertEqual(body.budget,BUDGET)
                    source=root/'funcs'/f'{name}_{mode}.c'
                    source.write_text(emit(body,'budget4096',f'{name}_{mode}')[0]);sources.append(source)
            driver = r'''
#include "generated.h"
#include <assert.h>
#include <stdio.h>
void loop_raw(NimbusCPU*); void loop_dc(NimbusCPU*);
void resume_raw(NimbusCPU*); void resume_dc(NimbusCPU*);
/* Independent scalar control oracle. Both emitted arms also receive4096
   before lift. No256-vs4096 comparison is treated as equivalence. */
static const s64 oracle_budget=4096;
static void loop_oracle(NimbusCPU *c) {
    unsigned entry=(c->pc-0x80001000u)/4;
    if(entry==0) {c->downcount-=2;++c->gpr[5];}
    while(c->downcount>-oracle_budget) {c->downcount-=2;++c->gpr[5];}
    c->pc=0x80001000;
}
static void resume_oracle(NimbusCPU *c) {
    unsigned entry=(c->pc-0x80001000u)/4;
    if(entry==0) {c->downcount-=1;c->lr=0x80001004;entry=3;}
    if(entry==3) {
        c->downcount-=1;c->pc=c->lr&~3u;
        if(c->downcount<=-oracle_budget || c->pc!=0x80001004)return;
        entry=1;
    }
    if(entry==1) {c->downcount-=2;++c->gpr[5];}
    c->pc=0x80001108;
}
int main(void) {
    unsigned comparisons=0;
    for(unsigned kind=0;kind<2;++kind)
     for(unsigned entry=0;entry<(kind?4:2);++entry)
      for(s64 charged=-4097;charged<=-4095;++charged)
       for(unsigned internal=0;internal<2;++internal) {
        NimbusCPU before={0},expected,raw,opt;
        const unsigned loop_cost[]={2,0}, resume_cost[]={2,2,0,1};
        before.pc=0x80001000+4*entry;before.downcount=charged+(kind?resume_cost[entry]:loop_cost[entry]);
        before.lr=internal?0x80001004:0x80009998;
        before.gpr[5]=17;before.cr=0x12345678;before.xer=0x80000000;before.ctr=123;
        expected=raw=opt=before;
        if(kind) {resume_oracle(&expected);resume_raw(&raw);resume_dc(&opt);}
        else {loop_oracle(&expected);loop_raw(&raw);loop_dc(&opt);}
        if(memcmp(&expected,&raw,sizeof(raw)) || memcmp(&raw,&opt,sizeof(raw))) {
            fprintf(stderr,"kind%u entry%u charged%lld internal%u pc%08x/%08x/%08x dc%lld/%lld/%lld gpr%u/%u/%u\n",
                kind,entry,(long long)charged,internal,expected.pc,raw.pc,opt.pc,
                (long long)expected.downcount,(long long)raw.downcount,(long long)opt.downcount,
                expected.gpr[5],raw.gpr[5],opt.gpr[5]);return 1;
        }
        ++comparisons;
       }
    printf("{\"pass\":true,\"comparisons\":%u,\"oracle_budget\":4096,\"candidate_budget\":4096,\"charged_values\":[-4097,-4096,-4095],\"entries\":6}\n",comparisons);
    return 0;
}
'''
            (root/'driver.c').write_text(driver)
            command=['clang-20','-std=c11','-O2','-Wall','-Wextra','-Werror','-fsanitize=undefined',
                     '-fno-sanitize-recover=all','-I'+str(root),str(root/'driver.c'),*map(str,sources),'-o',str(root/'test')]
            result=subprocess.run(command,capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            result=subprocess.run([str(root/'test')],capture_output=True,text=True,timeout=10)
            self.assertEqual(result.returncode,0,result.stderr)
            report=json.loads(result.stdout)
            self.assertEqual(report['comparisons'],36)
            if os.environ.get('BUDGET_TEST_ARTIFACTS'):
                out=Path(os.environ['BUDGET_TEST_ARTIFACTS'])/'compiled';shutil.copytree(root,out)
                report.update(compile_command=command,run_command=[str(root/'test')],
                              binary_sha256=hashlib.sha256((root/'test').read_bytes()).hexdigest())
                (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':unittest.main()
