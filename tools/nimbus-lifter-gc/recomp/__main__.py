# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""python3 -m recomp emit --dol IMAGE --ranges RANGES --out DIRECTORY"""
from recomp.workspace import SOURCE_ROOT
import argparse
import hashlib
import json
import os
import sys
from dataclasses import replace
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
from . import VERSION
from .frontend import dol,rel,ranges
from .frontend.discover import discover
from . import config,replacements,passes
from .ir.build import build
from .ir.verify import verify
from .ir.effects import runtime_table
from .backend import cprint,header,dispatch,hand
from .backend import module as backend_module
from .backend import replacements as replacement_c


def digest(data):return hashlib.sha256(data).hexdigest()


def guest_hash(data):
    value=0xCBF29CE484222325
    for byte in data:value=((value^byte)*0x100000001B3)&0xFFFFFFFFFFFFFFFF
    return f'{value:016X}'


def emit(args):
    passes.validate_candidates(args.candidate_pass)
    game=config.load(args.game) if args.game else None
    if game:
        if not args.dol and not args.rel:args.dol=game.input('dol')
        if not args.ranges and not args.map:args.ranges,args.map=game.input('ranges'),game.input('map')
        if not args.batches and not args.funcs:args.batches=game.input('batches')
    if not args.dol and not args.rel:raise ValueError('an image or a game configuration is required')
    raw=Path(args.dol or args.rel).read_bytes()
    if args.rel:
        if args.rel_base is None:raise ValueError('REL emission requires --rel-base')
        module=rel.load(raw,args.rel_base,args.rel_bss);peers=[];peer_hashes=[]
        for entry in args.rel_import:
            path,base=entry.rsplit('@',1);data=Path(path).read_bytes()
            peers.append(rel.load(data,int(base,0)))
            peer_hashes.append({'sha256':digest(data),'base':int(base,0),'id':peers[-1].identifier})
        image=rel.link(module,peers).image()
        image_identity={'format':'rel','sha256':digest(raw),'base':module.base,'id':module.identifier,
                        'imports':sorted(peer_hashes,key=lambda p:p['id'])}
    else:
        if args.rel_import or args.rel_base is not None or args.rel_bss is not None:raise ValueError('REL placement options require --rel')
        image=dol.load(raw);image_identity={'format':'dol','sha256':digest(raw)}
    discovery=None
    if args.ranges:functions=ranges.read_ranges(Path(args.ranges).read_text())
    elif args.map:functions=ranges.tile(image,ranges.read_map(Path(args.map).read_text()))
    else:
        discovery=discover(image,args.discovery_threshold)
        functions=discovery.ranges
    functions=ranges.validate(functions,image)
    signature_path=args.signatures or (game.input('signatures') if game else None)
    signature_identity=None
    if signature_path:
        from .frontend.signatures import Database,identify
        data=Path(signature_path).read_bytes();database=Database.from_json(data.decode())
        signature_identity={'scheme':database.scheme,'sha256':digest(data),'mode':'exact'}
        named=[]
        for function in functions:
            if not function.name or function.name==function.symbol:
                match=identify(database,image.read(function.start,function.end-function.start),function.start)
                if match.status=='match':function=replace(function,name=match.name)
            named.append(function)
        functions=tuple(named)
    if args.funcs:
        selected={int(x.removeprefix("func_"),16) for x in args.funcs.split(",")}
        functions=tuple(f for f in functions if f.start in selected)
        if len(functions)!=len(selected):raise ValueError("selected function missing from ranges")
    if not functions:raise ValueError("no functions selected")
    if getattr(args, 'chain_form', False):
        if not args.neutral or args.game or args.replacements or args.candidate_pass or args.batches or args.funcs:
            raise ValueError('chain form requires a neutral module with no per-function IR overrides')
        from .backend import chain_print
        return chain_print.write_tree(args, image, functions, image_identity, discovery)
    if getattr(args,'neutral',False):
        from .backend.chain_print import check_entries
        check_entries(image,functions,getattr(args,'known_stops',()))
    from .selection import candidate_functions
    candidate_selection=candidate_functions(getattr(args,'candidate_functions',None),
                                            (function.symbol for function in functions))
    if candidate_selection is not None and not args.candidate_pass:
        raise ValueError('--candidate-functions requires --candidate-pass')
    registry_path=Path(args.replacements or (game.input('replacements') if game else None) or
                       Path(__file__).with_name('empty-registry.json' if getattr(args,'neutral',False) else 'replacements.yaml')).resolve()
    registry=replacements.load(registry_path,VERSION,
                               validation_overlay=getattr(args,"validation_overlay",False))
    registry.verify_external_sources(registry_path.parent)
    registry.verify_hand_bytes(image)
    def absolute(path):
        value=Path(path)
        return str((value if value.is_absolute() else registry_path.parent/value).resolve())
    selected={r.start:r for r in functions}
    native_provider_mode=registry.context.get('native_provider_support') is not None
    if native_provider_mode:
        from .backend import legacy_provider as provider
        movie_function=provider.MOVIE_FUNCTION
    prebuilt_movie=None
    movie_observer_policy=None
    if native_provider_mode and not any(
            r.start==movie_function[0] and r.name==movie_function[1] for r in functions):
        raise ValueError('native provider support requires the named Fmv playback function')
    if native_provider_mode:
        movie_range=next(r for r in functions
                         if r.start==movie_function[0] and r.name==movie_function[1])
        if (image_identity.get('format')!='dol' or
                image_identity.get('sha256')!=provider._MOVIE_DOL_SHA256 or
                movie_range.kind!='map' or registry.get(movie_range.start) is not None):
            raise ValueError('movie observer policy requires the bound immutable DOL map function')
    if args.funcs and any(e.legacy_index is not None and e.address not in selected for e in registry.entries):
        raise ValueError('legacy replacement indices require a complete tree; select functions in the gate instead')
    entries=tuple(replace(e,sources=tuple(map(absolute,e.sources))) for e in registry.entries
                  if not args.funcs or e.address in selected)
    attachments=tuple(replace(e,sources=tuple(map(absolute,e.sources))) for e in registry.hand_attachments)
    context=dict(registry.context)
    if 'bridge_inputs' in context:
        context['bridge_inputs']={name:record|{'path':absolute(record['path'])}
                                  for name,record in context['bridge_inputs'].items()}
    if context.get('bridge_yield_header'):context['bridge_yield_header']=absolute(context['bridge_yield_header'])
    if 'include_dirs' in context:context['include_dirs']=list(map(absolute,context['include_dirs']))
    registry=replacements.Registry(entries,[replace(s,path=absolute(s.path)) for s in registry.external_sources],context,
                                   [replace(lib,path=absolute(lib.path),license_file=absolute(lib.license_file))
                                    for lib in registry.external_libraries],
                                   hand_attachments=attachments,validation_overlay=registry.validation_overlay)
    for entry in (*registry.entries,*registry.hand_attachments):
        if entry.address not in selected:raise ValueError(f'replacement is not a function start: {entry.address:08X}')
        if entry.kind=='hand':
            function=selected[entry.address]
            if len(entry.guest_bytes)!=function.end-function.start:
                raise ValueError(f'hand identity must cover the complete function: {entry.symbol}')
            hand.validate_sources(entry)
    for entry in registry.hand_attachments:
        if (game.options(entry.symbol) if game else config.FunctionOptions()).mutable:
            raise ValueError('fallback hand attachment requires an immutable function')
    if args.batches:
        batches=json.loads(Path(args.batches).read_text())['batches']
        members=[name for batch in batches for name in batch['functions']]
        if len(members)!=len(set(members)) or set(members)!={r.symbol for r in functions}:
            raise ValueError('batch partition must cover every selected function exactly once')
    else:
        batches=[{'file':f'batch_{index//args.batch:04d}.c','functions':[f.symbol for f in
                  functions[index:index+args.batch]]} for index in range(0,len(functions),args.batch)]
    filenames=[batch['file'] for batch in batches]
    if len(filenames)!=len(set(filenames)):raise ValueError('duplicate batch filename')
    if any(Path(name).name!=name or not name.endswith('.c') for name in filenames):
        raise ValueError('invalid batch filename')
    effects=runtime_table('nimbus-r2',sc_hle='schle' in getattr(args,'candidate_pass',()))
    effects.check_header(SOURCE_ROOT/'runtime/nimbus-cpu-r2/include/nimbus_cpu.h')
    source=Path(__file__).resolve().parent
    identity=hashlib.sha256()
    for path in sorted(source.rglob('*.py')):
        if 'tests' in path.relative_to(source).parts:continue
        identity.update(path.relative_to(source).as_posix().encode()+b'\0'+path.read_bytes())
    runtime_effects_bytes=effects.identity_bytes
    identity.update(runtime_effects_bytes)
    policies={}
    candidate_passes=list(args.candidate_pass)
    for function in functions:
        policy=(game.options(function.symbol) if game else config.FunctionOptions()).as_dict()
        if args.budget is not None:policy['budget']=args.budget
        if candidate_passes:
            enabled=not policy['mutable'] and (candidate_selection is None or function.symbol in candidate_selection)
            policy['candidate_passes']=candidate_passes.copy() if enabled else []
        policies[function.symbol]=policy
    if native_provider_mode:
        if policies[movie_range.symbol]['mutable']:
            raise ValueError('movie observer target must be immutable')
        setter=next((entry for entry in registry.entries if entry.address==provider.MOVIE_SETTER),None)
        support=registry.context['native_provider_support']['support_sources']['draw_prepare']
        if (setter is None or setter.provenance.get('accepted_provider_source')!=support['path'] or
                setter.provenance.get('compiled_source_sha256')!=
                    provider._MOVIE_SETTER_SOURCE_SHA256 or
                support.get('sha256')!=
                    provider._MOVIE_SETTER_SOURCE_SHA256):
            raise ValueError('movie observer setter provider is not bound to the approved DrawPrepare source')
        prebuilt_movie=build(image,movie_range,policies[movie_range.symbol]['budget'],movie_interval=True)
        verify(prebuilt_movie,effects)
        movie_observer_policy={
            'schema':1,
            'dol_sha256':image_identity['sha256'],
            'function':{'start':movie_range.start,'end':movie_range.end,'name':movie_range.name,
                        'kind':movie_range.kind,'guest_sha256':digest(
                            image.read(movie_range.start,movie_range.end-movie_range.start)),
                        'return_points':list(prebuilt_movie.return_points)},
            'setter':{'address':provider.MOVIE_SETTER,'source':support['path'],
                      'source_sha256':support['sha256']},
        }
    registry_identity=registry.manifest()
    if movie_observer_policy is not None:
        registry_identity['context']=dict(registry_identity['context'],
                                          movie_interval_observer=movie_observer_policy)
    options={"version":VERSION,"compiler_sha256":identity.hexdigest(),"image":image_identity,
             "cpu_namespace":"nimbus-r2","runtime_effects_sha256":digest(runtime_effects_bytes),
             "runtime_effects_source_sha256":effects.source_sha256,
             "game":game.data['game'] if game else None,"functions":policies,
             "ranges":[[f.start,f.end] for f in functions],"batches":batches,
             'signatures':signature_identity,**registry_identity}
    if candidate_passes:options['candidate_passes']=candidate_passes
    if getattr(args, 'neutral', False):
        options['native_system'] = True
    if candidate_selection is not None:options['candidate_functions']=sorted(candidate_selection)
    option_hash=digest(json.dumps(options,sort_keys=True,separators=(",",":")).encode())
    out=Path(args.out)
    if out.exists() and any(out.iterdir()):raise ValueError("output must be empty; use a new output directory")
    (out/"funcs").mkdir(parents=True,exist_ok=True)
    (out/"unity").mkdir()
    (out/'line_tables').mkdir()
    def one(r):
        movie_interval=(native_provider_mode and r.start==movie_function[0] and
                        r.name==movie_function[1])
        function=(prebuilt_movie if movie_interval else
                  build(image,r,policies[r.symbol]['budget'],native_system=getattr(args,'neutral',False)));verify(function,effects)
        for name in policies[r.symbol].get('candidate_passes',()):
            if name=='schle':
                from .passes.schle import HookPolicy,schle
                hook=registry.sc_hle_policy(r.start)
                policy=HookPolicy(requested=True,registry_qualified=bool(hook and hook['default_enabled']),
                                  symbol=hook['symbol'] if hook else '',abi=hook['abi'] if hook else '')
                function=schle(function,effects,policy=policy)
            else:function=passes.apply_candidate(name,function,effects)
            verify(function,effects)
        replacement=registry.hand_at(r.start)
        if replacement is not None:
            if replacement.provenance.get('section_g_kind') == 'generated':
                from .hand.gen.api import verify_generated
                verify_generated(replacement,build(image,r,policies[r.symbol]['budget']),effects)
            normal_source,_=cprint.emit(function,option_hash)
            registry.verify_hand_base(r.start,normal_source,
                                      policies[r.symbol].get('passes',[])+policies[r.symbol].get('candidate_passes',[]),
                                      function.budget)
        attached=replacement is not None
        text,linetable=cprint.emit(function,option_hash,r.symbol+'_base' if attached else None)
        if getattr(args,'neutral',False) and 'nimbus_ppc_fallback_instruction(' in text:
            missing = next((row.instruction for row in function.instructions if row.instruction.fallback),None)
            where = f' at {missing.address:08X} ({missing.word:08X})' if missing else ' in '+r.symbol
            raise ValueError("unsupported PowerPC opcode"+where)
        if attached:text,linetable=hand.attach(text,linetable,replacement,registry.hand_control_index(r.start))
        (out/"funcs"/(r.symbol+".c")).write_text(text)
        # Write one source's attribution at a time. A full-game table has
        # millions of spans; keeping all function tables live wastes memory.
        sources={}
        for row in linetable:sources.setdefault(row['source'],[]).append(row)
        shards={}
        for index,(name,rows) in enumerate(sorted(sources.items())):
            relative=f'line_tables/{r.symbol}_{index}.json'
            data=(json.dumps(rows,separators=(',',':'))+'\n').encode()
            (out/relative).write_bytes(data)
            shards[name]={'path':relative,'sha256':digest(data),'functions':sorted({row['function'] for row in rows})}
        return {"symbol":r.symbol,"start":r.start,"end":r.end,"sha256":digest(text.encode()),"line_files":shards,
                "guest_hash":guest_hash(image.read(r.start,r.end-r.start)),"mutable":policies[r.symbol]['mutable'],
                "name":r.name,"kind":r.kind,"hand":replacement.wrapper if attached else None,
                **({'guest_sha256':movie_observer_policy['function']['guest_sha256']}
                   if movie_interval else {}),
                **({'movie_interval_observer':movie_observer_policy} if movie_interval else {})}
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:results=list(pool.map(one,functions))
    declarations=replacement_c.declarations()
    if native_provider_mode:
        declarations += '\n' + header.movie_interval_declarations()
    if 'schle' in candidate_passes:
        declarations += '\n' + header.sc_hle_declarations()
    (out/"generated.h").write_text(header.emit(functions,image.entry,option_hash,registry.hand_bases(),
                                           declarations))
    (out/"dispatch.c").write_text(dispatch.emit(
        functions, replacements_enabled=any(e.needs_dispatch for e in registry.entries),
        hybrid_bridge=bool(registry.context.get("bridge_inputs"))))
    (out/'replacements.c').write_text(replacement_c.emit(registry,(f.start for f in functions)))
    for batch in batches:
        name=batch['file']
        (out/'unity'/name).write_text(''.join(f'#include "../funcs/{symbol}.c"\n' for symbol in batch['functions']))
    line_files={}
    for row in results:
        overlap=line_files.keys()&row['line_files'].keys()
        if overlap:raise ValueError('source shared by multiple hand units: '+next(iter(overlap)))
        line_files.update(row['line_files'])
    (out/'lines.json').write_text(json.dumps({'schema':2,'files':line_files},sort_keys=True,separators=(',',':'))+'\n')
    manifest={"schema":1,"version":VERSION,"options_hash":option_hash,"options":options,
              "cpu_namespace":"nimbus-r2","runtime_effects_sha256":digest(runtime_effects_bytes),"entry":image.entry,
              "function_count":len(functions),"batches":batches,"functions":[{k:v for k,v in r.items() if k!='line_files'} for r in results],
              "validation":{"status":"not_gated","passes":[],"hand_units":[],
                            **({'movie_interval_observer':movie_observer_policy}
                               if movie_observer_policy is not None else {})},"ir_backend":"clang",
              "discovery":discovery.report() if discovery else None,
              **registry_identity,
              "support_sha256":{str(path.relative_to(out)):digest(path.read_bytes()) for path in
                                [out/'generated.h',out/'dispatch.c',out/'replacements.c',out/'lines.json',
                                 *(out/'unity'/b['file'] for b in batches)]}}
    if candidate_passes:manifest['validation']['candidate_passes']=candidate_passes
    manifest['support_sha256'].update({row['path']:row['sha256'] for row in line_files.values()})
    if native_provider_mode:backend_module.validate_native_provider_support(manifest)
    (out/"manifest.json").write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    (out/"functions.txt").write_text("".join(f.symbol+"\n" for f in functions))
    print(json.dumps({"functions":len(functions),"options_hash":option_hash,"out":str(out)}))


def scan(args):
    game=config.load(args.game) if args.game else None
    source=args.dol or (game.input('dol') if game else None)
    if not source:raise ValueError('--dol or --game is required')
    image=dol.load(Path(source).read_bytes());found=discover(image,args.threshold)
    truth=()
    truth_source=None
    if args.truth:
        import re
        from .frontend.signatures import eligible_name
        truth_path=Path(args.truth).resolve();raw_truth=truth_path.read_bytes();text=raw_truth.decode()
        is_ranges=text.startswith('addr\t')
        parsed=ranges.read_ranges(text) if is_ranges else ranges.read_map(text)
        truth=tuple(r for r in parsed if r.kind!='gap' and
                    any(s.address<=r.start<r.end<=s.end for s in image.text))
        # Signature eligibility recognizes func_ADDRESS. Decomp maps also use
        # fn_ADDRESS/lbl_ADDRESS for unnamed slots; neither is naming truth.
        unnamed=re.compile(r'^(?:fn_|lbl_)[0-9A-Fa-f]{8}$')
        named=sum(eligible_name(replace(row,kind='map')) and
                  unnamed.fullmatch(row.name.strip()) is None for row in truth)
        basis=('named_map' if named==len(truth) and truth else
               'synthetic_function_starts' if not named else 'mixed')
        truth_source={'path':str(truth_path),'sha256':digest(raw_truth),
                      'format':'ranges_tsv' if is_ranges else 'map',
                      'basis':basis,'parsed_starts':len(parsed),'in_text_starts':len(truth),
                      'named_starts':named,'placeholder_starts':len(truth)-named,
                      'independence':'not_established'}
    out=Path(args.out)
    if out.exists():raise ValueError('discovery output already exists')
    out.mkdir(parents=True)
    (out/'functions.map').write_text(''.join(f'{r.start:08X} {r.end-r.start:08X} {r.symbol}\n' for r in found.ranges))
    if args.symbols_out:
        # The same ranges as a decomp-toolkit symbols.txt, for the naming and Direct GX tools that read that format
        # (gamecube-kit/bin/sig_name.py, chain/dgx/dgx_game.py). dtk's names for a DOL's text sections are .init (T0)
        # and .text (T1); a DOL with any other text section is refused rather than given a made-up name.
        # Taught by GVHE4F (Bionicle Heroes, 2026-12-18): dtk 1.9.1 could not split its main.dol.
        names={0:'.init',1:'.text'};lines=[]
        for r in found.ranges:
            sec=next(s for s in image.text if s.address<=r.start<s.end)
            if sec.index not in names:raise ValueError(f'text section T{sec.index} at {sec.address:08X} has no dtk name here')
            lines.append(f'{r.symbol} = {names[sec.index]}:0x{r.start:08X}; // type:function size:0x{r.end-r.start:X}\n')
        Path(args.symbols_out).write_text(''.join(lines))
    report=found.report(truth);report['image_sha256']=digest(Path(source).read_bytes())
    if truth_source:
        report['truth_source']=truth_source
        if 'truth' in report:report['truth']['basis']=truth_source['basis']
    (out/'discovery.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k not in ('starts','truth')}|
                     {'truth':{k:v for k,v in report.get('truth',{}).items() if k not in ('missing','extra')}}))


def main(argv=None):
    argv=list(sys.argv[1:] if argv is None else argv)
    routes={'build':'.build_core','gate':'.tests.run_gate','recipe':'.recipes','profile':'.profile',
            'tree':'.tree','license':'.license_gate','signatures':'.frontend.signatures',
            'hand':'.hand.cli','bisect':'.bisect_gate'}
    if argv and argv[0] in routes:
        from importlib import import_module
        return import_module(routes[argv[0]],__package__).main(argv[1:])
    parser=argparse.ArgumentParser(description=__doc__)
    sub=parser.add_subparsers(dest="command",required=True)
    for name in routes:sub.add_parser(name,add_help=False,help=f'{name} command (use {name} --help)')
    command=sub.add_parser("emit")
    command.add_argument('--chain-form',action='store_true',
                         help='emit Nimbus C for the original post-lift source transformations')
    command.add_argument('--game',help='game ID or path to a JSON-compatible YAML configuration')
    command.add_argument('--neutral',action='store_true',help='Use an empty replacement registry unless explicitly configured')
    container=command.add_mutually_exclusive_group()
    container.add_argument('--dol');container.add_argument('--rel')
    command.add_argument('--rel-base',type=lambda v:int(v,0))
    command.add_argument('--rel-bss',type=lambda v:int(v,0),default=None)
    command.add_argument('--rel-import',action='append',default=[],metavar='FILE@BASE')
    source=command.add_mutually_exclusive_group()
    source.add_argument("--ranges");source.add_argument("--map")
    command.add_argument("--out",required=True);command.add_argument("--funcs")
    command.add_argument("--budget",type=int)
    command.add_argument("--known-stop",action="append",default=[],dest="known_stops",
                         help="ADDR:WORD, an exact guest word the console itself stops on (checked, emitted as a trap)")
    command.add_argument("--batches",help="explicit batch partition JSON")
    command.add_argument('--batch',type=int,default=96,help='functions per unity batch without an explicit partition')
    command.add_argument('--replacements',help='unified replacement registry, including external source hashes')
    command.add_argument('--validation-overlay',action='store_true',
                         help='unqualified raw hand attachment build; E2/C9 remain pending')
    command.add_argument('--candidate-pass',action='append',choices=passes.CANDIDATE_NAMES,default=[],
                         help='opt-in unqualified IR candidate; one state pass, optionally followed by dcpromote')
    command.add_argument('--candidate-functions',
                         help='apply candidate passes only to listed func_XXXXXXXX names (comma list or @file; empty file disables all)')
    command.add_argument('--signatures',help='own signature database for exact-byte library naming')
    command.add_argument("--jobs",type=int,default=1)
    command.add_argument('--discovery-threshold',type=int,default=40)
    command=sub.add_parser('discover')
    command.add_argument('--game');command.add_argument('--dol');command.add_argument('--truth')
    command.add_argument('--threshold',type=int,default=40);command.add_argument('--out',required=True)
    command.add_argument('--symbols-out',help='also write the ranges as a dtk symbols.txt (functions only)')
    args=parser.parse_args(argv)
    if args.command=='emit':
        if args.jobs < 1:parser.error("jobs must be positive")
        if args.batch < 1:parser.error('batch must be positive')
        if args.budget is not None and args.budget < 1:parser.error("budget must be positive")
        try:passes.validate_candidates(args.candidate_pass)
        except ValueError as error:parser.error(str(error))
    try:(emit if args.command=='emit' else scan)(args)
    except (ValueError,OSError) as error:parser.exit(1,f"recomp: {error}\n")


if __name__=="__main__":raise SystemExit(main())
