# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Runtime-owned effect summaries. Missing entries are an error, never 'pure'."""
from recomp.workspace import SOURCE_ROOT
from dataclasses import dataclass
import hashlib
import json
from pathlib import Path
import re


@dataclass(frozen=True)
class Effects:
    reads: frozenset[str]
    writes: frozenset[str]
    may_raise: bool
    may_dispatch: bool
    gather_pipe: bool

    @property
    def observes_downcount(self):return '*' in self.reads or 'downcount' in self.reads


class Table:
    def __init__(self,path,*,namespace=None,module_hooks=False,sc_hle=False):
        raw=Path(path).read_bytes();data=json.loads(raw)
        if data.get('schema')!=1:raise ValueError('unsupported effects schema')
        self.source_path=Path(path).resolve()
        self.source_sha256=hashlib.sha256(raw).hexdigest()
        if namespace is not None:
            data['namespace']=namespace
            if namespace=='nimbus-r2':
                for group in data['groups']:
                    group['names']=['nimbus_'+name if name.startswith(('ppc_','cpu_','mem_')) else name
                                    for name in group['names']]
        if module_hooks:
            data['groups'].append({'names':['sagas_movie_interval_enter','sagas_movie_interval_return'],
                                   'reads':['*'],'writes':['*'],'may_raise':True,
                                   'may_dispatch':True,'gather_pipe':True})
        if sc_hle:
            data['groups'].append({'names':['nimbus_sc_hle_try'],'reads':['*'],'writes':['*'],
                                   'may_raise':True,'may_dispatch':True,'gather_pipe':False})
        self.namespace=data.get('namespace','legacy')
        self.identity_bytes=(json.dumps(data,sort_keys=True,separators=(',',':')).encode()
                             if namespace is not None or module_hooks or sc_hle else raw)
        self.sha256=hashlib.sha256(self.identity_bytes).hexdigest()
        self.entries={}
        for group in data['groups']:
            effect=Effects(frozenset(group['reads']),frozenset(group['writes']),
                           group['may_raise'],group['may_dispatch'],group['gather_pipe'])
            for name in group['names']:
                if name in self.entries:raise ValueError(f'duplicate effect entry: {name}')
                self.entries[name]=effect
        if namespace=='nimbus-r2' and module_hooks and not sc_hle:
            # The runtime file is authoritative. Preserve the published semantic
            # fingerprint only when every resolved effect equals the historical
            # R2 snapshot; source bytes are independently recorded above.
            snapshot=Table(Path(__file__).resolve().parents[1]/'runtime_effects_r2.json')
            if self.entries==snapshot.entries:
                self.identity_bytes=snapshot.identity_bytes
                self.sha256=snapshot.sha256
    def lookup(self,name):
        if name not in self.entries:raise ValueError(f'no runtime effects for {name}')
        return self.entries[name]
    def check_header(self,path):
        text=Path(path).read_text()
        text=re.sub(r'/\*.*?\*/','',text,flags=re.S)
        prefixes=('nimbus_ppc|nimbus_cpu|nimbus_mem' if self.namespace=='nimbus-r2'
                  else 'ppc|cpu|mem')
        public=set(re.findall(r'^\s*(?:static\s+(?:inline|NIMBUS_INLINE|NIMBUS_FPCHK_INLINE)\s+)?(?:bool|void|u8|u16|u32|u64|f64)\s+((?:'+prefixes+r')_\w+)\s*\(',text,re.M))
        # These accessor families are declared by token-pasting macros in cpu.h.
        stem='nimbus_mem_' if self.namespace=='nimbus-r2' else 'mem_'
        public.update(f'{stem}{direction}{width}{suffix}' for direction in ('read','write')
                      for width in (8,16,32,64) for suffix in ('','_io'))
        public.update(f'{stem}write{width}_nogp' for width in (8,16,32,64))
        missing=public-self.entries.keys()
        if missing:raise ValueError('runtime header entries without effects: '+', '.join(sorted(missing)))


def runtime_table(namespace='nimbus-r2',*,sc_hle=False):
    path=SOURCE_ROOT/'runtime/nimbus-cpu-r2/effects.json'
    if namespace=='nimbus-r2':
        return Table(path,namespace='nimbus-r2',module_hooks=True,sc_hle=sc_hle)
    if namespace=='legacy':
        return Table(path,namespace='legacy')
    raise ValueError(f'unknown runtime effects namespace: {namespace}')
