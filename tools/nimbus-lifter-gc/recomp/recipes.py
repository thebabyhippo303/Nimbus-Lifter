# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""K8 recipe parity using external legacy tools as test-only oracles.

This command never emits a Nimbus product manifest. Its outputs contain legacy
code and are restricted to an external validation directory on the desktop.
Comparison reports contain paths and hashes, never source excerpts.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import uuid
from .config import load


def sha(data):return hashlib.sha256(data).hexdigest()


def inventory(root):
    return {str(p.relative_to(root)):sha(p.read_bytes()) for p in sorted(root.rglob('*')) if p.is_file()}


def compare(actual,expected):
    got,want=inventory(actual),inventory(expected)
    missing=sorted(want.keys()-got.keys());extra=sorted(got.keys()-want.keys())
    differing=sorted(k for k in got.keys()&want.keys() if got[k]!=want[k])
    return {'pass':not(missing or extra or differing),'files':len(want),'missing':missing,'extra':extra,
            'different':differing,'expected_tree_sha256':sha(json.dumps(want,sort_keys=True).encode()),
            'actual_tree_sha256':sha(json.dumps(got,sort_keys=True).encode())}


def announce(step,result):
    brief=dict(result)
    for key in ('missing','extra','different'):
        brief[key+'_count']=len(brief[key]);brief[key]=brief[key][:8]
    print(json.dumps({'step':step,**brief}),flush=True)


def main(argv=None):
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game',default='GZEE70');parser.add_argument('--out',required=True)
    args=parser.parse_args(argv);game=load(args.game);recipe=game.data['legacy_recipe']
    tool_root = Path(__file__).resolve().parents[2]
    def path(key):return Path(recipe[key].replace('{home}',str(Path.home())).replace('{tools}',str(tool_root))).resolve()
    out=Path(args.out).resolve();project=Path(__file__).resolve().parent
    if out.is_relative_to(project):raise ValueError('legacy oracle trees cannot be placed in the module')
    if out.exists():raise ValueError('recipe output already exists')
    experiment=path('experiment');overlay=path('overlay_directory')
    reference=experiment/recipe['reference'];integrated=experiment/recipe['integration']
    name='nimbus-parity-'+uuid.uuid4().hex
    transient=experiment/('tree-'+name);generated_overlay=overlay/('overlay-bridge-'+name+'.yaml')
    if not reference.is_dir() or not integrated.is_dir():raise ValueError('reference trees are not staged')
    out.mkdir(parents=True);report={'schema':1,'test_only_legacy':True,'qualified_product':False,'recipe':recipe,'steps':[]}
    command=[sys.executable,str(path('integration_tool')),name,'--base',recipe['base']]
    for native in recipe['native']:command+=['--native',native]
    command+=recipe.get('integration_flags',[])
    try:
        with (out/'integration.log').open('w') as stream:
            subprocess.run(command,stdout=stream,stderr=subprocess.STDOUT,check=True)
        intermediate=out/recipe['integration'];shutil.move(transient,intermediate)
        # The old tool encodes its output path and derived cache key. Restore the
        # canonical recipe identity, so equality below is literal byte equality.
        old_manifest=json.loads((intermediate/'MANIFEST.json').read_text())
        canonical_key=sha((str(integrated/'unity')+old_manifest['fast_header']).encode())[:12]
        substitutions=[(str(transient),str(integrated)),
                       (str(generated_overlay),str(overlay/('overlay-bridge-'+recipe['integration'][5:]+'.yaml'))),
                       ('tree-'+name,recipe['integration']),(old_manifest['key'],canonical_key)]
        for file in sorted(intermediate.rglob('*')):
            if not file.is_file():continue
            data=file.read_bytes()
            for before,after in substitutions:data=data.replace(before.encode(),after.encode())
            file.write_bytes(data)
        manifest_path=intermediate/'MANIFEST.json';manifest=json.loads(manifest_path.read_text())
        for key in recipe.get('omit_null_metadata',[]):
            if manifest.get(key) is None:manifest.pop(key,None)
        manifest_path.write_text(json.dumps(manifest,indent=1)+'\n')
        first=compare(intermediate,integrated);report['steps'].append({'name':'integration',**first})
        announce('integration',first)
        if not first['pass']:raise ValueError('integration recipe differs; see report.json')
        final=out/recipe['reference']
        command=[sys.executable,str(path('rename_tool')),str(intermediate),str(final)]
        for name,file in recipe['rename_replacements'].items():
            command+=['--replace',name+'='+str(Path(file.replace('{home}',str(Path.home()))).resolve())]
        with (out/'rename.log').open('w') as stream:
            subprocess.run(command,stdout=stream,stderr=subprocess.STDOUT,check=True)
        # prelude_rename repoints only unity includes; metadata intentionally
        # retains the integrated tree's original identity, like the reference.
        for file in sorted((final/'unity').glob('*.c')):
            data=file.read_bytes().replace(str(integrated/'funcs').encode(),str(reference/'funcs').encode())
            data=data.replace(('/'+recipe['integration']+'/funcs/').encode(),
                              ('/'+recipe['reference']+'/funcs/').encode())
            data=data.replace(str((final/'funcs').resolve()).encode(),str(reference/'funcs').encode())
            file.write_bytes(data)
        second=compare(final,reference);report['steps'].append({'name':'prelude_names',**second})
        announce('prelude_names',second)
        report['pass']=first['pass'] and second['pass']
    finally:
        if generated_overlay.exists():generated_overlay.unlink()
        # Only this invocation's UUID directory can be removed here.
        if transient.exists():shutil.rmtree(transient)
        (out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    raise SystemExit(0 if report.get('pass') else 1)


if __name__=='__main__':main()
