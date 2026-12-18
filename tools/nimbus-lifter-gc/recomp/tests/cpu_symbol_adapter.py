# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Derive a test-only R2 CPU object with names expected by the old difftest shim."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys


DEFAULT_RUNTIME_METADATA=(Path.home()/
                          'agentlab/luna-01-disk/workspace/dbzsagas/experiments/core-opt-20261021/'
                          'cgwp/callproto/difftest/runtime/dt_rt.c')
ROLE='NIMBUS_TEST_ONLY_R2_CPU_SYMBOL_ADAPTER'
_W0_NAME=re.compile(rb'(?m)^[ \t]*W0\(\w+,\s*(\w+)\s*,')
_SYMBOL=re.compile(r'ppc_[A-Za-z0-9_]+\Z')


def sha256(path):
    digest=hashlib.sha256()
    with Path(path).open('rb') as stream:
        for block in iter(lambda:stream.read(1024*1024),b''):digest.update(block)
    return digest.hexdigest()


def _reject_symlink(path, *, strict=True):
    requested=Path(path).expanduser()
    if '..' in requested.parts:raise ValueError(f'parent traversal is not accepted: {requested}')
    absolute=Path(os.path.abspath(requested))
    cursor=Path(absolute.anchor)
    for part in absolute.parts[1:]:
        cursor=cursor/part
        if cursor.is_symlink():raise ValueError(f'symlink input/output is not accepted: {cursor}')
    return requested.resolve(strict=strict)


def wrapper_names(metadata_bytes):
    """Read wrapper identifiers only; do not parse or copy implementation text."""
    matches=_W0_NAME.findall(metadata_bytes)
    if not matches:raise ValueError('runtime metadata contains no W0 wrapper names')
    names=[]
    for raw in matches:
        try:name=raw.decode('ascii')
        except UnicodeDecodeError as error:raise ValueError('wrapper name is not ASCII') from error
        if not _SYMBOL.fullmatch(name):raise ValueError(f'wrapper metadata has a non-ppc name: {name!r}')
        names.append(name)
    slow=[f'ppc_mem_{direction}{width}_slow'
          for direction in ('read','write') for width in (8,16,32,64)]
    names.extend(slow)
    if len(names)!=len(set(names)):raise ValueError('runtime wrapper metadata contains duplicate names')
    return tuple(sorted(names))


def symbol_map(metadata_bytes):
    return [{'from':'nimbus_'+name,'to':name} for name in wrapper_names(metadata_bytes)]


def _resolve_tool(name):
    found=shutil.which(name)
    if not found:raise FileNotFoundError(f'required binary tool is not on PATH: {name}')
    path=Path(found)
    if path.is_symlink():path=path.resolve(strict=True)
    if not path.is_file() or not os.access(path,os.X_OK):
        raise ValueError(f'tool is not an executable file: {path}')
    return path


def _tool_identity(path):
    result=subprocess.run([str(path),'--version'],check=False,capture_output=True,text=True)
    if result.returncode:raise RuntimeError(f'{path.name} --version failed: {result.stderr[-1000:]}')
    version=(result.stdout or result.stderr).splitlines()
    if not version:raise ValueError(f'{path.name} did not report a version')
    return {'path':str(path.resolve(strict=True)),'sha256':sha256(path),'version':version[0]}


def _defined_symbols(nm_path,object_path):
    result=subprocess.run([str(nm_path),'-g','--defined-only',str(object_path)],
                          check=False,capture_output=True,text=True)
    if result.returncode:raise RuntimeError(f'nm failed for {object_path}: {result.stderr[-2000:]}')
    symbols=set()
    for line in result.stdout.splitlines():
        fields=line.split()
        if fields:symbols.add(fields[-1])
    return symbols


def _manifest_map_rows(rows):
    return ''.join(f"{row['from']} {row['to']}\n" for row in rows).encode('ascii')


def _write_json_atomic(path,value):
    path=Path(path);temporary=path.with_name(path.name+f'.tmp-{os.getpid()}')
    temporary.write_text(json.dumps(value,sort_keys=True,indent=2)+'\n',encoding='utf-8')
    os.replace(temporary,path)


def adapt(object_path,runtime_metadata_path,out_dir):
    """Create an isolated derived object; never rewrite or move the source object."""
    original=_reject_symlink(object_path)
    if not original.is_file():raise ValueError('CPU object input must be a regular file')
    metadata=_reject_symlink(runtime_metadata_path)
    expected_metadata=Path(DEFAULT_RUNTIME_METADATA).resolve(strict=True)
    if metadata!=expected_metadata:
        raise ValueError('runtime metadata must be the owned difftest dt_rt.c')
    if not metadata.is_file():raise ValueError('runtime metadata is not a regular file')
    original_sha=sha256(original)
    metadata_bytes=metadata.read_bytes()
    metadata_sha=hashlib.sha256(metadata_bytes).hexdigest()
    rows=symbol_map(metadata_bytes)

    requested=Path(out_dir).expanduser().absolute()
    if '..' in Path(out_dir).parts:raise ValueError('parent traversal is not accepted in output directory')
    if requested.exists() or requested.is_symlink():
        raise FileExistsError(f'adapter output directory must be new: {requested}')
    if requested.parent!=requested.parent.resolve(strict=True):
        raise ValueError('adapter output parent must not traverse a symlink')
    parent=requested.parent.resolve(strict=True)
    output=parent/requested.name
    objcopy=_resolve_tool('objcopy');nm=_resolve_tool('nm')
    objcopy_identity=_tool_identity(objcopy);nm_identity=_tool_identity(nm)
    defined=_defined_symbols(nm,original)
    absent=[row['from'] for row in rows if row['from'] not in defined]
    collision=[row['to'] for row in rows if row['to'] in defined]
    if absent:raise ValueError('R2 CPU object omits wrapper symbols: '+', '.join(absent[:12]))
    if collision:raise ValueError('R2 CPU object already defines legacy wrapper names: '+', '.join(collision[:12]))

    output.mkdir(mode=0o700)
    map_path=output/'redefine-symbols.txt';derived=output/'cpu-r2-difftest.o'
    receipt_path=output/'receipt.json'
    try:
        map_bytes=_manifest_map_rows(rows);map_path.write_bytes(map_bytes)
        result=subprocess.run([str(objcopy),'--redefine-syms='+str(map_path),str(original),str(derived)],
                              check=False,capture_output=True,text=True)
        if result.returncode:raise RuntimeError(f'objcopy failed: {result.stderr[-2000:]}')
        adapted_symbols=_defined_symbols(nm,derived)
        missing=[row['to'] for row in rows if row['to'] not in adapted_symbols]
        leaked=[row['from'] for row in rows if row['from'] in adapted_symbols]
        if missing:raise ValueError('derived object omits adapted wrapper symbols: '+', '.join(missing[:12]))
        if leaked:raise ValueError('derived object retains canonical wrapper symbols: '+', '.join(leaked[:12]))
        if sha256(original)!=original_sha:raise ValueError('source CPU object changed during adaptation')
        if metadata.read_bytes()!=metadata_bytes:raise ValueError('runtime wrapper metadata changed during adaptation')
        if (sha256(objcopy)!=objcopy_identity['sha256'] or
                sha256(nm)!=nm_identity['sha256']):
            raise ValueError('objcopy or nm binary changed during adaptation')
        receipt={
            'schema':1,'role':ROLE,'pass':True,'qualified':False,'test_only':True,
            'source_object':{'path':str(original),'sha256':original_sha},
            'runtime_metadata':{'path':str(metadata),'sha256':metadata_sha,
                                'names_only':True,'wrapper_count':len(rows)},
            'symbol_map':rows,
            'symbol_map_file':{'path':str(map_path),'sha256':hashlib.sha256(map_bytes).hexdigest()},
            'derived_object':{'path':str(derived.resolve(strict=True)),'sha256':sha256(derived)},
            'tools':{'objcopy':objcopy_identity,'nm':nm_identity},
        }
        receipt['receipt_path']=str(receipt_path.resolve(strict=False))
        _write_json_atomic(receipt_path,receipt)
        receipt['receipt_path']=str(receipt_path.resolve(strict=True))
        return receipt
    except BaseException:
        shutil.rmtree(output,ignore_errors=True)
        raise


def main(argv=None):
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--object',required=True);parser.add_argument('--runtime-metadata',
                        default=str(DEFAULT_RUNTIME_METADATA));parser.add_argument('--out-dir',required=True)
    args=parser.parse_args(argv)
    try:
        receipt=adapt(args.object,args.runtime_metadata,args.out_dir)
    except (OSError,ValueError,RuntimeError) as error:
        parser.exit(1,f'cpu_symbol_adapter: {error}\n')
    print(json.dumps({'derived_object':receipt['derived_object'],
                      'receipt':receipt['receipt_path'],'wrapper_count':receipt['runtime_metadata']['wrapper_count']},
                     sort_keys=True))


if __name__=='__main__':main()
