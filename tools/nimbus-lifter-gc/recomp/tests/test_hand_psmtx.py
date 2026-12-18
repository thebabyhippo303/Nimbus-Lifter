# Copyright (c) 2026 The Nimbus Project. All rights reserved.
from recomp.workspace import SOURCE_ROOT
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import unittest

from recomp.frontend.dol import Image, Section
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from recomp.ir.effects import runtime_table
from recomp.ir.verify import verify
from recomp.hand.gen.psmtx import HELPERS, generate, lower_pairs


DRIVER = r'''
#include <assert.h>
#include <stdio.h>
unsigned char sagas_gp_buf[NIMBUS_GP_CAP+8]; unsigned sagas_gp_n; int sagas_gp_direct;
unsigned char *sagas_vmem; char sagas_fm_dep;
static u32 random_state=0x91cd427bu;
static u32 random32(void) { random_state^=random_state<<13;random_state^=random_state>>17;random_state^=random_state<<5;return random_state; }
int main(void) {
    const u32 edges[]={0,0x80000000u,1,0x80000001u,0x00800000u,0x7f7fffffu,0x7f800000u,0xff800000u,0x7f800001u,0x7fc01234u};
    unsigned count=0;
    NimbusCPU guard;memset(&guard,0,sizeof(guard));guard.hid2=NIMBUS_PPC_HID2_PSE|NIMBUS_PPC_HID2_LSQE;
    assert(nimbus_hand_psmtx_mode(&guard));guard.gqr[0]=1;assert(!nimbus_hand_psmtx_mode(&guard));
    guard.gqr[0]=0;guard.hid2=0;assert(!nimbus_hand_psmtx_mode(&guard));
    for(unsigned mode=0;mode<2;mode++) {
      nimbus_ppc_set_fp_status_exact((int)mode);
      for(unsigned iteration=0;iteration<8192;iteration++) {
       for(unsigned operation=0;operation<6;operation++) {
        NimbusCPU initial;memset(&initial,0,sizeof(initial));initial.msr=NIMBUS_MSR_FP;initial.fpscr=iteration&7u;
        for(unsigned reg=0;reg<3;reg++) {
            u32 a=random32(),b=random32();
            if(iteration<1024) { a=edges[a%(sizeof(edges)/sizeof(edges[0]))];b=edges[b%(sizeof(edges)/sizeof(edges[0]))]; }
            initial.fpr[reg]=nimbus_f64_from_f32_bits(a);initial.ps1[reg]=nimbus_f64_from_f32_bits(b);
        }
        nimbus_ppc_fpscr_control_updated(&initial);feclearexcept(FE_ALL_EXCEPT);
        fenv_t before,expected_env,result_env;memset(&before,0,sizeof(before));fegetenv(&before);
        NimbusCPU expected=initial,actual=initial;
        switch(operation) {
        case 0:nimbus_ppc_ps_add_op(&expected,3,0,1);break;
        case 1:nimbus_ppc_ps_sub_op(&expected,3,0,1);break;
        case 2:nimbus_ppc_ps_mul_op(&expected,3,0,1);break;
        case 3:nimbus_ppc_ps_muls0(&expected,3,0,1);break;
        default:nimbus_ppc_ps_madd_op(&expected,3,0,1,2,operation==5,iteration&1u);break;
        }
        memset(&expected_env,0,sizeof(expected_env));fegetenv(&expected_env);fesetenv(&before);
        f64 x,y;u32 cls;
        switch(operation) {
        case 0:cls=nimbus_hand_ps_add(actual.fpr[0],actual.ps1[0],actual.fpr[1],actual.ps1[1],&x,&y);break;
        case 1:cls=nimbus_hand_ps_sub(actual.fpr[0],actual.ps1[0],actual.fpr[1],actual.ps1[1],&x,&y);break;
        case 2:cls=nimbus_hand_ps_mul(actual.fpr[0],actual.ps1[0],actual.fpr[1],actual.ps1[1],&x,&y);break;
        case 3:cls=nimbus_hand_ps_muls0(actual.fpr[0],actual.ps1[0],actual.fpr[1],&x,&y);break;
        default:cls=nimbus_hand_ps_madd(actual.fpscr,actual.fpr[0],actual.ps1[0],actual.fpr[1],actual.ps1[1],
                                       actual.fpr[2],actual.ps1[2],operation==5,iteration&1u,&x,&y);break;
        }
        actual.fpr[3]=x;actual.ps1[3]=y;actual.fpscr=nimbus_fp_set_fprf(actual.fpscr,cls);
        memset(&result_env,0,sizeof(result_env));fegetenv(&result_env);
        assert(!memcmp(&actual,&expected,sizeof(actual)));
        assert(!memcmp(&result_env,&expected_env,sizeof(result_env)));
        count++;
       }
      }
    }
    assert(count==98304);printf("paired values: PASS%u CPU/FEnv comparisons\n",count);return 0;
}
'''


class PSMTXGeneratorTests(unittest.TestCase):
    def test_float_psq_and_paired_value_lowering_verify(self):
        words=[0xe0030000,0xe0230008,(4<<26)|(2<<21)|(1<<11)|(21<<1),0xf0440000,0x4e800020]
        data=struct.pack('>'+'I'*len(words),*words)
        image=Image((Section(0,0x802d0320,data,True),),0x802d0320)
        function=build(image,FunctionRange(0x802d0320,0x802d0320+len(data)))
        lowered=lower_pairs(function,runtime_table());verify(lowered,runtime_table())
        source,_=generate(function,'psmtx-test')
        self.assertIn('nimbus_hand_ps_add',source)
        self.assertNotIn('nimbus_ppc_psq_load_inline(cpu',source)
        self.assertNotIn('nimbus_ppc_psq_store_inline(cpu',source)

    @unittest.skipUnless(shutil.which('clang-20'),'clang-20 required')
    def test_value_helpers_match_runtime_full_state_and_environment(self):
        root=Path(__file__).resolve().parents[1];runtime=SOURCE_ROOT/'runtime/nimbus-cpu-r2'
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/'check.c';path.write_text('#include "nimbus_hand.h"\n'+HELPERS+'\n'+DRIVER)
            exe=Path(tmp)/'check'
            result=subprocess.run(['clang-20','-O2','-std=c11','-Wall','-Wextra','-Werror','-ffp-contract=off',
                                   '-fno-fast-math','-frounding-math','-DNIMBUS_NO_FASTMEM=1','-DNIMBUS_NO_LEGACY_NAMES=1',
                                   '-I'+str(root/'hand'),'-I'+str(runtime/'include'),str(path),
                                   str(runtime/'src/nimbus_cpu.c'),'-lm','-o',str(exe)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            result=subprocess.run([str(exe)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            self.assertIn('PASS98304',result.stdout)
