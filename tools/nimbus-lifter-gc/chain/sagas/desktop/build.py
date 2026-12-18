from pathlib import Path
import argparse,json,re,subprocess,concurrent.futures,hashlib,os,resource,time,shutil
W = Path(os.environ.get('NIMBUS_CORE_BUILD', Path.home() / 'sagas-gpu-test/llvm-core-20261022'))
B = W.parent
ap=argparse.ArgumentParser();ap.add_argument('--mode',choices=['generate','use','plain','csgen'],default='generate');ap.add_argument('--opt',default='O2',help='Opus: optimisation level for C (O2/O3)');ap.add_argument('--split',action='store_true',help='Opus: -fsplit-machine-functions (PGO cold splitting)');ap.add_argument('--cflags',default='',help='Opus: extra C flags (e.g. -DCG_ADAPTIVE_BUDGET)');ap.add_argument('--stage',choices=['native','batches','link','all'],default='all');ap.add_argument('--out');ap.add_argument('--ir',choices=['direct','clang'],default='direct');ap.add_argument('--profile');ap.add_argument('--unity');ap.add_argument('--cpu-header');ap.add_argument('--parent');ap.add_argument('--generated-functions');ap.add_argument('--jobs',type=int,default=2);ap.add_argument('--march',default='x86-64-v3',help='target ISA (x86-64 for the portable base core; build it without --fast-header: that header uses movbe)');ap.add_argument('--fast-header',help='Opus: compile the native foundation (replacements, units, runtime; not cpu.c) against this CPU header (fastmem, inline psq)');a=ap.parse_args();O=Path(a.out).resolve() if a.out else W/('profile-core' if a.mode=='generate' else 'candidate' if a.mode=='use' else 'plain-core');O.mkdir(exist_ok=True,parents=True)
P=json.loads((W/'PLAN.json').read_text());jobs=[j for j in P['jobs'] if not (a.unity and j['output']=='objects/compat_runtime.o')];
if a.unity:
 for j in jobs:
  if j['kind']=='batch':
   j['source']=str(Path(a.unity).resolve()/(j['batch']+'.c'))
   expected=set(j['functions']);found={int(x,16) for x in re.findall(r'func_([0-9A-Fa-f]{8})\.c',Path(j['source']).read_text())}
   assert expected==found,('generated function boundary mismatch',j['batch'],len(expected),len(found))
prefer_generated={int(v,16) for v in re.findall(r'(?:func_|0x)?([0-9a-fA-F]{8})',Path(a.generated_functions).read_text())} if a.generated_functions else set()
source_root=W/'compile_sources' if not a.unity else W/'compile_sources'/('opus-'+hashlib.sha256((str(Path(a.unity).resolve())+str(a.cpu_header)).encode()).hexdigest()[:12])
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();flags=['-'+a.opt,'-std=gnu11','-fPIC','-march='+a.march,'-fno-strict-aliasing','-ffp-contract=off','-fno-fast-math','-fexcess-precision=standard','-fno-semantic-interposition','-fno-plt','-ffunction-sections','-fdata-sections','-flto=thin','-fvisibility=hidden','-w','-DNDEBUG','-DDOLRECOMP_ENABLE_REPLACEMENTS','-DSAGAS_TREE_FUNCTIONS=9969','-DSAGAS_TREE_ID="182e6db7d4a1"']+['-I'+str(W/'sources/support')]+['-I'+p for p in P['include_dirs']]
if a.cpu_header:flags+=['-DDOLRECOMP_CPU_HEADER="'+str(Path(a.cpu_header).resolve())+'"']
profileflags=['-fprofile-generate'] if a.mode=='generate' else ['-fprofile-use='+str(Path(a.profile or W/'profiles/merged.profdata').resolve())] if a.mode=='use' else ['-fprofile-use='+str(Path(a.profile).resolve()),'-fcs-profile-generate'] if a.mode=='csgen' else []
if a.split:flags=flags+['-fsplit-machine-functions']
if a.cflags:flags=flags+a.cflags.split()
if a.mode=='use':assert Path(a.profile or W/'profiles/merged.profdata').is_file(),'merge .profraw with profile.py first'
# Preserve the established exported ABI. Internal helpers remain hidden where their
# declarations/definitions have no public ABI requirement. CPUState is never reordered.
public=set(subprocess.check_output(['nm','-D','--defined-only',str(W/'frozen/base5910.so')],text=True).split())
# The public function declarations in original headers are made explicit, so ThinLTO
# cannot discard the host/difftest ABI. This also retains swap compatibility.
DEP_CPU=str(W/'sources/deps/58e7033df186/cpu.h')
import threading
_FAST_LOCK=threading.RLock();_FAST_DONE=set();_FAST_MEMO={}
def fast(s,src):
 # Opus fast foundation: every pinned copy of the original cpu.h becomes the fast header; CPUState layout
 # is identical (checked). cpu.c keeps its own. cg15: through ANY deps header on the way (tw_prelude.h,
 # hy_rt.h, native_modules.h, included .c files, ...): such a file gets a fastdeps copy with its includes rewritten.
 # Before, only direct includes of tw_prelude.h/hy_rt.h were followed, so the 613 matched-C files that
 # include native_modules.h compiled against the original cpu.h (every access through the host hooks).
 if not a.fast_header or src.name=='cpu.c':return s
 fhp=Path(a.fast_header).resolve();fh=str(fhp)
 def resolve(name):  # quoted-include search: the including file's directory, then the -I directories
  q=Path(name)
  if q.is_absolute():return q if q.is_file() else None
  for d in [src.parent,W/'sources/support',*map(Path,P['include_dirs'])]:
   if (d/q).is_file():return (d/q).resolve()
  return None
 hit=[False]  # did anything below this file switch to the fast header? if not, its text stays as it was
 def sub(m):
  q=resolve(m[1])
  if q is None or q==fhp:return m[0]
  if q.name=='cpu.h':hit[0]=True;return '#include "'+fh+'"'
  if q.suffix in ('.h','.c','.inc'):
   with _FAST_LOCK:  # Opus: each shared header is written once per run, before any job includes it
    if q not in _FAST_MEMO:
     _FAST_MEMO[q]=None  # in progress: an include cycle keeps the original (its guard makes it a no-op)
     t=q.read_text(errors='replace');n=fast(t,q)
     if n!=t:
      alt=source_root/'fastdeps'/hashlib.sha256(str(q).encode()).hexdigest()[:12]/q.name;alt.parent.mkdir(parents=True,exist_ok=True)
      if alt not in _FAST_DONE:_t=alt.with_name(alt.name+'.%d.tmp'%os.getpid());_t.write_text(n);os.replace(_t,alt);_FAST_DONE.add(alt)
      _FAST_MEMO[q]=alt
    alt=_FAST_MEMO[q]
   if alt:hit[0]=True
   # absolute even when unchanged: this file's copy (exposed/fastdeps) lives in another directory
   return '#include "'+str(alt or q)+'"'
  return m[0]
 n=re.sub(r'#include "([^"]+)"',sub,s)
 return n if hit[0] else s
def exposed(src):
 dst=source_root/(('fast-' if a.fast_header else '')+hashlib.sha256(str(src).encode()).hexdigest()[:12])/src.name;dst.parent.mkdir(parents=True,exist_ok=True)
 s=fast(src.read_text(),src);s='#pragma GCC visibility push(default)\n'+s+'\n#pragma GCC visibility pop\n'
 dst.write_text(s);return dst

def limits():resource.setrlimit(resource.RLIMIT_AS,(2400*1024**2,2400*1024**2))
# per-compile and link timeouts (wall clock): defaults for the laptop; the gated build machine raises them (a frozen
# build's wall time still counts) via NIMBUS_COMPILE_TIMEOUT / NIMBUS_LINK_TIMEOUT (nimbus-remote/rbuild.py)
COMPILE_TIMEOUT=int(os.environ.get('NIMBUS_COMPILE_TIMEOUT','600'));LINK_TIMEOUT=int(os.environ.get('NIMBUS_LINK_TIMEOUT','1800'))
def run(cmd,log,timeout=None,limit=True):
 timeout=timeout or COMPILE_TIMEOUT
 with log.open('a') as f:subprocess.run(['nice','-n','10',*cmd],stdout=f,stderr=subprocess.STDOUT,check=True,timeout=timeout,preexec_fn=limits if limit else None)

def native(job):
 out=O/job['output'];out.parent.mkdir(exist_ok=True,parents=True)
 if job['kind']=='assembly_archive':shutil.copy2(job['frozen'],out);return str(out)
 src=Path(job['source']);effective=exposed(src);cc='clang++-20' if src.suffix=='.cpp' else 'clang-20';fl=[f for f in flags if not f.startswith('-std=')] if cc.startswith('clang++') else flags
 if cc.startswith('clang++'):fl+=['-std=c++17','-fno-exceptions','-fno-rtti']
 cmd=[cc,*fl,*profileflags,*job.get('flags',[]),'-c',str(effective),'-o',str(out)];key=hashlib.sha256((sha(src)+' '.join(cmd)).encode()).hexdigest();cache=out.with_suffix('.key')
 if out.exists() and cache.exists() and cache.read_text()==key:return str(out)
 log=out.with_suffix('.log');log.write_text(' '.join(cmd)+'\n');run(cmd,log);cache.write_text(key);return str(out)

def batch(job):
 out=O/job['output'];out.parent.mkdir(exist_ok=True,parents=True);selected=[]
 if a.ir=='direct':
  d=json.loads((W/'DIRECT_IR.json').read_text());assert d['complete'];selected=[r for r in d['rows'] if r['status']=='emitted' and r['batch']==job['batch'] and int(r['address'],16) not in prefer_generated]
 excluded={int(r['address'],16) for r in selected};s=Path(job['source']).read_text()
 def include(m):
  f=Path(m[1]);g=re.search(r'func_([0-9A-F]{8})\.c$',str(f))
  if not g or int(g[1],16) not in excluded:return m[0]
  name='func_'+g[1]
  # Keep a compiled C continuation for uncommon instruction-level resumptions.
  # It is cold/noinline and never substitutes an interpreter for a guest instruction.
  return '#include "'+str(W/'sources/deps/58e7033df186/cpu.h')+'"\n__attribute__((cold,noinline,visibility("hidden"))) void '+name+'_cold(CPUState*);\n#define '+name+' '+name+'_cold\n'+m[0]+'\n#undef '+name

 s='#include "'+str(W/'sources/deps/5172656c6f7d/generated.h')+'"\n'+re.sub(r'#include "([^"]+)"',include,s);src=source_root/'generated'/(job['batch']+'.c');src.parent.mkdir(exist_ok=True,parents=True);src.write_text('#pragma GCC visibility push(default)\n'+s+'\n#pragma GCC visibility pop\n');log=out.with_suffix('.log')
 key=hashlib.sha256((str(src)+s+json.dumps(selected,sort_keys=True)+' '.join(flags+profileflags)).encode()).hexdigest();cache=out.with_suffix('.key')
 if out.exists() and cache.exists() and cache.read_text()==key:return str(out)
 log.write_text('clang C + direct LLVM IR (if selected); O2/strict FP/ThinLTO\n')
 # C and lifted PowerPC meet before optimization/instrumentation, so the same LLVM
 # profile scheme and ThinLTO summaries cover both paths. No GCC profile is used.
 cpart=out.with_suffix('.cpart.bc');raw=out.with_suffix('.merged.bc')
 parseflags=[f for f in flags if f not in ['-'+a.opt,'-flto=thin','-fsplit-machine-functions']]
 run(['clang-20',*parseflags,'-O0','-Xclang','-disable-O0-optnone','-Xclang','-disable-llvm-passes','-emit-llvm','-c',str(src),'-o',str(cpart)],log)
 if selected:run(['llvm-link-20',str(cpart),*[r['bitcode'] for r in selected],'-o',str(raw)],log)
 else:shutil.copy2(cpart,raw)
 run(['clang-20','-O2','-march='+a.march,'-fPIC','-flto=thin','-ffp-contract=off','-fno-fast-math',*profileflags,'-Wno-override-module','-c',str(raw),'-o',str(out)],log)
 cache.write_text(key);return str(out)

start=time.monotonic()
for stage,subset,fn in [('native',[j for j in jobs if j['kind']!='batch'],native),('batches',[j for j in jobs if j['kind']=='batch'],batch)]:
 if a.stage not in [stage,'all']:continue
 if stage=='native' and a.parent:continue
 print('START',stage,len(subset),'mode',a.mode,'jobs',a.jobs,flush=True)
 with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool:
  for k,path in enumerate(pool.map(fn,subset),1):
   if k%10==0 or k==len(subset):print(stage,k,'/',len(subset),Path(path).name,'seconds',round(time.monotonic()-start),flush=True)
# Link parallelism (ThinLTO backend jobs; output does not depend on it) and its address-space cap: defaults for the
# 15 GB laptop; the build machine (nimbus-remote/rbuild.py) raises them.
LTO_JOBS=int(os.environ.get('NIMBUS_THINLTO_JOBS','2'));LINK_AS_GIB=int(os.environ.get('NIMBUS_LINK_AS_GIB','7'))
if a.stage in ['link','all']:
 objects=[(Path(a.parent).resolve() if a.parent and j['kind']!='batch' else O)/j['output'] for j in jobs];missing=[str(p) for p in objects if not p.is_file()];assert not missing,missing[:4]
 (O/'inputs.rsp').write_text('\n'.join(map(str,objects))+'\n');ll=shutil.which('ld.lld-20');cmd=['clang++-20','--ld-path='+ll,'-shared','-flto=thin','-march='+a.march,*profileflags,'-Wl,-z,defs','-Wl,-Bsymbolic','-Wl,--emit-relocs','-Wl,--gc-sections','-Wl,--build-id=sha1','-Wl,--thinlto-jobs='+str(LTO_JOBS),'-Wl,--thinlto-cache-dir='+str(O/'thin-cache'),'-Wl,-plugin-opt,'+('O3' if a.opt=='O3' else 'O2'),*(['-Wl,-mllvm,-enable-split-machine-functions'] if a.split else []),'-o',str(O/'GZEE70.so'),'@'+str(O/'inputs.rsp'),'-lm']
 for name in ['ppc_fadds','ppc_fsubs','ppc_fmuls','ppc_fcmp','ppc_fma']:cmd.insert(-1,'-Wl,--defsym='+name+'='+name+'_ool')
 def link_limits():resource.setrlimit(resource.RLIMIT_AS,(LINK_AS_GIB*1024**3,LINK_AS_GIB*1024**3))
 print('LINK',len(objects),'objects; ThinLTO jobs'+str(LTO_JOBS)+'; address-space cap'+str(LINK_AS_GIB)+'GiB',flush=True)
 with (O/'link.log').open('w') as f:subprocess.run(['nice','-n','10',*cmd],stdout=f,stderr=subprocess.STDOUT,check=True,timeout=LINK_TIMEOUT,preexec_fn=link_limits)
 report=dict(generated_function_overrides=sorted(hex(x) for x in prefer_generated),parent=a.parent,opus_unity=a.unity,cpu_header=a.cpu_header,module=str(O/'GZEE70.so'),module_sha256=sha(O/'GZEE70.so'),adapted_count=P['adapted_count'],matched_snapshot=P['snapshot'],compiler='Clang20',linker='LLD20',thinlto=True,pgo=a.mode,profile=str(a.profile or W/'profiles/merged.profdata') if a.mode=='use' else None,raw_llvm=a.ir,canonical_generated_batches=307,function_boundaries=9969,header_layout_changed=False,link_memory_limit=str(LINK_AS_GIB)+'GiB virtual address space',thinlto_jobs=LTO_JOBS,emit_relocs=True,compile_flags=flags,object_sha256={str(p):sha(p) for p in objects},qualified=False)
 (O/'BUILD.json').write_text(json.dumps(report,indent=2)+'\n');print('BUILT',report['module_sha256'],flush=True)
