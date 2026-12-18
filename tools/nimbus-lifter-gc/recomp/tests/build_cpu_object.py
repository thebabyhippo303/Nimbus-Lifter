# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Build a provenance-bound object from the owned Nimbus CPU runtime only."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import shlex
import subprocess
import sys


_IDENTITY_PATH=Path(__file__).resolve().parents[1]/'runtime_identity.py'
_IDENTITY_SPEC=importlib.util.spec_from_file_location('nimbus_runtime_identity',_IDENTITY_PATH)
_IDENTITY=importlib.util.module_from_spec(_IDENTITY_SPEC)
_IDENTITY_SPEC.loader.exec_module(_IDENTITY)
DEFAULT_RUNTIME=_IDENTITY.R2_RUNTIME
ROLE='NIMBUS_OWNED_RUNTIME_CPU_OBJECT_BUILD'
BASE_FLAGS=['-std=c11','-O2','-g1','-fPIC','-Wall','-Wextra','-Werror',
            '-ffp-contract=off','-fno-fast-math','-fno-strict-aliasing',
            '-ffunction-sections','-fdata-sections','-DSAGAS_NO_FASTMEM']


def sha_bytes(data):return hashlib.sha256(data).hexdigest()


def sha_file(path):return sha_bytes(Path(path).read_bytes())


def parse_depfile(text):
    """Parse the one-target GCC/Clang depfile emitted with -MMD."""
    flattened=text.replace('\\\r\n',' ').replace('\\\n',' ')
    separator=flattened.find(':')
    if separator<0:raise ValueError('compiler depfile has no target separator')
    dependencies=shlex.split(flattened[separator+1:])
    if not dependencies:raise ValueError('compiler depfile has no dependencies')
    return dependencies


def _inside(path,root):
    try:path.relative_to(root)
    except ValueError:return False
    return True


def compile_flags(runtime,kind):
    runtime=Path(runtime)
    if kind=='nimbus-cpu-r2':
        return [*BASE_FLAGS,'-DNIMBUS_NO_FASTMEM','-iquote',str(runtime/'include'),
                '-iquote',str(runtime/'src')]
    if kind=='nimbus-cpu':return [*BASE_FLAGS,'-I'+str(runtime/'include')]
    raise ValueError('unsupported owned CPU runtime kind')


def validate_receipt(object_path,receipt_path,*,verify_inputs=True):
    """Validate object, depfile, and owned runtime input hashes before gate use."""
    object_path=Path(object_path).expanduser().resolve(strict=True)
    receipt_path=Path(receipt_path).expanduser().resolve(strict=True)
    receipt=json.loads(receipt_path.read_text(encoding='utf-8'))
    if not isinstance(receipt,dict) or receipt.get('schema')!=1 or receipt.get('role')!=ROLE or receipt.get('pass') is not True:
        raise ValueError('CPU object receipt is not a passing owned-runtime build receipt')
    runtime,kind=_IDENTITY.runtime_kind(receipt.get('runtime_root',''))
    runtime_before=receipt.get('runtime_identity')
    if kind=='nimbus-cpu-r2':
        current_identity=_IDENTITY.runtime_snapshot(runtime)
        if runtime_before!=current_identity:
            raise ValueError('published r2 runtime identity differs from the CPU object receipt')
    elif runtime_before is not None and runtime_before!=_IDENTITY.runtime_snapshot(runtime):
        raise ValueError('legacy runtime identity differs from the CPU object receipt')
    if _inside(object_path,runtime) or _inside(receipt_path,runtime):
        raise ValueError('CPU object and receipt must remain outside the owned runtime source tree')
    object_row=receipt.get('object')
    if (not isinstance(object_row,dict) or object_row.get('path')!=str(object_path) or
            object_row.get('sha256')!=sha_file(object_path)):
        raise ValueError('CPU object path or hash differs from its receipt')
    source=runtime/'src/nimbus_cpu.c'
    primary_header=(runtime/'include/nimbus_cpu.h' if kind=='nimbus-cpu-r2'
                    else runtime/'include/cpu/cpu.h')
    estimates=runtime/'src/nimbus_estimates.inc'
    expected={'source':source,'cpu_header':primary_header,'estimates':estimates}
    dependencies=receipt.get('dependencies')
    if not isinstance(dependencies,list):raise ValueError('CPU object dependency list is missing')
    records={}
    for row in dependencies:
        if not isinstance(row,dict) or not isinstance(row.get('path'),str):
            raise ValueError('CPU object dependency record is malformed')
        path=Path(row['path']).resolve(strict=verify_inputs)
        if not _inside(path,runtime) or path in records:
            raise ValueError('CPU object depends on a duplicate or non-owned input')
        digest=row.get('sha256')
        if not isinstance(digest,str) or len(digest)!=64:
            raise ValueError('CPU object dependency hash is malformed')
        if verify_inputs and sha_file(path)!=digest:
            raise ValueError('owned runtime dependency changed after object build: '+str(path))
        records[path]=digest
    if set(expected.values())-records.keys():
        raise ValueError('CPU object depfile omits an owned source, CPU header, or estimates table')
    for key,path in expected.items():
        if receipt.get(key)!={'path':str(path),'sha256':records[path]}:
            raise ValueError('CPU object '+key+' record differs from its depfile dependency')
    if kind=='nimbus-cpu-r2' and receipt.get('runtime_interfaces')!=runtime_before.get('interfaces'):
        raise ValueError('CPU object primary/shim interface hashes differ from the published r2 tree')
    depfile=receipt.get('depfile')
    if not isinstance(depfile,dict) or not isinstance(depfile.get('path'),str):
        raise ValueError('CPU object depfile receipt is missing')
    dep_path=Path(depfile['path']).resolve(strict=verify_inputs)
    if not _inside(dep_path,Path(object_row['path']).parent.resolve()):
        raise ValueError('CPU object depfile must be beside the object')
    if verify_inputs:
        dep_bytes=dep_path.read_bytes()
        if depfile.get('sha256')!=sha_bytes(dep_bytes):raise ValueError('CPU object depfile hash mismatch')
        actual={Path(path).resolve(strict=True) for path in parse_depfile(dep_bytes.decode('utf-8'))}
        if actual!=records.keys():raise ValueError('CPU object depfile contents differ from its receipt')
    flags=receipt.get('compile_flags')
    if not isinstance(flags,list) or not all(isinstance(flag,str) for flag in flags):
        raise ValueError('CPU object compile flags are missing')
    expected_flags=compile_flags(runtime,kind)
    if flags!=expected_flags:raise ValueError('CPU object compile flags differ from the strict E1 runtime recipe')
    compiler=receipt.get('compiler');command=receipt.get('command')
    if (not isinstance(compiler,dict) or not all(isinstance(compiler.get(key),str) and compiler[key]
                                                  for key in ('path','version','target')) or
            not isinstance(command,list) or not all(isinstance(arg,str) for arg in command) or
            not command or command[0]!=compiler['path'] or command[1:1+len(flags)]!=flags):
        raise ValueError('CPU object compiler identity or command is incomplete')
    expected_command=[compiler['path'],*flags,'-MMD','-MF',str(dep_path),'-MT',str(object_path),
                      '-c',str(expected['source']),'-o',str(object_path)]
    if command!=expected_command:
        raise ValueError('CPU object command differs from its compile receipt')
    return receipt


def build(runtime_root,out,receipt_path,compiler='clang-20'):
    runtime,kind=_IDENTITY.runtime_kind(runtime_root)
    runtime_before=_IDENTITY.runtime_snapshot(runtime)
    source=runtime/'src/nimbus_cpu.c';include=runtime/'include'
    primary_header=(runtime/'include/nimbus_cpu.h' if kind=='nimbus-cpu-r2'
                    else runtime/'include/cpu/cpu.h')
    required=(source,primary_header,runtime/'src/nimbus_estimates.inc')
    if not all(path.is_file() for path in required):raise ValueError('owned Nimbus CPU source/header/estimates inputs are incomplete')
    out=Path(out).expanduser().resolve()
    receipt_path=Path(receipt_path).expanduser().resolve()
    if _inside(out,runtime) or _inside(receipt_path,runtime):
        raise ValueError('CPU object and receipt outputs must stay outside the owned runtime source tree')
    if out==receipt_path:raise ValueError('CPU object and receipt paths must differ')
    depfile=out.with_suffix(out.suffix+'.d')
    flags=compile_flags(runtime,kind)
    command=[compiler,*flags,'-MMD','-MF',str(depfile),'-MT',str(out),'-c',str(source),'-o',str(out)]
    out.parent.mkdir(parents=True,exist_ok=True);receipt_path.parent.mkdir(parents=True,exist_ok=True)
    input_paths=[source,runtime/'src/nimbus_estimates.inc',
                 *(path for path in include.rglob('*') if path.is_file())]
    input_snapshot={path.resolve():sha_file(path) for path in input_paths}
    subprocess.run(command,check=True)
    dep_bytes=depfile.read_bytes()
    dependency_paths={Path(path).expanduser().resolve(strict=True) for path in parse_depfile(dep_bytes.decode('utf-8'))}
    if source.resolve() not in dependency_paths:
        raise ValueError('compiler depfile omits nimbus_cpu.c')
    for path in dependency_paths:
        if not _inside(path,runtime):raise ValueError('compiler depfile contains a non-owned dependency: '+str(path))
        if path not in input_snapshot:raise ValueError('compiler depfile contains an untracked owned dependency: '+str(path))
        if sha_file(path)!=input_snapshot[path]:raise ValueError('owned runtime source changed during CPU object build: '+str(path))
    if not set(required)<=dependency_paths:raise ValueError('compiler depfile omits CPU header or estimate table')
    runtime_after=_IDENTITY.runtime_snapshot(runtime)
    if runtime_after!=runtime_before:
        raise ValueError('owned CPU runtime changed during object build')
    dependencies=[{'path':str(path),'sha256':sha_file(path)} for path in sorted(dependency_paths)]
    by_path={row['path']:row['sha256'] for row in dependencies}
    receipt={
        'schema':1,'role':ROLE,'pass':True,'runtime_root':str(runtime),'runtime_kind':kind,
        'runtime_identity':runtime_before if kind=='nimbus-cpu-r2' else None,
        'object':{'path':str(out),'sha256':sha_file(out)},
        'source':{'path':str(source),'sha256':by_path[str(source)]},
        'cpu_header':{'path':str(required[1]),'sha256':by_path[str(required[1])]},
        'estimates':{'path':str(required[2]),'sha256':by_path[str(required[2])]},
        'dependencies':dependencies,
        'depfile':{'path':str(depfile),'sha256':sha_bytes(dep_bytes)},
        'compiler':{'path':compiler,'version':subprocess.check_output([compiler,'--version'],text=True).splitlines()[0],
                    'target':subprocess.check_output([compiler,'-dumpmachine'],text=True).strip()},
        'compile_flags':flags,'command':command,
    }
    if kind=='nimbus-cpu-r2':receipt['runtime_interfaces']=runtime_before['interfaces']
    receipt_path.write_text(json.dumps(receipt,sort_keys=True,indent=2)+'\n',encoding='utf-8')
    validate_receipt(out,receipt_path)
    print(json.dumps({'object':str(out),'object_sha256':receipt['object']['sha256'],
                      'receipt':str(receipt_path),'dependency_count':len(dependencies)}),flush=True)
    return receipt


def main(argv=None):
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--runtime-root',default=str(DEFAULT_RUNTIME))
    parser.add_argument('--out',required=True);parser.add_argument('--receipt',required=True)
    parser.add_argument('--compiler',default='clang-20')
    args=parser.parse_args(argv)
    try:build(args.runtime_root,args.out,args.receipt,args.compiler)
    except (OSError,ValueError,subprocess.CalledProcessError) as error:
        parser.exit(1,f'build_cpu_object: {error}\n')


if __name__=='__main__':main()
