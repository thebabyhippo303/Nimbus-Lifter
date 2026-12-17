"""Standalone interfaces to Nimbus's existing EE, IRX and vector tools."""
import hashlib
import json
import importlib.util
import pickle
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

from profile_io import array, number
from native import digest


def _run(script,*args):
    subprocess.run([sys.executable,'-B',str(script),*map(str,args)],check=True)


def prepare(p,tool,dst):
    sys.path.insert(0,str(tool))
    modules={k:p.options.pop(k) for k in ('irx','vu0','vu1') if k in p.options}
    if modules and p.options.get('iop'):
        raise ValueError('IOP-only translation cannot also request EE companion modules')
    for key in ('overlay','overlays'):
        if key not in p.options:
            continue
        items = [p.options[key]] if key=='overlay' else array(p.options[key],key)
        for i,row in enumerate(items):
            if not isinstance(row,dict) or row.get('format')!='mwo3':
                continue
            import mwo3
            data=p.file(row['file'],f'mwo3[{i}]').read_bytes()
            h=mwo3.parse(data)
            if not h or not h['tsz'] or h['tsz']+h['dsz']+mwo3.HDR!=len(data):
                raise ValueError('bad MWo3 header or length')
            total,a,b,_=mwo3.base_test(data,h)
            possible=(h['load'], h['load']+mwo3.HDR)
            if total>=20 and a!=b:
                base=possible[int(b>a)]
            elif 'base' in row:
                base=number(row['base'])
            else:
                raise ValueError('ambiguous MWo3 address, supply base')
            end=base+h['tsz']
            if (base not in possible or number(row.get('base',base))!=base or
                    number(row.get('end',end))!=end or (base|end)&3 or end+h['dsz']>2**32):
                raise ValueError('MWo3 code extent disagrees with the supplied image')
            path=dst.parent/'media'/f'mwo-{i}.raw'
            path.write_bytes(data[mwo3.HDR:])
            row.pop('format')
            row.update(file=str(path),base=base,end=end)
    return modules


def _iop_code(mod,linked):
    """Bound IRX text to actual instructions, excluding library metadata.

    Use irxlink's checked text extent and export count. Import stubs *are*
    executable and remain in the lift. An unrecognized record is an error.
    """
    import irxlink
    row=next(x for x in linked['modules'] if x['file']==mod.file)
    lo,hi=[int(v,16) for v in row['text']]
    raw=mod.d[mod.text['off']:mod.text['off']+mod.text['size']]
    if hi-lo!=len(raw) or (lo|hi)&3:
        raise ValueError('IRX executable section bounds')
    pos,first=0,0
    while pos+20<=len(raw):
        magic=struct.unpack_from('<I',raw,pos)[0]
        if magic not in (irxlink.EXPORT_MAGIC,irxlink.IMPORT_MAGIC):
            pos+=4
            continue
        name=raw[pos+12:pos+20].split(b'\0')[0].decode('ascii')
        if not re.fullmatch(r'[\w. -]{1,8}',name,re.ASCII):
            raise ValueError('invalid IRX library name')
        end=pos+20
        if magic==irxlink.EXPORT_MAGIC:
            lib=linked['exports'].get(name)
            if not lib or lib['module']!=mod.file:
                raise ValueError('ambiguous IRX export table')
            end+=4*(len(lib['fns'])+1)
            if end>len(raw) or raw[end-4:end]!=bytes(4):
                raise ValueError('truncated IRX export table')
        if first<pos:
            yield lo+first,lo+pos
        first=pos=end
    if lo+first<hi:
        yield lo+first,hi


def _irx(p,tool,dst,spec,units,work):
    import irxsplit, irxlink
    if not isinstance(spec,dict) or set(spec)-{'modules','base'}:
        raise ValueError('irx requires modules and optionally base')
    base=number(spec.get('base',0x40000),0,0x1fffff)
    if base&255:
        raise ValueError('IRX base must be 256-byte aligned')
    modules=[]
    seen=set()
    top=base
    for i,row in enumerate(array(spec.get('modules'),'irx.modules')):
        if not isinstance(row,dict) or 'file' not in row or set(row)-{'file','name','indices','sha256'}:
            raise ValueError('IRX requires file or ISO member, with optional indices')
        f=p.file(row['file'],f'irx[{i}]')
        raw=f.read_bytes()
        if row.get('sha256',hashlib.sha256(raw).hexdigest())!=hashlib.sha256(raw).hexdigest():
            raise ValueError('incorrect IRX file digest')
        selected=[]
        if 'indices' in row:
            packed=irxsplit.scan(raw)
            for n in array(row['indices'],'indices'):
                item=packed[number(n,0,len(packed)-1)]
                start=item['off']
                selected.append((item['name'],raw[start:start+item['extent']]))
        else:
            selected.append((row.get('name',f.stem),raw))
        if not selected:
            raise ValueError('empty IRX selection')
        for name,image in selected:
            if (not isinstance(name,str) or not re.fullmatch('[a-zA-Z0-9_-]{1,63}',name)
                    or name.upper() in seen):
                raise ValueError('invalid or duplicate IRX name')
            seen.add(name.upper())
            path=work/(name+'.irx')
            path.write_bytes(image)
            if not irxsplit.elf_info(image):
                raise ValueError('invalid IRX extent')
            mod=irxlink.Module(str(path))
            top=(top+mod.size+255)&~255
            if top>0x200000:
                raise ValueError('IOP modules exceed physical RAM')
            modules.append(mod)
    if not modules:
        raise ValueError('empty IOP module set')
    path=dst/'iop'
    _run(tool/'irxlink.py','--out',path,'--base',f'{base:x}',*(m.path for m in modules))
    linked=json.loads((path/'IOP-LINK.json').read_text())
    cmd=['--standalone','--iop','--game-id',p.id,'--elf',path/'iop.elf',
         '--out',path/'lift','--seeds',path/'iop_seeds.tsv','--tus',units]
    for mod in modules:
        for lo,hi in _iop_code(mod,linked):
            cmd.extend(['--code',f'{lo:x}:{hi:x}'])
    if '--code' not in cmd:
        raise ValueError('no executable IOP code')
    _run(tool/'lift.py',*cmd)
    (path/'iop.elf').replace(dst.parent/'media/iop.elf')
    rep=json.loads((path/'lift/LIFT-REPORT.json').read_text())
    return dict(modules=len(modules),functions=rep['discovery']['functions'],bound=linked['bound'],
                imports=len(linked['hle_imports']),image_sha256=linked['image_sha256'])


def _data_uploads(p,tool,store,isolated):
    """Filter MPG candidates using ELF file-backed segments and explicit EE text.

    An EE COP2 instruction can have an MPG-looking high byte. An executable
    segment can also contain data, so only a caller's *code ranges* exclude
    headers within it. Keep the payload and all offsets exactly as read.
    """
    _run(tool/'elfmpg.py',p.input,store)
    module=importlib.util.spec_from_file_location('nimbus_ee_input',tool/'lift.py')
    backend=importlib.util.module_from_spec(module)
    module.loader.exec_module(backend)
    image=backend.Image(p.input)
    loaded=[]
    code=[]
    for addr,offset,size,_ in image.segs:
        loaded.append((offset,offset+size))
        for a,b in p.raw.get('code_ranges',[]):
            start,end=max(number(a),addr),min(number(b),addr+size)
            if start<end:
                code.append((offset+start-addr,offset+end-addr))
    # The only serialized input is this invocation's own elfmpg output
    # inside its newly created, private temporary directory.
    with store.open('rb') as stream:
        chains=pickle.load(stream)
    accepted=[]
    # Bare MPG words also occur in arbitrary bytes. The default scan needs
    # corroboration by another non-overlapping command or a caller-supplied
    # file offset. Never filter recognized instructions by opcode validity.
    rejected=[]
    confirmed=set()
    for chain in chains:
        first=chain[0][0]
        if len(chain)==1 and first not in isolated:
            rejected.append([first,'isolated pattern, confirm with mpg_offsets'])
            continue
        if any(a[3]+8*a[2] > b[0] for a,b in zip(chain,chain[1:])):
            rejected.append([first,'overlapping transfers'])
            continue
        for start,_,n,body,_ in chain:
            if (not any(lo<=start<body+8*n<=hi for lo,hi in loaded)
                    or any(start<hi and lo<body+8*n for lo,hi in code)):
                rejected.append([first,'outside loadable data or inside declared EE text'])
                break
        else:
            accepted.append(chain)
            confirmed.update(item[0] for item in chain)
    if isolated-confirmed:
        raise ValueError('MPG offset is not a complete loadable upload at '+hex(min(isolated-confirmed)))
    with store.open('wb') as stream:
        pickle.dump(accepted,stream)
    return dict(candidates=len(chains),data_chains=len(accepted),
                unconfirmed=rejected)


def _vectors(p,tool,dst,unit,spec,work):
    if not isinstance(spec,dict) or set(spec)-{'image','entries','images','extra_starts','mpg_offsets',
                                               'elf_uploads','own_entries','carry','efu_zero'}:
        raise ValueError('unknown vector generator option')
    for key in ('elf_uploads','own_entries','carry','efu_zero'):
        if key in spec and type(spec[key]) is not bool:
            raise ValueError(f'{unit}.{key} must be boolean')
    if spec.get('elf_uploads') and unit!='vu1':
        raise ValueError('ELF MPG discovery requires VU1')
    cap=512 if unit=='vu0' else 2048
    raw=work/unit
    raw.mkdir()
    images=array(spec.get('images',[]),'images')
    if 'image' in spec:
        if images:
            raise ValueError('choose image or images')
        images=[dict(file=spec['image'],entries=spec.get('entries',[0]))]
    elif 'entries' in spec:
        raise ValueError('entries require an image')
    programs=set()
    for i,row in enumerate(images):
        if not isinstance(row,dict) or set(row)-{'file','entries'}:
            raise ValueError('each vector image needs file and optional entries')
        src=p.file(row.get('file'),f'{unit}[{i}]')
        if src.stat().st_size!=8*cap:
            raise ValueError(f'{unit} needs {8*cap} bytes of micro memory')
        image=src.read_bytes()
        key=hashlib.sha256(image).hexdigest()
        (raw/(key+'.imem')).write_bytes(image)
        entries=array(row.get('entries',[0]),'entries')
        if not entries:
            raise ValueError('vector image needs an entry')
        programs.update((key,number(pc,0,cap-1)) for pc in entries)
    (raw/'programs.txt').write_text(''.join(f'{k} {pc:03x}\n' for k,pc in sorted(programs)))
    extras={number(pc,0,cap-1) for pc in array(spec.get('extra_starts',[]),'extra_starts')}
    if extras:
        (raw/'extra_starts.txt').write_text(''.join(f'{pc:03x}\n' for pc in sorted(extras)))
    static=0
    scan={}
    if spec.get('elf_uploads'):
        # The extractor's private intermediate never accepts a user-supplied pickle.
        store=raw/'elf-chains.pkl'
        offsets={number(v) for v in array(spec.get('mpg_offsets',[]),'mpg_offsets')}
        scan=_data_uploads(p,tool,store,offsets)
        _run(tool/'mkstatic_entries.py',store,raw)
        static=len((raw/'static_programs.txt').read_text().splitlines())
    elif 'mpg_offsets' in spec:
        raise ValueError('mpg_offsets requires elf_uploads')
    if not (programs or static):
        raise ValueError(f'no complete {unit} program inputs')
    cmd=['--dump',raw,'--out',dst]
    if unit=='vu0':
        cmd.append('--vu0')
    for flag in ('own_entries','carry','efu_zero'):
        if spec.get(flag):
            cmd.append('--'+flag.replace('_','-'))
    _run(tool/'vu1native.py',*cmd)
    sources=sorted(dst.glob(unit+'n_*.c'))
    for source in sources:
        for line in source.read_text().splitlines():
            if 'ps2_trap(' in line and ('not compiled' in line or 'in a VU0 program' in line):
                raise ValueError(f'unsupported {unit} instruction in {source.name}: '+line.strip()[:155])
    if not sources:
        raise ValueError(f'{unit} emitted no native code')
    return dict(**scan,explicit_entries=len(programs),elf_entries=static,translation_units=len(sources),
                table_sha256=digest(dst/(unit+'_native.c')))


def emit(p,tool,dst,units,modules):
    if not modules:
        return {}
    results={}
    with tempfile.TemporaryDirectory(dir=dst.parent,prefix='.ps2-') as work:
        for k,spec in modules.items():
            if k=='irx':
                results[k]=_irx(p,tool,dst,spec,units,Path(work))
            else:
                results[k]=_vectors(p,tool,dst,k,spec,Path(work))
    return results
