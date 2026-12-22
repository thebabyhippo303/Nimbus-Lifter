"""Driver for the existing Nimbus PowerPC source passes, with neutral inputs."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

from native import digest
from profile_io import array, number, unique


def load_points(p):
    explicit = p.options.pop('yield_points', None)
    if 'chain' in p.options:
        if explicit is not None:
            raise ValueError('supply chain or yield_points, not both')
        spec = json.loads(p.pop_file('chain').read_text(), object_pairs_hook=unique)
        if not isinstance(spec,dict) or 'yield' not in spec:
            raise ValueError('chain must provide the yield array')
        explicit = []
        for item in array(spec['yield'], 'chain.yield'):
            if not isinstance(item,str) or not re.fullmatch('[a-fA-F0-9]{8}',item):
                raise ValueError('expected a hexadecimal yield address')
            explicit.append(int(item,16))
    points = [number(i) for i in array([] if explicit is None else explicit, 'yield_points')]
    if len(points)>512 or any(x&3 for x in points) or len(set(points))!=len(points):
        raise ValueError('yield points must be at most 512 unique, aligned addresses')
    return sorted(points)


def gx_layout(path, regions):
    # Paths and runtime settings in a developer's dgx.json do not configure the kit.
    spec = json.loads(path.read_text(), object_pairs_hook=unique)
    def addr(s):
        if not isinstance(s,str) or not re.fullmatch('[a-fA-F0-9]{8}',s) or int(s,16)&3:
            raise ValueError('bad graphics descriptor address')
        return int(s,16)
    start, stop = map(addr,array(spec['gx_lib'],'gx_lib'))
    begin, store = map(addr,(spec['GXBegin'],spec['GXBegin_sth']))
    reg, offset = array(spec['gxdata'],'gxdata')
    # GXBegin_count_reg: the register GXBegin keeps the vertex count in when it stores the
    # command header (r30 in Sagas, r31 in Beyblade). GXBegin_external: this image (a REL)
    # opens its draws through the main executable's GXBegin, which it does not contain.
    count = spec.get('GXBegin_count_reg', 30)
    external = spec.get('GXBegin_external', False)
    if type(count) is not int or not 0<=count<32 or type(external) is not bool:
        raise ValueError('bad GXBegin_count_reg or GXBegin_external')
    # own_draws: a game without GXBegin. The core finds the draws it opens itself (nimbus_hand_gx.h).
    own = spec.get('own_draws', False)
    if type(own) is not bool or own and not external:
        raise ValueError('bad own_draws')
    # gx_scope_skip: GX library functions that must not open a Direct GX scope because the
    # game calls them while a draw is open to write its vertices (GXDrawCube's GXDrawCubeFace).
    skip = spec.get('gx_scope_skip', [])
    if type(skip) is not list:
        raise ValueError('bad gx_scope_skip')
    skip = [addr(s) for s in skip]
    for a in skip:
        if not start<=a<stop or not any(r.start==a for r in regions):
            raise ValueError('gx_scope_skip names no lifted GX library function')
    if (not start<=begin<store<stop or type(reg) is not int or not 0<=reg<32 or
            type(offset) is not int or not -32768<=offset<=32767 or
            (not external and not any(r.start==begin and store<r.end for r in regions))):
        raise ValueError('graphics hook does not describe a lifted function')
    # Only addresses and data registers are used. No symbol file is required.
    return dict(gx_lib=[f'{start:08X}',f'{stop:08X}'],GXBegin=f'{begin:08X}',
                GXBegin_sth=f'{store:08X}',gxdata=[reg,offset],
                GXBegin_count_reg=count,GXBegin_external=external,own_draws=own,
                gx_scope_skip=[f'{a:08X}' for a in skip])


def translate(p, tool, dst, args, cmd):
    sys.path.insert(0, str(tool))
    from recomp.frontend.ranges import read_ranges
    from recomp.backend.chain_output import write
    from recomp.backend import chain_print
    chain = tool/'chain'
    if not (chain/'PASS-SOURCES.json').exists():
        raise ValueError('use the staged nimbus-lift command for the portable source pipeline')
    points = load_points(p)
    mmio = p.pop_file('mmio_profile') if 'mmio_profile' in p.options else None
    gx = p.pop_file('gx_profile') if 'gx_profile' in p.options else None
    ps_fast = p.flag('ps_fast', True)
    p.checked()
    # progress on stderr for a front end: "progress pass I/TOTAL NAME" as each pass starts
    # (the emitter, stages a-d, the graphics passes, mk_c18h/i, stage_ee, psfast)
    total = 8 + (1 if mmio else 0) + (2 if gx else 0) + (1 if ps_fast else 0)
    started = [0]
    def progress(name):
        started[0] += 1
        print(f'progress pass {started[0]}/{total} {name}',file=sys.stderr,flush=True)
    with tempfile.TemporaryDirectory(prefix='.ppc-',dir=dst.parent) as tmp:
        work = Path(tmp)
        raw = work/'generated'
        cmd[cmd.index('--out')+1] = raw
        progress('emit')
        subprocess.run([sys.executable,'-B',*map(str,cmd),'--chain-form'],cwd=tool,check=True)
        regions = read_ranges((raw/'ranges.tsv').read_text())
        contained = lambda pc: any(r.start<=pc<r.end for r in regions)
        if any(not contained(pc) for pc in points):
            raise ValueError('yield point outside the generated ranges')
        cfg = {'game':'module', 'yield':[f'{pc:08X}' for pc in points],
               'core_repl':None,'calls_dir':str(work/'calls'),'sagas_checks':False,
               'runtime_dir':str(work/'support'),'matched_c':False}
        if gx:
            cfg.update(gx_layout(gx,regions))
        config = work/'inputs.json'
        config.write_text(json.dumps(cfg))
        env = dict(os.environ, NIMBUS_CHAIN_CONFIG=str(config), NIMBUS_DGX_CONFIG=str(config),
                   NIMBUS_JOBS=str(args.jobs))
        env.pop('PYTHONOPTIMIZE',None)
        env.pop('SAGAS_CORE_REPL',None)
        notes = []
        def run(name,*args):
            progress(name)
            argv=[sys.executable,'-B',str(chain/name),*map(str,args)]
            result = subprocess.run(argv, cwd=work, env=env, capture_output=True, text=True)
            log=(result.stdout+result.stderr).strip()
            if result.returncode:
                print(log[-3500:],file=sys.stderr)
                raise ValueError(f'{name} exited {result.returncode}')
            notes.append({'pass':name,'sha256':digest(chain/name),'report':log.replace(tmp,'<work>').replace(str(tool),'<compiler>')})
            print(name,log.splitlines()[-1][:180] if log else 'ok',file=sys.stderr,flush=True)

        a,b,c,d = [work/name for name in ('a','b','c','d')]
        run('stage_a.py', raw,a,config)
        run('stage_b.py', a,b,'--config',config)
        if mmio:
            sites = set()
            for line in mmio.read_text().splitlines():
                s = line.partition('#')[0].strip()
                if not s:
                    continue
                m = re.fullmatch(r'func_([0-9A-Fa-f]{8})\s+([1-9]\d*)',s)
                if not m or not contained(int(m[1],16)):
                    raise ValueError('invalid MMIO profile entry')
                sites.add(m[1].upper())
            if not sites:
                raise ValueError('empty MMIO profile')
            profile = work/'mmio.txt'
            profile.write_text(''.join(f'func_{s} 1\n' for s in sorted(sites)))
            run('cg/mmiofirst.py',b/'funcs',profile)
            if 'not found:' in notes[-1]['report']:
                raise ValueError('unresolved MMIO profile function')
        run('stage_c.py', b,c,config)
        run('stage_d.py', c,d)
        tree = d/'c18s'
        if gx:
            run('dgx/mk_c18d.py',tree,work/'gx')
            run('dgx/mk_c18e.py',work/'gx',work/'records')
            tree = work/'records'
            sites=(tree/'DGX_SITES.tsv').read_text().splitlines()
            if sum('\tgxbegin-lift\t' in s for s in sites)!=(0 if cfg['GXBegin_external'] else 1):
                raise ValueError('descriptor did not identify exactly one GXBegin header store')
        # The same dc-site runtime delta is present in independent ports.
        # Apply it only to the two support files, never to guest functions.
        f = tree/'funcs'
        for name in ('sagas_dc.h','sagas_dc_leaf.c'):
            path = f/name
            if path.stat().st_nlink > 1:
                data = path.read_bytes()
                path.unlink()
                path.write_bytes(data)
        patch = Path(chain_print.__file__).with_name('dc-site.patch')
        subprocess.run(['patch','-p1','--batch','--fuzz=0','--forward','-i',patch],
                       cwd=f, check=True)
        notes.append({'pass':'dc-site','sha256':digest(patch)})
        run('dgx/mk_c18h.py',tree,work/'h')
        run('dgx/mk_c18i.py',work/'h',work/'i')
        plan = work/'source-plan.json'
        plan.write_text(json.dumps({'tree_id':'standalone','tree':str(work/'i')}))
        run('stage_ee.py',work/'i',work/'final',plan,work/'result-plan.json')
        if ps_fast:
            # Paired-single statements on host locals (one FP check per region); the
            # functions it does not change pass through as they are.
            run('cg/psfast.py',work/'final'/'funcs',work/'ps','--portable')
            for f in sorted((work/'ps').glob('*.c')):
                shutil.copyfile(f,work/'final'/'funcs'/f.name)
            shutil.copyfile(chain/'cg'/'cg_ps.h',work/'final'/'funcs'/'cg_ps.h')
            notes.append({'pass':'cg_ps.h','sha256':digest(chain/'cg'/'cg_ps.h')})
        meta = write(raw,work/'final',dst,chain,p.id,points,bool(gx))
        if cfg.get('own_draws'):
            header = dst/'nimbus_hand_gx.h'
            header.write_text('#define NIMBUS_OWN_DRAWS 1  /* this game has no GXBegin */\n'+header.read_text())
        for name in ('GPBATCH_SITES.json','inline_report.json'):
            if (b/name).is_file():
                (dst/name).write_text((b/name).read_text().replace(tmp,'<work>'))
        for name in ('EE_SITES.tsv','C18H_SITES.tsv','DGX_SITES.tsv','C18E_SITES.tsv'):
            if (work/'final'/name).exists():
                shutil.copyfile(work/'final'/name,dst/name)
        (dst/'passes.json').write_text(json.dumps(notes,indent=2)+'\n')
        return dst,dict(functions=meta['function_count'], entry=meta['entry'],
                        options_hash=meta['options_hash'], pipeline='chain', yield_points=len(points),
                        passes_sha256=digest(dst/'passes.json'),
                        source_inventory_sha256=digest(chain/'PASS-SOURCES.json'))
