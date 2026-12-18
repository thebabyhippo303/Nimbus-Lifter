# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Read Nimbus trees through manifests and structured line tables.

Statistics describe emitted source spans, not dynamic costs or IR-node counts.
No C is parsed. Optional integrity checks read source bytes only to hash them.
"""
from bisect import bisect_right
from collections import Counter
from dataclasses import dataclass, field
import hashlib
import json
from pathlib import Path
import re

from .profile import LineTable


def _root(path):
    path=Path(path).resolve()
    if path.is_dir() and (path/'manifest.json').is_file():return path
    return path.parent if path.name in ('funcs','manifest.json') else path


def _address(value):
    return int(value,16) if isinstance(value,str) else int(value)


def _inside(root,relative):
    path=Path(relative)
    if path.is_absolute() or '..' in path.parts:raise ValueError(f'unsafe tree path: {relative}')
    target=(root/path).resolve()
    if not target.is_relative_to(root):raise ValueError(f'tree path escapes root: {relative}')
    return target


def validate_sources(root, manifest=None):
    """Verify recorded immutable source hashes; return the checked file count."""
    root=_root(root)
    if manifest is None:manifest=json.loads((root/'manifest.json').read_text())
    hashes={f"funcs/{row['symbol']}.c":row['sha256'] for row in manifest['functions']}
    hashes.update(manifest.get('support_sha256',{}))
    for relative,expected in hashes.items():
        actual=hashlib.sha256(_inside(root,relative).read_bytes()).hexdigest()
        if actual!=expected:raise ValueError(f'tree integrity mismatch: {relative}')
    return len(hashes)


def _histogram(rows,key):
    counts=Counter()
    for row in rows:counts[row[key]]+=row['line_end']-row['line']+1
    return dict(sorted(counts.items()))


def _instructions(spans):
    instructions={}
    for row in spans:
        if row.get('address') is None or row.get('opcode') is None:continue
        address=_address(row['address'])
        item={'address':address,'opcode':row['opcode'],'block':None if row.get('block') is None else _address(row['block'])}
        if address in instructions and instructions[address]!=item:
            raise ValueError(f'conflicting instruction metadata at {address:08X}')
        instructions[address]=item
    return tuple(instructions[address] for address in sorted(instructions))


def _stats(spans,instructions):
    memory=[row for row in spans if row['op_class']=='memory']
    width=Counter();direction=Counter();address_class=Counter();unknown=0
    for row in memory:
        descriptor=row.get('memory')
        if descriptor is None:unknown+=1;continue
        # These are descriptor-bearing spans, not a count of accesses: the
        # printer can merge adjacent identical operations into one span.
        width[str(descriptor['width']) if descriptor.get('width') is not None else 'unknown']+=1
        direction[descriptor.get('direction') or 'unknown']+=1
        address_class[descriptor.get('address_class') or 'unknown']+=1
    return {'instruction_count':len(instructions), 'span_count':len(spans),
            'source_lines':sum(row['line_end']-row['line']+1 for row in spans),
            'opcode_counts':dict(sorted(Counter(item['opcode'] for item in instructions).items())),
            'op_class_lines':_histogram(spans,'op_class'),
            'ir_op_lines':_histogram(spans,'ir_op'), 'pass_lines':_histogram(spans,'producer'),
            'memory':{'spans':len(memory), 'source_lines':sum(row['line_end']-row['line']+1 for row in memory),
                      'descriptor_spans':len(memory)-unknown,'unknown_descriptor_spans':unknown,
                      'width_spans':dict(sorted(width.items())), 'direction_spans':dict(sorted(direction.items())),
                      'address_class_spans':dict(sorted(address_class.items()))}}


@dataclass
class FunctionView:
    root: Path
    metadata: dict
    options: dict
    sources: tuple
    line_table: LineTable
    replacements: tuple
    _summary: dict | None = field(default=None,init=False,repr=False)
    _instruction_fingerprint: str | None = field(default=None,init=False,repr=False)

    @property
    def symbol(self):return self.metadata['symbol']
    @property
    def start(self):return _address(self.metadata['start'])
    @property
    def end(self):return _address(self.metadata['end'])
    @property
    def path(self):return _inside(self.root,f'funcs/{self.symbol}.c')
    @property
    def spans(self):
        # A caller can inspect one function without retaining every tree span.
        return tuple(row for source in self.sources for row in self.line_table.files[source]
                     if row['function']==self.symbol)
    @property
    def instructions(self):return _instructions(self.spans)
    @property
    def stats(self):
        if self._summary is None:
            spans=self.spans;instructions=_instructions(spans)
            self._summary=_stats(spans,instructions)
            identity=json.dumps(instructions,sort_keys=True,separators=(',',':')).encode()
            self._instruction_fingerprint=hashlib.sha256(identity).hexdigest()
        return self._summary
    @property
    def instruction_fingerprint(self):
        self.stats
        return self._instruction_fingerprint

    def as_dict(self):
        return {'symbol':self.symbol,'start':self.start,'end':self.end,
                'source':str(self.path.relative_to(self.root)), 'metadata':dict(self.metadata),
                'options':dict(self.options),'replacements':list(self.replacements),
                'hand':self.metadata.get('hand',self.options.get('hand')),'stats':self.stats}


class Tree:
    def __init__(self,path,verify=False):
        self.root=_root(path)
        self.manifest=json.loads((self.root/'manifest.json').read_text())
        self.options=self.manifest.get('options',{})
        self.batches=self.manifest.get('batches',[])
        self.replacements=self.manifest.get('replacements',[])
        self.hand_units=self.manifest.get('hand_units',self.manifest.get('validation',{}).get('hand_units',[]))
        self.line_table=LineTable.load(self.root)
        by_symbol=self.line_table.function_sources()
        self.functions=[];symbols=set()
        for row in sorted(self.manifest['functions'],key=lambda item:_address(item['start'])):
            symbol=row['symbol']
            if not re.fullmatch(r'[A-Za-z_][A-Za-z_0-9]*',symbol):raise ValueError('invalid function symbol')
            if symbol in symbols:raise ValueError(f'duplicate function: {symbol}')
            symbols.add(symbol)
            start,end=_address(row['start']),_address(row['end'])
            if start>=end:raise ValueError(f'invalid function range: {symbol}')
            if self.functions and self.functions[-1].end>start:raise ValueError('overlapping function ranges')
            replacements=tuple(entry for entry in self.replacements if entry.get('address') is not None and _address(entry['address'])==start)
            self.functions.append(FunctionView(self.root,dict(row),dict(self.options.get('functions',{}).get(symbol,{})),
                                               tuple(by_symbol.pop(symbol,())),self.line_table,replacements))
        if by_symbol:raise ValueError('line table references functions absent from manifest')
        if self.manifest.get('function_count',len(self.functions))!=len(self.functions):raise ValueError('manifest function count disagrees')
        self.functions=tuple(self.functions)
        self.starts=tuple(function.start for function in self.functions)
        self.by_symbol={function.symbol:function for function in self.functions}
        self.by_start={function.start:function for function in self.functions}
        self.ranges=tuple((function.start,function.end) for function in self.functions)
        self.integrity={'status':'verified','files':validate_sources(self.root,self.manifest)} if verify else {'status':'not_checked'}

    def function_at(self,address):
        index=bisect_right(self.starts,address)-1
        if index<0:return None
        function=self.functions[index]
        return function if address<function.end else None

    def scan(self):
        records=[function.as_dict() for function in self.functions]
        total=_stats([],())
        histograms=('opcode_counts','op_class_lines','ir_op_lines','pass_lines')
        memory_histograms=('width_spans','direction_spans','address_class_spans')
        for record in records:
            stats=record['stats']
            for name in ('instruction_count','span_count','source_lines'):total[name]+=stats[name]
            for name in histograms:
                for key,count in stats[name].items():total[name][key]=total[name].get(key,0)+count
            for name in ('spans','source_lines','descriptor_spans','unknown_descriptor_spans'):total['memory'][name]+=stats['memory'][name]
            for name in memory_histograms:
                for key,count in stats['memory'][name].items():
                    total['memory'][name][key]=total['memory'][name].get(key,0)+count
        return {'schema':1,'tree':str(self.root),'version':self.manifest.get('version'),
                'options_hash':self.manifest.get('options_hash'),'options':self.options,
                'ranges':[list(bounds) for bounds in self.ranges],'batches':self.batches,
                'replacements':self.replacements,'hand_units':self.hand_units,'integrity':self.integrity,
                'statistics_basis':'emitted source spans and distinct guest addresses; not dynamic costs or IR node counts',
                'stats':total,'functions':records}


def _delta(before,after):
    return {key:after.get(key,0)-before.get(key,0) for key in sorted(set(before)|set(after)) if after.get(key,0)!=before.get(key,0)}


def compare(before,after):
    if not isinstance(before,Tree):before=Tree(before)
    if not isinstance(after,Tree):after=Tree(after)
    compiler_changed=before.options.get('compiler_sha256')!=after.options.get('compiler_sha256')
    options_changed=before.manifest.get('options_hash')!=after.manifest.get('options_hash')
    added=sorted(after.by_symbol.keys()-before.by_symbol.keys())
    removed=sorted(before.by_symbol.keys()-after.by_symbol.keys())
    changes=[];identical=[]
    for symbol in sorted(before.by_symbol.keys()&after.by_symbol.keys()):
        left,right=before.by_symbol[symbol],after.by_symbol[symbol]
        old,new=left.stats,right.stats
        source_changed=left.metadata.get('sha256')!=right.metadata.get('sha256')
        guest_changed=(left.metadata['guest_hash']!=right.metadata['guest_hash']
                       if left.metadata.get('guest_hash') is not None and right.metadata.get('guest_hash') is not None else None)
        metadata_changed=left.metadata!=right.metadata or left.options!=right.options or left.replacements!=right.replacements
        stats_changed=old!=new
        if not (source_changed or metadata_changed or stats_changed):identical.append(symbol);continue
        metadata_consistent=(source_changed and guest_changed is False and not stats_changed and left.instruction_fingerprint==right.instruction_fingerprint
                             and (compiler_changed or options_changed))
        changes.append({'symbol':symbol,'source_hash_changed':source_changed,
                        'before_sha256':left.metadata.get('sha256'),'after_sha256':right.metadata.get('sha256'),
                        'guest_hash_changed':guest_changed,'range_changed':(left.start,left.end)!=(right.start,right.end),
                        'function_options_changed':left.options!=right.options,
                        'replacement_metadata_changed':left.replacements!=right.replacements,
                        'hand_metadata_changed':left.metadata.get('hand')!=right.metadata.get('hand'),
                        'compiler_or_options_metadata_consistent':metadata_consistent,
                        'semantic_equality':'unknown' if source_changed or guest_changed else 'source_bytes_unchanged',
                        'opcode_delta':_delta(old['opcode_counts'],new['opcode_counts']),
                        'op_class_line_delta':_delta(old['op_class_lines'],new['op_class_lines']),
                        'ir_op_line_delta':_delta(old['ir_op_lines'],new['ir_op_lines']),
                        'pass_line_delta':_delta(old['pass_lines'],new['pass_lines']),
                        'before_stats':old,'after_stats':new})
    return {'schema':1,'before':str(before.root),'after':str(after.root),'compiler_changed':compiler_changed,
            'options_hash_changed':options_changed,'batches_changed':before.batches!=after.batches,
            'replacements_changed':before.replacements!=after.replacements,'hand_units_changed':before.hand_units!=after.hand_units,
            'added':added,'removed':removed,'identical':identical,'changed':changes,
            'interpretation':'Compiler/options metadata can change source header hashes. Matching guest/op/pass statistics are consistent with that cause, but do not establish semantic equality of changed sources.'}


def list_funcs(path):
    """Compatibility read query: sorted (start, absolute source path) pairs."""
    return [(function.start,str(function.path)) for function in Tree(path).functions]


class TreeIndex:
    """Read-query bridge for tools that formerly indexed generated C comments.

    Operands and direct-call targets are absent from the current line table;
    queries requiring them fail explicitly instead of returning false empties.
    """
    def __init__(self,funcs_dir,cache_dir=None,log=None):
        self.tree=Tree(funcs_dir)
        self.dir=str(self.tree.root/'funcs')
        self.files=[(function.start,str(function.path)) for function in self.tree.functions]
        self.starts=list(self.tree.starts)
        self.path=dict(self.files)
        self.data={f'{function.start:08X}':function.as_dict() for function in self.tree.functions}

    def func_of(self,pc):
        function=self.tree.function_at(pc)
        return function.start if function is not None else None

    def info(self,start):return self.data.get(f'{start:08X}')

    def own(self,start,kinds):
        function=self.tree.by_start.get(start)
        return [item['address'] for item in function.instructions if item['opcode'] in kinds] if function else []

    def insn_text(self,pc):
        function=self.tree.function_at(pc)
        if function:
            for item in function.instructions:
                if item['address']==pc:return item['opcode']
        return None

    def bl_sites(self,start):raise NotImplementedError('direct-call targets are not recorded in this line-table schema')
    def bl_at(self,site):raise NotImplementedError('direct-call targets are not recorded in this line-table schema')
    def callers(self):raise NotImplementedError('direct-call targets are not recorded in this line-table schema')
    def reach(self,seeds):raise NotImplementedError('direct-call targets are not recorded in this line-table schema')


def main(argv=None):
    import argparse
    parser=argparse.ArgumentParser(description=__doc__)
    commands=parser.add_subparsers(dest='command',required=True)
    scan=commands.add_parser('scan');scan.add_argument('--tree',required=True);scan.add_argument('--verify',action='store_true')
    comparison=commands.add_parser('compare');comparison.add_argument('--before',required=True);comparison.add_argument('--after',required=True)
    comparison.add_argument('--verify',action='store_true')
    args=parser.parse_args(argv)
    result=Tree(args.tree,args.verify).scan() if args.command=='scan' else compare(Tree(args.before,args.verify),Tree(args.after,args.verify))
    print(json.dumps(result,sort_keys=True,indent=2))


if __name__=='__main__':main()
