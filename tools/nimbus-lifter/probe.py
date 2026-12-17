#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Run a trusted native output twice, from entry up to a CPU budget or device request."""
import argparse
import importlib.util
import json
import os
from pathlib import Path
import re
import resource
import struct
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
TOOLS = HERE.parent
sys.path.insert(0, str(HERE))
from native import digest


def ranges(target, image):
    """Read segments through the same parsers as the compilers."""
    if target == 'gc':
        sys.path.insert(0, str(TOOLS/'nimbus-lifter-gc'))
        from recomp.frontend.dol import load
        return [(x.address, x.data) for x in load(image.read_bytes()).sections]
    if target == 'psp':
        sys.path.insert(0, str(TOOLS/'nimbus-lifter-psp'))
        from elf_psp import PspElf, PT_LOAD
        data = image.read_bytes()
        return [(s.vaddr, data[s.offset:s.offset+s.filesz]) for s in PspElf(data).segments
                if s.type == PT_LOAD and s.filesz]
    if target == 'ps2':
        source = TOOLS/'nimbus-lifter-ps2/lift.py'
        spec = importlib.util.spec_from_file_location('nimbus_ee_lift', source)
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
        img = mod.Image(str(image))
        return [(addr, img.data[offset:offset+size]) for addr,offset,size,_ in img.segs]
    raise ValueError('no loader for target')


def host(target, root, cc, exe):
    suffix = {'gba':'agb', 'gc':'r2'}.get(target,target)
    cpu = root/'runtime'/('nimbus-cpu-'+suffix)
    src = cpu/'src'
    flags = ['-std=gnu11','-O1','-ffp-contract=off','-fno-fast-math','-fwrapv',
             '-fno-strict-aliasing','-Wno-psabi','-rdynamic','-I',str(cpu/'include'),'-I',str(src)]
    files = []
    if target == 'gba':
        dev = root/'runtime/nimbus-gbadev'
        flags += ['-DNIMBUS_PROBE_MODULE','-I',str(dev/'include')]
        files += [TOOLS/'nimbus-lifter-gba/native_boot_boundary.c',
                  dev/'src/nimbus_gba_memory.c', *sorted(src.glob('*.c'))]
    else:
        flags.append('-DPROBE_'+target.upper())
        files += [HERE/'probes/entry.c']
        if target == 'psp':
            files += [src/'nimbus_vfpu.c', src/'nimbus_psp_fpu.c']
        if target == 'ps2':
            files += [src/'nimbus_ps2_vu0.c', src/'nimbus_ps2_mmi.c']
    subprocess.run([cc,*flags,*map(str,files),'-ldl','-lm','-o',str(exe)],check=True)


def run(target,image,module,executable):
    data = b''
    if target != 'gba':
        data = b''.join(struct.pack('<II',v,len(buf))+buf for v,buf in ranges(target,image))
    cmd = [str(executable)]
    if target == 'gba':
        cmd.append(str(image))
    cmd += [str(module),digest(image)]
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    runs = []
    for _ in range(2):
        result = subprocess.run(cmd,input=data,capture_output=True,timeout=30)
        raw = result.stdout.decode()
        if result.returncode:
            raise ValueError(f"host stopped ({result.returncode}) {raw.strip()} {result.stderr.decode().strip()}")
        if target == 'gba':
            fields = dict(re.findall(r'\b(\w+)=([A-Za-z0-9]+)',raw))
            if not fields or int(fields['completed_instructions'])<1 or fields['exit'] not in ('0','1','4'):
                raise ValueError('no completed GBA instructions or unexpected boundary: '+raw)
            fields['boundary'] = {'0':'budget','1':'event','4':'unhandled-bus-access'}[fields['exit']]
        else:
            fields=json.loads(raw)
            if fields.get('dispatches',0)<1:
                raise ValueError("native dispatcher did not execute")
        runs.append(fields)
    if runs[0]!=runs[1]:
        raise ValueError("different results on repeated entry: "+str(runs))
    return dict(target=target, repeat=2, module_sha256=digest(module),
                image_sha256=digest(image), gameplay_verified=False, **runs[0])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out',type=Path,required=True,help='trusted directory created by nimbus-lift --compile')
    parser.add_argument('--input',type=Path,required=True)
    parser.add_argument('--cc',default=shutil.which('clang-20') or 'clang')
    parser.add_argument('--source-root',type=Path)
    args=parser.parse_args()
    root=(args.source_root or Path(os.getenv('NIMBUS_SOURCE_ROOT',TOOLS.parent))).resolve()
    if (TOOLS.parent/'SHA256SUMS').is_file() and root != TOOLS.parent:
        parser.error("a packaged probe must use its own runtime")
    dest=args.out.resolve()
    try:
        spec=json.loads((dest/'result.json').read_text())
        target=spec['target']
        if spec['status']!='compiled' or target not in ('gc','psp','ps2','gba'):
            raise ValueError("expected a compiled CPU module")
        if spec.get('processor') in ('vu0','vu1') or 'rel_base' in spec.get('options',[]):
            raise ValueError('the entry probe expects a main executable, not a vector image or REL')
        if spec.get('processor') == 'iop':
            raise ValueError("IOP modules use an IOP runtime. The PS2 entry host expects the EE module.")
        if 'kit_manifest_sha256' in spec and spec['kit_manifest_sha256'] != digest(TOOLS.parent/'SHA256SUMS'):
            raise ValueError("this probe belongs to a different kit")
        image=args.input.resolve()
        if digest(image)!=spec['inputs']['input']:
            raise ValueError("input differs from module record")
        module=(dest/spec['module']).resolve()
        if not module.is_relative_to(dest) or digest(module)!=spec['module_sha256']:
            raise ValueError("module differs from build record")
        if spec.get('extracted'):
            image = (dest/spec["extracted"]).resolve()
            if not image.is_relative_to(dest/'media') or digest(image)!=spec['image_sha256']:
                raise ValueError("extracted image differs from build record")
        if target=='psp' and spec.get("relocated_sha256"):
            image=dest/'media/relocated.elf'
            if image.is_symlink() or digest(image)!=spec['relocated_sha256']:
                raise ValueError("relocated executable differs from build record")
        with tempfile.TemporaryDirectory(prefix='nb-entry-') as folder:
            binary=Path(folder)/'probe'
            host(target,root,args.cc,binary)
            result=run(target,image,module,binary)
        print(json.dumps(result,sort_keys=True))
        return 0
    except (OSError,KeyError,ValueError,subprocess.SubprocessError) as exc:
        print(f"nimbus-probe: {exc}",file=sys.stderr)
        return 1


if __name__=='__main__':
    sys.exit(main())
