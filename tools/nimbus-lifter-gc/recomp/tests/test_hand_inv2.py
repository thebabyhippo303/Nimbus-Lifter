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
from recomp.hand.gen.gen_inv2 import HELPERS, generate, value_fma


DRIVER = r'''
#include <assert.h>
#include <stdio.h>
unsigned char sagas_gp_buf[NIMBUS_GP_CAP + 8];
unsigned sagas_gp_n;
int sagas_gp_direct, sagas_fp_fast = 1;
unsigned char *sagas_vmem;
char sagas_fm_dep;
static u32 state = 0x814ad7e5u;
static u32 random32(void) { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; }
int main(void) {
    const u32 edges[] = {0,0x80000000u,0x3f800000u,0xbf800000u,0x00800000u,0x80800000u,
        0x7f7fffffu,0xff7fffffu,1,0x80000001u,0x7f800000u,0xff800000u,0x7f800001u,0x7fc00001u};
    unsigned accepted = 0, declined = 0;
    NimbusCPU guard; memset(&guard,0,sizeof(guard)); guard.fpscr=4; fesetround(FE_TONEAREST);
    assert(nimbus_hand_inv2_mode(&guard));
    sagas_fp_fast=0; assert(!nimbus_hand_inv2_mode(&guard)); sagas_fp_fast=1;
    guard.fpscr=5; assert(!nimbus_hand_inv2_mode(&guard)); guard.fpscr=4;
    fesetround(FE_UPWARD); assert(!nimbus_hand_inv2_mode(&guard)); fesetround(FE_TONEAREST);
    nimbus_ppc_set_fp_status_exact(0);
    for (unsigned iteration = 0; iteration < 131072; ++iteration) {
        u32 words[3];
        for (unsigned lane = 0; lane < 3; ++lane) {
            u32 r = random32();
            words[lane] = iteration < 4096 ? edges[r % (sizeof(edges)/sizeof(edges[0]))] :
                (r & 0x807fffffu) | ((112u + ((r >> 23) % 31u)) << 23);
        }
        if (iteration == 0) { words[0]=words[1]=0x3f800000u; words[2]=0x33800000u; } /* exact single midpoint */
        if (iteration == 1) { words[0]=0x00800000u; words[1]=0x3f7fffffu; words[2]=0; } /* NI lower boundary */
        f64 a=nimbus_f64_from_f32_bits(words[0]), c=nimbus_f64_from_f32_bits(words[1]), b=nimbus_f64_from_f32_bits(words[2]);
        bool sub=(iteration&1u)!=0, neg=(iteration&2u)!=0;
        NimbusCPU initial, reference, actual; memset(&initial,0,sizeof(initial)); initial.fpscr=4; initial.msr=NIMBUS_MSR_FP;
        nimbus_ppc_fpscr_control_updated(&initial); feclearexcept(FE_ALL_EXCEPT);
        fenv_t before, expected_env, actual_env; memset(&before,0,sizeof(before)); fegetenv(&before);
        reference=actual=initial;
        f64 expected=nimbus_f64_from_bits(0x7ff8deaddeadbeefull), result=expected;
        bool expected_ok=nimbus_ppc_fma_ool(&reference,a,c,b,true,sub,neg,&expected);
        memset(&expected_env,0,sizeof(expected_env)); fegetenv(&expected_env); fesetenv(&before);
        bool fast=nimbus_hand_inv2_fma(a,c,b,sub,neg,&result), actual_ok=fast;
        if (fast) ++accepted;
        else {
            ++declined;
            assert(nimbus_f64_bits(result)==0x7ff8deaddeadbeefull);
            assert(!memcmp(&actual,&initial,sizeof(actual)));
            actual_ok=nimbus_ppc_fma_ool(&actual,a,c,b,true,sub,neg,&result);
        }
        memset(&actual_env,0,sizeof(actual_env)); fegetenv(&actual_env);
        assert(actual_ok==expected_ok);
        if(actual_ok) assert(nimbus_f64_bits(result)==nimbus_f64_bits(expected));
        assert(!memcmp(&actual,&reference,sizeof(actual)));
        assert(!memcmp(&actual_env,&expected_env,sizeof(actual_env)));
    }
    assert(accepted>1000 && declined>1000);
    printf("inv2 FMA reference: PASS131072 accepted=%u declined=%u\n",accepted,declined);
    return 0;
}
'''


class Inv2GeneratorTests(unittest.TestCase):
    def test_value_lowering_preserves_typed_ir_and_retains_slow_call(self):
        word=(59<<26)|(3<<21)|(1<<16)|(4<<11)|(2<<6)|(29<<1)
        data=struct.pack('>II',word,0x4e800020)
        image=Image((Section(0,0x801AB608,data,True),),0x801AB608)
        function=build(image,FunctionRange(0x801AB608,0x801AB610))
        result=value_fma(function,runtime_table());verify(result,runtime_table())
        self.assertEqual(len(result.temp_types),1)
        source,_=generate(function,'inv2-test')
        self.assertIn('nimbus_hand_inv2_mode',source)
        self.assertIn('nimbus_hand_inv2_fma',source)
        self.assertIn('nimbus_ppc_fma(cpu',source)

    @unittest.skipUnless(shutil.which('clang-20'), 'clang-20 required')
    def test_value_fma_and_rejection_pipeline_match_real_runtime(self):
        root=Path(__file__).resolve().parents[1];runtime=SOURCE_ROOT/'runtime/nimbus-cpu-r2'
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/'check.c';path.write_text('#include "nimbus_hand.h"\n'+HELPERS+'\n'+DRIVER)
            exe=Path(tmp)/'check'
            command=['clang-20','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-fno-fast-math',
                     '-frounding-math','-DNIMBUS_NO_FASTMEM=1','-DNIMBUS_NO_LEGACY_NAMES=1',
                     '-I'+str(root/'hand'),'-I'+str(runtime/'include'),str(path),str(runtime/'src/nimbus_cpu.c'),'-lm','-o',str(exe)]
            result=subprocess.run(command,capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            result=subprocess.run([str(exe)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            self.assertIn('PASS131072',result.stdout)
