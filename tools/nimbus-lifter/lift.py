#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Generate portable C from a GC, GBA, PSP or PS2 binary and optional data-only profile."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
import re
from types import SimpleNamespace
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from native import compile_module, prepare_sources, digest
from media import unpack
from profile_io import Profile, TARGETS, number, array, words
import relocatable

TOOLS = HERE.parent


def save(path, obj):
    part = path.with_name(path.name + ".tmp")
    part.write_text(json.dumps(obj, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    os.replace(part, path)


def run(*argv, cwd=None):
    subprocess.run(list(map(str, argv)), cwd=cwd, check=True)


def python(*args, cwd=None):
    run(sys.executable, '-B', *args, cwd=cwd)


def bind_resources(profile, argv, pairs):
    for key, switch in pairs.items():
        if key in profile.options:
            argv.extend([switch, profile.pop_file(key)])


def seeds_and_ranges(p, cmd, alignment):
    for path in p.pop_files("seeds"):
        cmd.extend(["--seeds", path])
    for pair in array(p.options.pop("code_ranges", []), "code_ranges"):
        lo, hi = words(pair, 2, "code_ranges")
        if lo >= hi or (lo | hi) % alignment:
            raise ValueError("bad executable range")
        cmd.extend(["--code", f"{lo:x}:{hi:x}"])


def psp(p, tool, dst, args):
    o = p.options
    image = p.input
    with image.open('rb') as f:
        prefix = f.read(20)
    if len(prefix) != 20 or prefix[:6] != b'\x7fELF\x01\x01' or prefix[18:20] != b'\x08\x00':
        raise ValueError("PSP requires a plain little-endian MIPS ELF or relocatable PRX")
    if prefix[16:18] == b'\xa0\xff':
        base = number(o.pop("prx_base", 0x08804000))
        if base & 3:
            raise ValueError("unaligned PRX load address")
        image = dst.parent/'media'/'relocated.elf'
        python(tool/'prx_reloc.py', p.input, image, '--base', hex(base),
               '--report', dst/'relocation.json')
    from psp_inputs import prepare
    derived = prepare(p,tool,image,dst)
    backend = {"id": p.id}
    for name in ("fpu_policy", "overlay_region", "overlay_format", "overlay_members",
                 "pack_extent", "overlay_bank_bytes"):
        if name in o:
            backend[name] = o.pop(name)
    descriptor = dst / "allegrex.json"
    save(descriptor, backend)
    cmd = [tool/'lift.py', '--main', image, '--profile', descriptor, '--out', dst,
           '--tus', args.units, '--stream-emit']
    bind_resources(p, cmd, {"imports": "--imports-tsv", "overlays": "--overlays-tsv",
                             "iso": "--iso", "archive": "--overlay-archive"})
    if "archive" in p.raw and backend.get("overlay_format") != "mwo3":
        raise ValueError("archive requires MWo3 overlays")
    if "iso" in p.raw and ("overlays" not in p.raw or backend.get("overlay_format") == "mwo3"):
        raise ValueError("iso requires packed overlays")
    for path in p.pop_files("seeds"):
        cmd.extend(["--seeds", path])
    for name, switch in (('reg_cache','--no-reg-cache'),('vfpu_inline','--no-vfpu-inline')):
        if not p.flag(name, True):
            cmd.append(switch)
    p.checked()
    python(*cmd)
    report = json.loads((dst/'lift-report.json').read_text())
    if report['trap_candidates'] or json.loads((dst/'unsupported.json').read_text()):
        raise ValueError("PSP translation has unsupported sites")
    audit = [m['unproven'] for m in report['discovery'].values()]
    unresolved={k:sum(row[k] for row in audit) for k in
                ('jumptables_unbounded','uncovered_nonzero_words','indirect_jumps_runtime_dispatch')}
    return dst/'split', dict(report['counts'], modules=len(report['discovery']),derived_overlays=derived,
                              discovery=unresolved,
                              lifted_sha256=digest(dst/'lifted.c'))


def ps2(p, tool, dst, args):
    o = p.options
    from ps2_inputs import prepare, emit
    if args.processor in ('vu0','vu1'):
        select = args.processor
        vector = o.pop(select,{})
        if not isinstance(vector,dict) or set(vector)-{'entries','extra_starts','own_entries','carry','efu_zero'}:
            raise ValueError('raw vector processor input requires only entry and generator options')
        p.checked()
        return dst,emit(p,tool,dst,args.units,{select:dict(vector,image=str(p.input))})
    with p.input.open('rb') as f:
        head = f.read(52)
    if args.processor=='iop' and head[:4]==b'\x7fELF' and head[16:18]==b'\x80\xff':
        o.pop('iop',None)
        p.checked()
        sys.path.insert(0,str(tool))
        modules=emit(p,tool,dst,args.units,{'irx':{'modules':[{'file':str(p.input),'name':'MODULE'}]}})
        return dst/'iop/lift',modules
    if len(head) != 52 or head[:6] != b'\x7fELF\x01\x01' or head[18:20] != b'\x08\x00':
        raise ValueError("PS2 requires a little-endian 32-bit MIPS ELF")
    cmd = [tool/'lift.py', '--standalone', '--game-id', p.id, '--elf', p.input,
           '--out', dst, '--tus', args.units]
    seeds_and_ranges(p, cmd, 4)
    extra = prepare(p,tool,dst)
    bind_resources(p, cmd, {'functions':'--funcs'})
    for key in ('io_kseg1', 'icache_hook', 'iop'):
        if p.flag(key):
            cmd.append('--' + key.replace('_','-'))
    for pair in array(o.pop('spin_skip', []), 'spin_skip'):
        a, b = words(pair, 2, 'spin_skip')
        cmd.extend(['--spin-skip', f'{a:x}:{b:x}'])
    if 'overlay' in o and 'overlays' in o:
        raise ValueError("choose a single overlay or an overlay set")
    sets = 'overlays' in o
    overlays = array(o.pop('overlays'), 'overlays') if sets else ([o.pop('overlay')] if 'overlay' in o else [])
    for i, overlay in enumerate(overlays):
        if not isinstance(overlay, dict) or set(overlay) not in (
                {"file","base","end"}, {"file","base","end","extra_code"}):
            raise ValueError("each overlay needs file, base, end and optional extra_code")
        file = p.file(overlay["file"], f'overlay[{i}]')
        lo, hi = number(overlay['base']), number(overlay['end'])
        size=file.stat().st_size
        if (lo|hi)&3 or lo>=hi or hi>lo+size or lo+size>2**32:
            raise ValueError('overlay code lies outside its image')
        if ':' in str(file):
            raise ValueError("overlay paths must not contain colons")
        spec = f'{file}:{lo:x}:{hi:x}'
        extra = []
        for pair in array(overlay.get("extra_code", []), "extra_code"):
            start, end = words(pair, 2, 'extra_code')
            if not sets or not hi <= start < end <= lo+size or (start | end) & 3:
                raise ValueError("extra code needs an aligned overlay set range")
            extra.append(f'{start:x}-{end:x}')
        if extra:
            spec += ':' + ','.join(extra)
        cmd.extend(['--overlay-set' if sets else '--overlay', spec])
    p.checked()
    python(*cmd)
    report = json.loads((dst/'LIFT-REPORT.json').read_text())
    modules = emit(p,tool,dst,args.units,extra)
    return dst, {**modules, "discovery_problems":report.get('problem_count',0),
                 "functions": report["discovery"]["functions"],"instructions": report["emit"]["instructions"],
                 "dispatch_entries":report["dispatch_entries"],"overlay_count":len(overlays)}


def powerpc(p, tool, dst, args):
    o = p.options
    if 'ranges' in o and 'map' in o:
        raise ValueError("choose ranges or map")
    cmd = ['-m','recomp','emit','--neutral','--out',dst,'--jobs',args.jobs,
           '--batch', number(o.pop('batch',36),1,2048)]
    if 'rel_base' in o:
        cmd += ['--rel',p.input,'--rel-base',hex(number(o.pop('rel_base')))]
        if 'rel_bss' in o:  # where OSLink places the module's BSS (default: right after its image)
            cmd += ['--rel-bss',hex(number(o.pop('rel_bss')))]
        for i,row in enumerate(array(o.pop('rel_imports',[]),'rel_imports')):
            if not isinstance(row,dict) or set(row)!={'file','base'}:
                raise ValueError('each REL import requires file and base')
            peer=p.file(row['file'],f'rel_import[{i}]')
            cmd.extend(['--rel-import',str(peer)+'@'+hex(number(row['base']))])
    else:
        cmd += ['--dol',p.input]
    bind_resources(p, cmd, {"map":"--map","ranges":"--ranges","signatures":"--signatures"})
    # Exact guest words where the console itself stops (a reachable zero word the linker left for a stripped
    # callee): "ADDR:WORD" in hex. The lift checks each word and emits a trap there; everything else stays strict.
    for s in array(o.pop('known_stops',[]),'known_stops'):
        if not isinstance(s,str) or not re.fullmatch(r'[0-9A-Fa-f]{8}:[0-9A-Fa-f]{8}',s):
            raise ValueError('each known stop is "ADDR:WORD" in hex')
        cmd.extend(['--known-stop',s])
    if 'threshold' in o:
        cmd.extend(['--discovery-threshold',number(o.pop('threshold'),1,100)])
    if 'budget' in o:
        cmd.extend(['--budget',number(o.pop('budget'),1,2**31-1)])
    if args.pipeline == 'chain' and 'passes' in o:
        raise ValueError('choose the original C chain or an explicit list of typed IR passes')
    if args.pipeline != 'plain' and 'passes' not in o:
        from powerpc_chain import translate
        return translate(p,tool,dst,args,cmd)
    for name in array(o.pop('passes', []), 'passes'):
        if not isinstance(name,str) or name.startswith('-'):
            raise ValueError("invalid pass name")
        cmd.extend(['--candidate-pass',name])
    p.checked()
    python(*cmd, cwd=tool)
    report = json.loads((dst/'manifest.json').read_text())
    return dst, {"functions":report["function_count"],"entry":report["entry"],
                 "options_hash":report["options_hash"]}


def gc_image(p, spec, i, out, tool, args, root):
    """One more GameCube image (a REL) for the same native module.

    spec: {"member": path on the main disc, or "file": a path; "profile": its own
    gc profile (rel_base, rel_bss, gx_profile, ...); "prefix": e.g. "rel5_"}. The
    image is lifted on its own and its objects are linked into the main module
    with every symbol it defines renamed to prefix + name, so images that load
    at the same address (menu.rel and battle.rel) live side by side and a host
    finds each by its prefix (rel5_nimbus_get_module). With "relocatable": true
    the profile gives no address, and the module runs wherever the game links it
    (relocatable.py)."""
    if (not isinstance(spec, dict) or set(spec) - {'member', 'file', 'profile', 'prefix', 'relocatable', 'found_in'}
            or ('member' in spec) == ('file' in spec) or 'profile' not in spec or 'prefix' not in spec):
        raise ValueError('each image needs profile, prefix and one of member or file')
    movable = spec.get('relocatable', False)
    if type(movable) is not bool:
        raise ValueError('relocatable is true or false')
    prefix = spec['prefix']
    if not isinstance(prefix, str) or not re.fullmatch(r'[a-z][a-z0-9]{0,15}_', prefix):
        raise ValueError('an image prefix is lower case letters and digits ending in _, e.g. rel5_')
    folder = out / 'images' / prefix[:-1]
    folder.mkdir(parents=True, exist_ok=False)   # one folder per prefix: prefixes are unique
    media = folder / 'media'
    media.mkdir()
    if 'member' in spec:
        if not isinstance(spec['member'], str) or p.media == p.input:
            raise ValueError('an image member needs a disc as the main input')
        sys.path.insert(0, str(TOOLS / 'nimbus-lifter-gc'))
        from gxtex.disc import Disc
        with Disc(p.media) as disc:
            if spec['member'].lower() not in disc.by_path:
                raise ValueError(f"{spec['member']} is not on the disc")
            path = media / Path(spec['member']).name
            path.write_bytes(disc.read(spec['member']))
    else:
        path = p.file(spec['file'], f'images[{i}].file')
    sub = Profile(SimpleNamespace(profile=p.file(spec['profile'], f'images[{i}].profile'), input=path, target='gc'))
    if 'images' in sub.options:
        raise ValueError('an image cannot hold images')
    if movable:
        if {'rel_base', 'rel_bss', 'rel_imports'} & set(sub.options):
            raise ValueError('a relocatable image has no address in its profile, and none of other modules')
        sub.options.update(rel_base=relocatable.CODE, rel_bss=relocatable.BSS)
    with path.open('rb') as f:
        header = f.read(0x40)
    if 'rel_base' not in sub.options or len(header) != 0x40:
        raise ValueError(f'{path.name}: an image needs rel_base, or relocatable')
    base = number(sub.options['rel_base'])
    module_id, bss_size = struct.unpack_from('>I', header)[0], struct.unpack_from('>I', header, 0x20)[0]
    bss = number(sub.options['rel_bss']) if 'rel_bss' in sub.options else None
    src = folder / 'source'
    src.mkdir()
    units, metrics = powerpc(sub, tool, src, args)
    sub.verify_inputs()
    if movable:
        metrics['movable_addresses'] = relocatable.apply(src, base, path.stat().st_size, relocatable.BSS, bss_size)
    plan = prepare_sources('gc', sub.id, units, root / 'runtime', src)
    # what a host needs to know to run it: ID:ADDRESS:BSS:PREFIX, or ID:any:ADDRESS:PREFIX
    place = f'{module_id}:any:{base:#010x}:{prefix}' if movable else f'{module_id}:{base:#010x}:{bss or 0:#010x}:{prefix}'
    return dict(prefix=prefix, id=sub.id, plan=plan, source=src, metrics=metrics, module_id=module_id, place=place,
                member=spec.get('member') or spec.get('found_in'), input_sha256=sub.sha, inputs=sub.files)


def all_modules(p, out):
    """"modules": "all": every REL module on the disc becomes a relocatable image."""
    from modules import find, write_images
    if p.media == p.input:
        raise ValueError('modules: all needs a disc as the main input')
    found, problems = find(p.media)
    if problems:
        raise ValueError('modules: ' + '; '.join(problems[:3]))
    folder = out / 'modules'
    folder.mkdir()
    return write_images(found, folder, p.file(p.options['gx_profile'], 'modules.gx_profile') if 'gx_profile' in p.options else None)


def gba(p, tool, dst, args):
    from cartridge import translate
    return translate(p, tool, dst, python, args.gba_python)


def main(argv=None):
    a = argparse.ArgumentParser(description=__doc__)
    a.add_argument('--target',choices=TARGETS)
    a.add_argument('--input', type=Path, help='disc image, DOL, REL, ROM, single-ROM ZIP, ELF, PRX, IRX or VU micro image')
    a.add_argument('--profile', type=Path, help='Schema 1 JSON. Relative paths use its directory.')
    a.add_argument('--out', type=Path, required=True, help='New output directory outside the source tree')
    a.add_argument('--processor', choices=['ee','iop','vu0','vu1'],
                   help='PS2 input processor. Defaults to EE. VU inputs are raw micro memory images.')
    a.add_argument('--pipeline', choices=['plain','chain'],
                   help='GameCube C source passes, default chain. Use plain for untransformed C.')
    a.add_argument('--compile', action='store_true', help='Also build a Linux native CPU module')
    a.add_argument('--jobs', type=int, default=2)
    a.add_argument('--units', type=int, default=96, help='Requested MIPS translation unit count')
    a.add_argument('--opt', choices=['O0','O1','O2','O3'], default='O0')
    a.add_argument('--cc', default=shutil.which('clang-20') or 'clang')
    a.add_argument('--gba-python', default=os.environ.get('NIMBUS_GBA_PYTHON',sys.executable),
                   help='Python with Capstone 5 for discovery')
    a.add_argument('--source-root', type=Path, help='Root containing the pinned runtime/ tree')
    args = a.parse_args(argv)
    started = time.monotonic()
    out = args.out.resolve()
    if not 1 <= args.jobs <= 128 or not 1 <= args.units <= 4096:
        a.error('jobs must be 1..128 and units 1..4096')
    if out.is_relative_to(TOOLS.parent) or out.is_relative_to((Path.home()/'nimbus').resolve()):
        a.error('keep generated code outside the product and tool roots')
    root = (args.source_root or Path(os.getenv('NIMBUS_SOURCE_ROOT', TOOLS.parent))).resolve()
    if (TOOLS.parent/'SHA256SUMS').is_file() and root != TOOLS.parent:
        a.error("a packaged compiler must use its own runtime")
    os.environ.update(NIMBUS_SOURCE_ROOT=str(root), NIMBUS_TOOL_ROOT=str(TOOLS.parent),
                      NIMBUS_LIFT_KIT='1', PYTHONHASHSEED='0', PYTHONDONTWRITEBYTECODE='1')
    os.environ.pop("PYTHONPATH", None)
    base = {'schema':1, 'scope':'native CPU translation', 'gameplay_verified':False}
    created = False
    try:
        p = Profile(args)
        if args.processor and p.target!='ps2':
            raise ValueError('--processor requires target ps2')
        if args.pipeline and p.target != 'gc':
            raise ValueError('--pipeline is a PowerPC option')
        tool = TOOLS / ('nimbus-lifter-' + p.target)
        out.mkdir(parents=True, exist_ok=False)
        created = True
        base.update(target=p.target, id=p.id, inputs=p.files, options=sorted(p.raw))
        kit_manifest = TOOLS.parent/'SHA256SUMS'
        if kit_manifest.is_file():
            base['kit_manifest_sha256'] = digest(kit_manifest)
        if p.target == 'ps2':
            choice = p.options.pop('processor',None)
            if choice is not None and (choice not in ('ee','iop','vu0','vu1') or
                                       args.processor and choice!=args.processor):
                raise ValueError('invalid or conflicting PS2 processor')
            args.processor=args.processor or choice or ('iop' if p.raw.get('iop') is True else 'ee')
            if 'iop' in p.options and p.options['iop'] is not (args.processor=='iop'):
                raise ValueError('inconsistent IOP option')
            if args.processor=='iop':
                p.options['iop']=True
            base['processor']=args.processor
        save(out/'result.json', dict(base,status='running'))
        media = out / 'media'
        media.mkdir()
        p.input = unpack(p, media)
        src = out / 'source'
        src.mkdir()
        image_hash = p.sha if p.input == p.media else digest(p.input)
        if p.options.pop('image_sha256',image_hash) != image_hash:
            raise ValueError('executable SHA-256 differs from profile')
        if p.input != p.media:
            base['extracted'] = str(p.input.relative_to(out))
        base['image_sha256'] = image_hash
        images = array(p.options.pop('images', []), 'images') if p.target == 'gc' else []
        if p.options.get('modules') is not None:
            if p.options.pop('modules') != 'all' or images:
                raise ValueError('modules is "all", and leaves nothing for images')
            images = all_modules(p, out)
        direct_calls = p.flag('direct_calls', True) if p.target == 'gc' else False
        fn = {'psp':psp,'ps2':ps2,'gc':powerpc,'gba':gba}[p.target]
        units, metrics = fn(p,tool,src,args)
        base.update(metrics=metrics, status='emitted', emit_seconds=round(time.monotonic()-started,3))
        p.verify_inputs()
        if p.input != p.media and digest(p.input)!=image_hash:
            raise ValueError('extracted image changed during lifting')
        if (media/'relocated.elf').is_file():
            base['relocated_sha256']=digest(media/'relocated.elf')
        if p.target=='gc':
            sys.path.insert(0,str(tool))
        plan=prepare_sources(p.target,p.id,units,root/'runtime',src,processor=base.get('processor'))
        base.update(build_description='source/build.json', build_sha256=digest(src/'build.json'),
                    compilation_units=len(plan['units']),
                    source_manifest_sha256=digest(src/'SOURCE-SHA256SUMS'))
        # many modules: side by side, each with one job, instead of one after the other
        side = min(len(images), args.jobs) if len(images) > 2 else 1
        each = SimpleNamespace(**{**vars(args), 'jobs': max(1, args.jobs // side)})
        with ThreadPoolExecutor(max_workers=side) as pool:
            extra = list(pool.map(lambda row: gc_image(p, row[1], row[0], out, tool, each, root), enumerate(images)))
        if extra:
            base['images'] = [dict(prefix=e['prefix'], id=e['id'], module_id=e['module_id'], place=e['place'],
                                   member=e['member'], input_sha256=e['input_sha256'],
                                   inputs=e['inputs'], metrics=e['metrics'], compilation_units=len(e['plan']['units']),
                                   source=str(e['source'].relative_to(out)),
                                   source_manifest_sha256=digest(e['source']/'SOURCE-SHA256SUMS')) for e in extra]
        if args.compile:
            dst=out/'native'
            module=compile_module(plan,p.id,src,dst,args.jobs,args.cc,args.opt,
                                  images=[(e['prefix'], e['plan'], e['source']) for e in extra],
                                  direct_calls=direct_calls)
            base.update(status='compiled',module=str(module.relative_to(out)),
                        module_sha256=digest(module),optimization=args.opt)
        p.verify_inputs()
        base.update(elapsed_seconds=round(time.monotonic()-started,3))
        save(out/'result.json',base)
        print(json.dumps(base, sort_keys=True))
        return 0
    except (OSError,ValueError,KeyError,TypeError,IndexError,struct.error,
            subprocess.CalledProcessError,SystemExit) as e:
        if created:
            save(out/'result.json',dict(base,status='failed',reason=type(e).__name__,
                                       detail=(f'backend exit {e.returncode}' if isinstance(e,subprocess.CalledProcessError) else str(e))))
        print(f"nimbus-lift: {e}",file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
