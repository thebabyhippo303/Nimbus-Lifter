# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Desktop orchestration for staged emission. Never reads old generated bodies."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys
from recomp.frontend.dol import load
from recomp.frontend.ranges import read_ranges
from recomp.frontend.decode import decode


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--dol',required=True);parser.add_argument('--ranges',required=True)
    parser.add_argument('--out',required=True);parser.add_argument('--selection',choices=('leaves','all'),default='leaves')
    args=parser.parse_args()
    image=load(Path(args.dol).read_bytes());ranges=read_ranges(Path(args.ranges).read_text())
    names=[]
    if args.selection=='leaves':
        for r in ranges:
            if r.kind!='map' or not 8 <= r.end-r.start <= 28:continue
            ins=[decode(w,r.start+4*i) for i,(w,) in enumerate(struct.iter_unpack('>I',image.read(r.start,r.end-r.start)))]
            if ins[-1].word!=0x4E800020:continue
            if any(x.fallback or x.embedded or x.spec.floating or x.spec.family not in
                   ('immediate','arithmetic','logical','logical_imm','compare','rotate','shift') for x in ins[:-1]):continue
            names.append(r.symbol)
            if len(names)==5:break
        if len(names)!=5:raise ValueError('could not find five integer leaves')
    command=[sys.executable,'-m','recomp','emit','--dol',args.dol,'--ranges',args.ranges,'--out',args.out]
    if names:command+=['--funcs',','.join(names)]
    subprocess.run(command,check=True)
    print(json.dumps({'selection':args.selection,'functions':names or len(ranges)}))


if __name__=='__main__':main()
