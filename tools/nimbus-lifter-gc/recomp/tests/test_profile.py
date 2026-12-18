# Copyright (c) 2026 The Nimbus Project. All rights reserved.
from recomp.workspace import TOOL_ROOT
import contextlib
import importlib.util
import io
import hashlib
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from recomp.backend.cprint import emit
from recomp.ir.ops import Function, InstructionIR, MemoryAccess, Node, const
from recomp.profile import LineTable, Sample, SourceTables, compare_shares, ingest, parse_location


def span(**changes):
    return {'source':'funcs/func_80001000.c', 'line':9, 'line_end':11,
            'op_class':'memory', 'ir_op':'call', 'producer':'raw',
            'function':'func_80001000', 'symbol':'func_80001000',
            'address':'80001000', 'block':'80001000', 'opcode':'lwz', **changes}


def shards(root,rows,include_functions=True):
    (root/'line_tables').mkdir(exist_ok=True)
    files={}
    grouped={}
    for row in rows:grouped.setdefault(row['source'],[]).append(row)
    for number,(source,spans) in enumerate(grouped.items()):
        relative=f'line_tables/{number}.json'
        data=json.dumps(spans).encode();(root/relative).write_bytes(data)
        files[source]={'path':relative,'sha256':hashlib.sha256(data).hexdigest()}
        if include_functions:files[source]['functions']=sorted({row['function'] for row in spans})
    index={'schema':2,'files':files}
    (root/'lines.json').write_text(json.dumps(index))
    return index


def adapter(name):
    path=TOOL_ROOT/'tools'/'nimbus-profiler'/(name+'.py')
    spec=importlib.util.spec_from_file_location('profile_adapter_'+name,path)
    module=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class ProfileTests(unittest.TestCase):
    def test_emission_covers_every_line_and_nested_operation(self):
        instruction=SimpleNamespace(address=0x80001000, word=0, name='lwz')
        rows=[InstructionIR(instruction, [
            Node('if',(const(1),(
                Node('call',('nimbus_mem_write32',(const(0),const(1))),
                     memory=MemoryAccess(32,'write'),producer='copyrun'),
                Node('write',('cr:0',const(2)),producer='crsplit'),
            ),(Node('return',(),producer='call_lowering'),)),producer='guard'),
            Node('write',('gpr[3]',const(4))),
        ], cost=2, block=0x80001000)]
        fn=Function(SimpleNamespace(symbol='func_80001000',start=0x80001000,end=0x80001004),rows,(),frozenset())
        text,mapping=emit(fn,'profile-test')
        table=LineTable(mapping)
        lines=text.splitlines()
        for number,line in enumerate(lines,1):
            with self.subTest(number=number,text=line):
                row=table.lookup('funcs/func_80001000.c',number)
                self.assertIsNotNone(row)
                self.assertEqual(row['function'],'func_80001000')
        def at(fragment):
            number=next(index for index,line in enumerate(lines,1) if fragment in line)
            return table.lookup('funcs/func_80001000.c',number)
        self.assertEqual((at('nimbus_mem_write32')['op_class'],
                          at('nimbus_mem_write32')['producer']), ('memory','copyrun'))
        self.assertEqual(at('cpu->cr =')['producer'],'crsplit')
        self.assertEqual(at('cpu->gpr[3]')['producer'],'raw')
        self.assertEqual(at('downcount -=')['op_class'],'downcount')
        self.assertEqual(at('nimbus_mem_write32')['address'],'80001000')
        self.assertEqual(at('nimbus_mem_write32')['block'],'80001000')
        self.assertEqual(at('nimbus_mem_write32')['memory'],
                         {'width':32,'direction':'write','address_class':'unknown','signed':False})
        self.assertEqual(at('if (0x1u)')['producer'],'guard')
        self.assertIsNone(table.lookup('funcs/func_80001000.c',len(lines)+1))

    def test_weighted_ingestion_retains_all_dimensions(self):
        table=LineTable([span(),span(line=12,line_end=12,op_class='cr_xer',ir_op='write',producer='crsplit')])
        result=ingest([Sample('/relocated/funcs/func_80001000.c',10,7,'read_helper'),
                       {'source':'funcs/func_80001000.c','line':12,'weight':2},
                       Sample('missing.c',9,3),Sample('func_80001000.c',999,1)],table)
        self.assertEqual(result.total,13)
        self.assertEqual(result.unmapped,4)
        self.assertEqual(result.by_construct,{'memory':7,'cr_xer':2})
        self.assertEqual(result.by_pass,{'raw':7,'crsplit':2})
        self.assertEqual(result.by_pc,{'80001000':9})
        self.assertEqual(result.by_block,{'80001000':9})
        self.assertEqual(result.by_opcode,{'lwz':9})
        self.assertEqual(result.by_helper,{'read_helper':7})
        self.assertEqual(json.loads(json.dumps(result.as_dict()))['total'],13)

    def test_bounds_gaps_and_ambiguous_sources(self):
        table=LineTable([span(source='a/shared.c'),span(source='b/shared.c')])
        self.assertIsNone(table.lookup('shared.c',10))
        self.assertIsNotNone(table.lookup('/relocated/a/shared.c',9))
        self.assertIsNotNone(table.lookup('/relocated/a/shared.c',11))
        self.assertIsNone(table.lookup('/relocated/a/shared.c',8))
        self.assertIsNone(table.lookup('/relocated/a/shared.c',12))
        with self.assertRaisesRegex(ValueError,'overlapping'):LineTable([span(),span(line=11,line_end=12)])
        with self.assertRaisesRegex(ValueError,'invalid'):LineTable([span(line=0)])
        with self.assertRaisesRegex(ValueError,'regenerate'):LineTable([{'address':'80001000','line':9}])
        with self.assertRaisesRegex(ValueError,'weight'):ingest([Sample('x',0,-1)],LineTable([]))

    def test_discovery_and_explicit_table_need_no_source(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)
            (root/'lines.json').write_text(json.dumps([span()]))
            source=root/'funcs'/'func_80001000.c'
            self.assertFalse(source.exists())
            self.assertEqual(SourceTables().lookup(str(source),10)['opcode'],'lwz')
            tables=SourceTables(root)
            self.assertEqual(tables.lookup('/missing/funcs/func_80001000.c',10)['opcode'],'lwz')
            self.assertIsNotNone(tables.table_for('unmapped.c'))

    def test_calibration_boundary_and_missing_bucket(self):
        self.assertTrue(compare_shares({'memory':50,'alu':50},{'memory':51,'alu':49})['passed'])
        result=compare_shares({'memory':50,'alu':50},{'memory':52,'alu':48})
        self.assertFalse(result['passed'])
        self.assertEqual(result['deltas_points']['memory'],2)
        self.assertFalse(compare_shares({'memory':100},{'memory':98,'unknown':2})['passed'])
        with self.assertRaisesRegex(ValueError,'nonempty'):compare_shares({}, {})

    def test_location_parser_accepts_spaces_columns_and_discriminator(self):
        self.assertEqual(parse_location('/a source/file.c:17:9'),('/a source/file.c',17))
        self.assertEqual(parse_location('/a/file.c:17 (discriminator 2)'),('/a/file.c',17))
        self.assertEqual(parse_location('??:0'),('??',0))

    def test_sharded_table_loads_only_requested_source_and_evicts(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)
            first=span();second=span(source='funcs/other.c',function='other',symbol='other')
            index=shards(root,[first,second])
            table=LineTable.load(root,cache_size=1)
            self.assertEqual(table.loaded_sources,())
            self.assertEqual(list(table.files),[first['source'],second['source']])
            self.assertIn(first['source'],table.files)
            self.assertEqual(table.function_sources(),{'func_80001000':[first['source']],'other':[second['source']]})
            self.assertEqual(table.loaded_sources,())
            self.assertEqual(table.lookup('/relocated/'+first['source'],10)['opcode'],'lwz')
            self.assertEqual(table.loaded_sources,(first['source'],))
            self.assertEqual(table.lookup(second['source'],10)['function'],'other')
            self.assertEqual(table.loaded_sources,(second['source'],))
            (root/index['files'][first['source']]['path']).unlink()
            with self.assertRaises(FileNotFoundError):table.lookup(first['source'],10)
            self.assertEqual(table.lookup(second['source'],10)['function'],'other')

    def test_shard_hash_source_and_function_metadata_are_checked(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);index=shards(root,[span()])
            descriptor=index['files'][span()['source']]
            path=root/descriptor['path']
            path.write_bytes(path.read_bytes()+b' ')
            with self.assertRaisesRegex(ValueError,'integrity mismatch'):LineTable.load(root).lookup(span()['source'],10)
            index=shards(root,[span()]);descriptor=index['files'][span()['source']]
            descriptor['functions']=['wrong-function'];(root/'lines.json').write_text(json.dumps(index))
            with self.assertRaisesRegex(ValueError,'function metadata disagrees'):LineTable.load(root).lookup(span()['source'],10)
            descriptor['path']='../escape.json';(root/'lines.json').write_text(json.dumps(index))
            with self.assertRaisesRegex(ValueError,'escapes tree'):LineTable.load(root)
            index=shards(root,[span()]);descriptor=index['files'][span()['source']]
            data=json.dumps([span(source='funcs/unexpected.c')]).encode()
            (root/descriptor['path']).write_bytes(data);descriptor['sha256']=hashlib.sha256(data).hexdigest()
            (root/'lines.json').write_text(json.dumps(index))
            with self.assertRaisesRegex(ValueError,'another source'):LineTable.load(root).lookup(span()['source'],10)

    def test_shard_iterator_and_old_index_without_functions(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)
            shards(root,[span(),span(source='funcs/other.c',function='other')],include_functions=False)
            table=LineTable.load(root,cache_size=1)
            self.assertEqual(set(table.function_sources()),{'func_80001000','other'})
            self.assertEqual(len(list(table.iter_spans())),2)
            self.assertEqual(len(table.loaded_sources),1)
            tables=SourceTables(root)
            self.assertEqual(tables.lookup('/missing/'+span()['source'],10)['opcode'],'lwz')

    def test_discovery_shares_one_lazy_table_between_source_directories(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)
            shards(root,[span(source='a/first.c'),span(source='b/second.c')])
            tables=SourceTables()
            first=tables.table_for(str(root/'a/first.c'))
            second=tables.table_for(str(root/'b/second.c'))
            self.assertIs(first,second)
            self.assertEqual(first.loaded_sources,())

    def test_construct_adapter_uses_table_without_source(self):
        module=adapter('construct_cost')
        with tempfile.TemporaryDirectory() as temporary:
            table=Path(temporary)/'lines.json';table.write_text(json.dumps([span()]))
            outputs=[
                '7 1001 fake.so\n',
                'PERF_RECORD_MMAP fake.so r-xp [0x1000(0x1000) @ 0x0\n',
                'LOAD 0x0 0x0 0x0 0x1000 0x1000 R E 0x1000\n',
                '/nonexistent/funcs/func_80001000.c:9:4\n\n',
            ]
            stdout=io.StringIO()
            with patch.object(module.subprocess,'run',side_effect=[SimpleNamespace(stdout=value) for value in outputs]), \
                 patch.object(module.sys,'argv',['construct_cost.py','perf.data','fake.so','--line-table',str(table)]), \
                 patch('builtins.open',side_effect=AssertionError('generated source must not be opened')), \
                 contextlib.redirect_stdout(stdout):
                module.main()
            self.assertIn('memory',stdout.getvalue())
            self.assertIn('by producing pass: raw 100.00%',stdout.getvalue())

    def test_opcode_adapter_uses_table_and_keeps_legacy_fallback(self):
        module=adapter('cost_by_construct')
        self.assertEqual(module.legacy_op(['// 80001000: lwz r3,0(r4)','value;'],2),'lwz')
        self.assertIsNone(module.legacy_op(['/* Nimbus 0.1 */','// 80001000: lwz'],2))
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);table=root/'lines.json';table.write_text(json.dumps([span()]))
            symoff=root/'samples.txt';symoff.write_text('7 func_80001000+0x1\n')
            outputs=['00000100 T func_80001000\n','0x101\n/missing/helper.h:1\n/missing/funcs/func_80001000.c:9\n']
            stdout=io.StringIO()
            with patch.object(module.subprocess,'run',side_effect=[SimpleNamespace(stdout=value) for value in outputs]), \
                 patch.object(module.sys,'argv',['cost_by_construct.py',str(symoff),'fake.so','--line-table',str(table)]), \
                 contextlib.redirect_stdout(stdout):
                module.main()
            self.assertIn('by producing pass',stdout.getvalue())
            self.assertIn('100.00%',stdout.getvalue())
            self.assertIn('lwz',stdout.getvalue())
            self.assertIn('/missing/helper.h:1',stdout.getvalue())


if __name__=='__main__':unittest.main()
