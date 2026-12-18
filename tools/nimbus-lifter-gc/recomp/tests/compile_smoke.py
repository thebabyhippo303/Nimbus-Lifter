# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Desktop-only strict compilation of every lowering, using the actual runtime headers."""
import argparse
from pathlib import Path
import subprocess
from recomp.frontend.decode import TABLE
from recomp.frontend.dol import Image,Section
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from recomp.ir.verify import verify
from recomp.ir.effects import runtime_table
from recomp.passes import CANDIDATE_NAMES, apply_candidate
from recomp.backend.cprint import emit
from recomp.backend.header import emit as emit_header


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--out',required=True);parser.add_argument('--compiler',default='clang-20')
    parser.add_argument('--include',required=True)
    parser.add_argument('--candidate-pass',choices=CANDIDATE_NAMES)
    args=parser.parse_args();out=Path(args.out)
    effects=runtime_table() if args.candidate_pass else None
    (out/'funcs').mkdir(parents=True,exist_ok=True)
    ranges=[];units=[]
    for spec in TABLE:
        for mode in (0,1,1024,1025):
            word=spec.bits | (mode & (1 if spec.record else 0)) | (mode & (1024 if spec.overflow else 0))
            start=0x80001000+8*len(ranges)
            r=FunctionRange(start,start+8);ranges.append(r)
            image=Image((Section(0,start,word.to_bytes(4,'big')+bytes.fromhex('4E800020'),True),),start)
            fn=build(image,r);verify(fn)
            if args.candidate_pass:fn=apply_candidate(args.candidate_pass,fn,effects)
            text,_=emit(fn,'compile-smoke')
            path=out/'funcs'/(r.symbol+'.c');path.write_text(text);units.append(path)
    (out/'generated.h').write_text(emit_header(ranges,ranges[0].start,'compile-smoke'))
    unity=out/'all.c';unity.write_text(''.join(f'#include "funcs/{p.name}"\n' for p in units))
    subprocess.run([args.compiler,'-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-fno-fast-math',
                    '-DNIMBUS_NO_FASTMEM','-DNIMBUS_NO_LEGACY_NAMES',
                    '-I'+args.include,'-c',str(unity),'-o',str(out/'all.o')],check=True)
    suffix=f' with candidate pass {args.candidate_pass}' if args.candidate_pass else ''
    print(f'{len(units)} instruction variants compiled with {args.compiler}{suffix}')


if __name__=='__main__':main()
