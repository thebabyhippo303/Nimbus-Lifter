# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Structured attribution for Nimbus's lines.json and symbolized weighted samples.

Line spans are inclusive, nonoverlapping, and relative to each emitted source
file. Source text and instruction comments are never needed for attribution.
"""
from bisect import bisect_right
from collections import Counter, OrderedDict
from collections.abc import Mapping
from dataclasses import dataclass, field
import json
import hashlib
import re
from pathlib import Path, PurePosixPath

from .ir.ops import Expr, Type, Value


def parse_location(location):
    """Decode LLVM's file:line[:column] form, including spaces in file names."""
    match=re.match(r'^(.+?):([0-9]+)(?::[0-9]+)?(?:\s+\(.*\))?$', location.strip())
    return (match[1], int(match[2])) if match else (location, 0)


def _slot_class(slot):
    if slot.startswith(('cr', 'xer')):return 'cr_xer'
    if slot.startswith(('fpr', 'ps1', 'fpscr')):return 'fp_ps'
    if slot in ('lr', 'ctr'):return 'dispatch'
    if slot == 'downcount':return 'downcount'
    if slot == 'pc':return 'branch'
    return 'state'


def _expr_class(value):
    if isinstance(value, Value):return 'fp_ps' if value.type in (Type.F32, Type.F64) else 'state'
    if not isinstance(value, Expr):return 'state'
    if value.type in (Type.F32, Type.F64):return 'fp_ps'
    if value.op in ('state', 'array_state'):return _slot_class(value.args[0])
    if value.op == 'helper':return _helper_class(value.args[0])
    if value.op not in ('constant', 'cast', 'address'):return 'alu'
    if value.op in ('cast', 'address'):return _expr_class(value.args[0])
    return 'state'


def _helper_class(name):
    if name == 'nimbus_ppc_fallback_instruction':return 'system'
    if name.startswith(('nimbus_mem_read', 'nimbus_mem_write', 'nimbus_ppc_mem_',
                        'nimbus_ppc_psq_', 'nimbus_ppc_dcb')):return 'memory'
    if name.startswith(('nimbus_call', 'nimbus_lookup', 'nimbus_depth')):return 'dispatch'
    if name.startswith(('nimbus_ppc_f', 'nimbus_ppc_ps', 'nimbus_f', 'nimbus_ps')):return 'fp_ps'
    if any(part in name for part in ('cr_', 'xer_', 'overflow', 'carry')):return 'cr_xer'
    return 'system'


def node_class(node):
    """Classify typed operations, without examining emitted C or guest comments."""
    if node.memory:return 'memory'
    if node.op == 'call':return _helper_class(node.args[0])
    if node.op in ('write', 'array_write'):return _slot_class(node.args[0])
    if node.op == 'let':return _expr_class(node.args[0])
    if node.op == 'allocate' and node.result:return _expr_class(node.result)
    if node.op in ('if', 'jump', 'resume', 'return', 'observe_indirect'):return 'branch'
    return 'state'


def guest_class(op):
    """Guest-instruction grouping, separately from emitted-operation costs."""
    if op.startswith(('lb', 'lh', 'lw', 'st', 'lmw', 'lfs', 'lfd', 'psq_', 'dcb', 'icbi')):return 'memory'
    if op.startswith(('cmp', 'cr', 'mfcr', 'mtcrf', 'mcr')):return 'compare/CR'
    if op.startswith('b'):return 'branch/call'
    if op.startswith(('f', 'ps_', 'mffs', 'mtfs')):return 'float/paired'
    if op.startswith(('mf', 'mt', 'sc', 'rfi', 'isync', 'sync', 'eieio')):return 'spr/system'
    return 'integer'


def _path(source):
    return str(PurePosixPath(str(source).replace('\\', '/')))


class _SourceFiles(Mapping):
    """The index's source keys; reading a value loads only its source shard."""
    def __init__(self,table):self.table=table
    def __iter__(self):return iter(self.table._descriptors)
    def __len__(self):return len(self.table._descriptors)
    def __contains__(self,key):return key in self.table._descriptors
    def __getitem__(self,key):return self.table._load_source(key)[0]


class LineTable:
    REQUIRED=frozenset(('source','line','line_end','op_class','ir_op','producer','function','symbol'))

    def __init__(self, rows, *, _copy_rows=True):
        self.schema=1
        self.files={}
        for original in rows:
            row=dict(original) if _copy_rows else original
            if not self.REQUIRED.issubset(row):
                raise ValueError('line table lacks structured spans; regenerate this Nimbus tree')
            if not isinstance(row['line'], int) or not isinstance(row['line_end'], int) or not 0 < row['line'] <= row['line_end']:
                raise ValueError('invalid line-table span')
            source=_path(row['source'])
            self.files.setdefault(source, []).append(row)
        self.starts={}
        self.source_functions={}
        for source, spans in self.files.items():
            self.starts[source]=self._validate_spans(source,spans)
            self.source_functions[source]=tuple(sorted({row['function'] for row in spans}))
        self._index_names()

    @staticmethod
    def _validate_spans(source,spans):
        spans.sort(key=lambda row: row['line'])
        if any(left['line_end'] >= right['line'] for left, right in zip(spans, spans[1:])):
            raise ValueError(f'overlapping line-table spans for {source}')
        return [row['line'] for row in spans]

    def _index_names(self):
        self._basenames={}
        for source in self.files:self._basenames.setdefault(PurePosixPath(source).name,[]).append(source)

    @classmethod
    def _from_index(cls,data,root,cache_size):
        if not isinstance(cache_size,int) or cache_size<1:raise ValueError('line-table cache size must be positive')
        if not isinstance(data['files'],dict):raise ValueError('line-table index files must be an object')
        table=cls.__new__(cls)
        table.schema=2;table.root=root.resolve();table.cache_size=cache_size
        table._descriptors={};table._cache=OrderedDict();table.source_functions={}
        for source,descriptor in data['files'].items():
            source=_path(source)
            if source in table._descriptors:raise ValueError('duplicate normalized line-table source')
            if not isinstance(descriptor,dict) or not {'path','sha256'}.issubset(descriptor):
                raise ValueError('line-table shard needs path and sha256')
            relative=Path(descriptor['path'])
            target=(table.root/relative).resolve()
            if relative.is_absolute() or '..' in relative.parts or not target.is_relative_to(table.root):
                raise ValueError('line-table shard path escapes tree')
            if not isinstance(descriptor['sha256'],str) or not re.fullmatch(r'[0-9a-fA-F]{64}',descriptor['sha256']):
                raise ValueError('invalid line-table shard sha256')
            table._descriptors[source]={**descriptor,'path':target}
            functions=descriptor.get('functions')
            if functions is not None:
                if not isinstance(functions,list) or not all(isinstance(function,str) for function in functions):
                    raise ValueError('invalid line-table shard functions')
                table.source_functions[source]=tuple(sorted(set(functions)))
        table.files=_SourceFiles(table)
        table._index_names()
        return table

    def _load_source(self,source):
        if self.schema==1:return self.files[source],self.starts[source]
        if source in self._cache:
            self._cache.move_to_end(source);return self._cache[source]
        descriptor=self._descriptors[source]
        raw=descriptor['path'].read_bytes()
        if hashlib.sha256(raw).hexdigest()!=descriptor['sha256'].lower():
            raise ValueError(f'line-table shard integrity mismatch: {source}')
        rows=json.loads(raw)
        del raw
        if not isinstance(rows,list):raise ValueError('line-table source shard must be a row list')
        shard=LineTable(rows,_copy_rows=False)
        if set(shard.files)-{source}:raise ValueError(f'line-table shard contains another source: {source}')
        spans=shard.files.get(source,[]);starts=shard.starts.get(source,[])
        actual=tuple(sorted({row['function'] for row in spans}))
        if source in self.source_functions and actual!=self.source_functions[source]:
            raise ValueError(f'line-table shard function metadata disagrees: {source}')
        self.source_functions[source]=actual
        self._cache[source]=(spans,starts)
        if len(self._cache)>self.cache_size:self._cache.popitem(last=False)
        return spans,starts

    @classmethod
    def load(cls, path, cache_size=8):
        path=Path(path)
        if path.is_dir():path=path/'lines.json'
        data=json.loads(path.read_text())
        if isinstance(data,dict) and data.get('schema')==2 and 'files' in data:
            return cls._from_index(data,path.parent,cache_size)
        return cls(data['spans'] if isinstance(data, dict) else data)

    def iter_files(self):
        """Yield (source, spans) one source at a time, with bounded shard cache."""
        for source in self.files:yield source,self.files[source]

    def iter_spans(self):
        for _,spans in self.iter_files():yield from spans

    def function_sources(self):
        """Return compact function->source associations, reading old indexes as needed."""
        functions={}
        for source in self.files:
            if source not in self.source_functions:self._load_source(source)
            for function in self.source_functions[source]:functions.setdefault(function,[]).append(source)
        return functions

    @property
    def loaded_sources(self):
        return tuple(self._cache) if self.schema==2 else tuple(self.files)

    def source_key(self, source):
        source=_path(source)
        if source in self.files:return source
        # Absolute DWARF paths can refer to a relocated build tree. Require a
        # unique suffix so same-named sources cannot silently be conflated.
        candidates=self._basenames.get(PurePosixPath(source).name,())
        matches=[name for name in candidates if source.endswith('/'+name)]
        if not matches:
            matches=candidates
        return matches[0] if len(matches)==1 else None

    def lookup(self, source, line):
        key=self.source_key(source)
        if key is None:return None
        spans,starts=self._load_source(key)
        index=bisect_right(starts, line)-1
        if index < 0:return None
        row=spans[index]
        return row if line <= row['line_end'] else None


class SourceTables:
    """Discover a tree's line table once; an explicit table supports relocation.

    A discovered table is authoritative even if a particular line has no span.
    Adapters may use their legacy reader only when ``table_for`` returns None.
    """
    def __init__(self, path=None):
        self.explicit=LineTable.load(path) if path else None
        self.cache={}
        self.tables={}

    def table_for(self, source):
        if self.explicit is not None:return self.explicit
        parent=Path(source).parent
        if parent not in self.cache:
            table=None
            for directory in (parent, *parent.parents):
                candidate=directory/'lines.json'
                if candidate.is_file():
                    candidate=candidate.resolve()
                    if candidate not in self.tables:self.tables[candidate]=LineTable.load(candidate)
                    table=self.tables[candidate];break
            self.cache[parent]=table
        return self.cache[parent]

    def lookup(self, source, line):
        table=self.table_for(source)
        return table.lookup(source, line) if table is not None else None


@dataclass(frozen=True)
class Sample:
    source: str
    line: int
    weight: int = 1
    helper: str | None = None


@dataclass
class Profile:
    total: int = 0
    unmapped: int = 0
    by_construct: Counter = field(default_factory=Counter)
    by_ir_op: Counter = field(default_factory=Counter)
    by_pass: Counter = field(default_factory=Counter)
    by_opcode: Counter = field(default_factory=Counter)
    by_function: Counter = field(default_factory=Counter)
    by_block: Counter = field(default_factory=Counter)
    by_pc: Counter = field(default_factory=Counter)
    by_helper: Counter = field(default_factory=Counter)

    def as_dict(self):
        return {'total':self.total, 'unmapped':self.unmapped, **{
            name:dict(getattr(self, name)) for name in (
                'by_construct', 'by_ir_op', 'by_pass', 'by_opcode', 'by_function',
                'by_block', 'by_pc', 'by_helper')}}


def ingest(samples, table):
    """Attribute Sample objects or JSON-compatible sample dictionaries.

    Use the outermost generated-file frame for source/line, retaining an
    innermost inlined helper as optional metadata. Weights are sample counts.
    """
    result=Profile()
    for sample in samples:
        if isinstance(sample, dict):sample=Sample(**sample)
        if not isinstance(sample.weight, int) or sample.weight < 0:raise ValueError('sample weight must be a nonnegative integer')
        if not isinstance(sample.line, int) or sample.line < 0:raise ValueError('sample line must be a nonnegative integer')
        result.total+=sample.weight
        row=table.lookup(sample.source, sample.line)
        if row is None:
            result.unmapped+=sample.weight;continue
        for counter, key in (('by_construct','op_class'), ('by_ir_op','ir_op'), ('by_pass','producer'),
                             ('by_opcode','opcode'), ('by_function','function'), ('by_block','block'), ('by_pc','address')):
            if row.get(key) is not None:getattr(result, counter)[row[key]]+=sample.weight
        if sample.helper:result.by_helper[sample.helper]+=sample.weight
    return result


def compare_shares(actual, reference, tolerance=1.0):
    """Compare count histograms in percentage points, with an inclusive limit.

    Both inputs must use the same construct vocabulary and sample population.
    This reports calibration evidence; it does not manufacture a legacy table.
    """
    if tolerance < 0:raise ValueError('tolerance must be nonnegative')
    if any(value < 0 for value in (*actual.values(), *reference.values())):raise ValueError('negative histogram count')
    totals=(sum(actual.values()), sum(reference.values()))
    if not all(totals):raise ValueError('calibration requires nonempty histograms')
    deltas={key:abs(100*actual.get(key,0)/totals[0]-100*reference.get(key,0)/totals[1])
            for key in sorted(set(actual)|set(reference))}
    return {'passed':all(delta <= tolerance for delta in deltas.values()),
            'tolerance_points':tolerance, 'deltas_points':deltas}


def main(argv=None):
    import argparse
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--line-table', required=True)
    parser.add_argument('--samples', required=True, help='JSONL: source, line, weight (optional), helper (optional)')
    args=parser.parse_args(argv)
    with open(args.samples) as source:
        result=ingest((json.loads(line) for line in source if line.strip()), LineTable.load(args.line_table))
    print(json.dumps(result.as_dict(), sort_keys=True, indent=2))


if __name__ == '__main__':main()
