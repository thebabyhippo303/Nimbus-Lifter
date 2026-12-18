# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import contextlib
import hashlib
import io
import json
from pathlib import Path
import tempfile
import unittest

from recomp.tree import Tree, TreeIndex, compare, list_funcs, main, validate_sources


def digest(data):return hashlib.sha256(data).hexdigest()


def fixture(root):
    root.mkdir();(root/'funcs').mkdir();(root/'unity').mkdir()
    names=('func_80001000','func_80001020')
    functions=[];spans=[]
    for index,name in enumerate(names):
        start=0x80001000+index*0x20
        data=(f'/* own fixture {name} */\n'+';\n'*6).encode()
        (root/'funcs'/(name+'.c')).write_bytes(data)
        functions.append({'symbol':name,'start':start,'end':start+(8 if index==0 else 4),
                          'sha256':digest(data),'guest_hash':'guest-'+name,'mutable':False,'hand':None})
    def row(line,end,**changes):
        return {'source':'funcs/'+names[0]+'.c','function':names[0],'symbol':names[0],
                'line':line,'line_end':end,'address':'80001000','block':'80001000','opcode':'lwz',
                'ir_op':'call','op_class':'memory','producer':'raw','memory':None,**changes}
    spans=[row(1,2,address=None,opcode=None,block=None,ir_op='bookkeeping',op_class='bookkeeping'),
           row(3,3,ir_op='entry',op_class='dispatch'),
           row(4,5,memory={'width':32,'direction':'read','address_class':'unknown','signed':False}),
           row(6,6,ir_op='let',op_class='alu'),
           row(7,7,address='80001004',opcode='addi',ir_op='write',op_class='state',producer='constfold'),
           row(1,2,source='funcs/'+names[1]+'.c',function=names[1],symbol=names[1],
               address='80001020',block='80001020',opcode='bclr',ir_op='return',op_class='branch')]
    unity=b'/* own batch fixture */\n'
    (root/'unity'/'batch.c').write_bytes(unity)
    manifest={'schema':1,'version':'test','function_count':2,'functions':functions,
              'options_hash':'options-a','options':{'compiler_sha256':'compiler-a','functions':{
                  names[0]:{'passes':['constfold'],'hand':None},names[1]:{'passes':[],'hand':None}}},
              'batches':[{'file':'batch.c','functions':list(names)}],
              'replacements':[{'address':'80001020','kind':'matched','wrapper':'own_wrapper',
                               'default_enabled':True,'has_calls':False,'cycle_rule':None,'provenance':None}],
              'validation':{'hand_units':[]},'support_sha256':{'unity/batch.c':digest(unity)}}
    save(root,manifest,spans)
    return manifest,spans


def save(root,manifest,spans):
    (root/'manifest.json').write_text(json.dumps(manifest))
    (root/'lines.json').write_text(json.dumps(spans))


def shard_fixture(root,spans):
    (root/'line_tables').mkdir()
    grouped={};files={}
    for span in spans:grouped.setdefault(span['source'],[]).append(span)
    for number,(source,rows) in enumerate(grouped.items()):
        data=json.dumps(rows).encode();relative=f'line_tables/{number}.json'
        (root/relative).write_bytes(data)
        files[source]={'path':relative,'sha256':digest(data),'functions':sorted({row['function'] for row in rows})}
    (root/'lines.json').write_text(json.dumps({'schema':2,'files':files}))


class TreeTests(unittest.TestCase):
    def test_read_queries_deduplicate_opcode_and_describe_memory(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)/'tree';fixture(root)
            tree=Tree(root,verify=True)
            report=tree.scan()
            self.assertEqual(tree.ranges,((0x80001000,0x80001008),(0x80001020,0x80001024)))
            self.assertEqual(report['stats']['opcode_counts'],{'lwz':1,'addi':1,'bclr':1})
            self.assertEqual(report['stats']['instruction_count'],3)
            self.assertEqual(report['stats']['memory']['source_lines'],2)
            self.assertEqual(report['stats']['memory']['width_spans'],{'32':1})
            self.assertEqual(report['stats']['memory']['direction_spans'],{'read':1})
            self.assertEqual(report['stats']['pass_lines']['constfold'],1)
            self.assertEqual(report['integrity'],{'status':'verified','files':3})
            self.assertEqual(tree.functions[1].replacements[0]['cycle_rule'],None)
            self.assertIsNone(tree.functions[0].as_dict()['hand'])
            self.assertEqual(tree.function_at(0x80001004).symbol,'func_80001000')
            self.assertIsNone(tree.function_at(0x80001008))
            self.assertIsNone(tree.function_at(0x80001024))
            self.assertIsNone(tree.function_at(0x80000FFC))
            self.assertEqual(len(list_funcs(root/'funcs')),2)
            index=TreeIndex(root/'funcs')
            self.assertEqual(index.func_of(0x80001023),0x80001020)
            self.assertEqual(index.insn_text(0x80001004),'addi')
            self.assertEqual(index.own(0x80001000,{'lwz'}),[0x80001000])
            with self.assertRaisesRegex(NotImplementedError,'targets'):index.bl_sites(0x80001000)

    def test_no_source_read_is_needed_without_integrity_check(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)/'tree';fixture(root)
            for path in (root/'funcs').iterdir():path.unlink()
            self.assertEqual(Tree(root).scan()['stats']['instruction_count'],3)
            with self.assertRaises(FileNotFoundError):Tree(root,verify=True)

    def test_sharded_tree_keeps_compact_statistics_and_bounded_row_cache(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)/'tree';manifest,spans=fixture(root)
            original=manifest['functions'][1]
            for index in range(20):
                start=0x80001100+32*index;symbol=f'func_{start:08X}'
                manifest['functions'].append({**original,'symbol':symbol,'start':start,'end':start+4})
                spans.append({**spans[-1],'source':f'funcs/{symbol}.c','function':symbol,'symbol':symbol,
                              'address':f'{start:08X}','block':f'{start:08X}'})
            manifest['function_count']=len(manifest['functions']);save(root,manifest,spans)
            shard_fixture(root,spans)
            tree=Tree(root)
            self.assertEqual(tree.line_table.loaded_sources,())
            first=tree.functions[0]
            self.assertEqual(first.stats['instruction_count'],2)
            self.assertEqual(len(tree.line_table.loaded_sources),1)
            report=tree.scan()
            self.assertEqual(report['stats']['instruction_count'],23)
            self.assertEqual(report['stats']['opcode_counts'],{'addi':1,'bclr':21,'lwz':1})
            self.assertLessEqual(len(tree.line_table.loaded_sources),8)
            self.assertNotIn('spans',first.__dict__)
            self.assertEqual(len(first.instruction_fingerprint),64)
            for path in (root/'line_tables').iterdir():path.unlink()
            # A second report reuses compact summaries, not retained row lists.
            self.assertEqual(tree.scan()['stats'],report['stats'])
            with self.assertRaises(FileNotFoundError):first.instructions

    def test_integrity_failure_and_path_escape(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)/'tree';manifest,spans=fixture(root)
            source=root/'funcs'/'func_80001000.c';source.write_bytes(b'changed')
            with self.assertRaisesRegex(ValueError,'integrity mismatch'):validate_sources(root)
            manifest['functions'][0]['sha256']=digest(b'changed')
            manifest['support_sha256']={'../outside.c':'unused'}
            save(root,manifest,spans)
            with self.assertRaisesRegex(ValueError,'unsafe tree path'):Tree(root,verify=True)

    def test_compiler_header_changes_remain_semantically_unknown(self):
        with tempfile.TemporaryDirectory() as temporary:
            before=Path(temporary)/'before';after=Path(temporary)/'after'
            fixture(before);manifest,spans=fixture(after)
            manifest['options_hash']='options-b';manifest['options']['compiler_sha256']='compiler-b'
            source=after/'funcs'/'func_80001000.c';source.write_bytes(b'/* changed compiler header */\n;\n')
            manifest['functions'][0]['sha256']=digest(source.read_bytes())
            save(after,manifest,spans)
            result=compare(before,after)
            self.assertTrue(result['compiler_changed'])
            self.assertTrue(result['options_hash_changed'])
            change=result['changed'][0]
            self.assertTrue(change['compiler_or_options_metadata_consistent'])
            self.assertEqual(change['semantic_equality'],'unknown')
            self.assertEqual(change['opcode_delta'],{})
            self.assertEqual(result['identical'],['func_80001020'])

    def test_opcode_pass_and_guest_changes_are_reported(self):
        with tempfile.TemporaryDirectory() as temporary:
            before=Path(temporary)/'before';after=Path(temporary)/'after'
            fixture(before);manifest,spans=fixture(after)
            for span in spans:
                if span['address']=='80001000':span['opcode']='stw';span['producer']='memory_lowering'
            manifest['functions'][0]['guest_hash']='different-guest'
            manifest['functions'][0]['sha256']='different-source'
            manifest['functions'][0]['hand']={'source':'hand/own.c','sha256':'own-hash'}
            save(after,manifest,spans)
            change=compare(before,after)['changed'][0]
            self.assertEqual(change['opcode_delta'],{'lwz':-1,'stw':1})
            self.assertEqual(change['pass_line_delta'],{'raw':-4,'memory_lowering':4})
            self.assertTrue(change['guest_hash_changed'])
            self.assertTrue(change['hand_metadata_changed'])
            self.assertFalse(change['compiler_or_options_metadata_consistent'])
            self.assertEqual(change['semantic_equality'],'unknown')

    def test_missing_memory_and_guest_metadata_stay_unknown(self):
        with tempfile.TemporaryDirectory() as temporary:
            before=Path(temporary)/'before';after=Path(temporary)/'after'
            fixture(before);manifest,spans=fixture(after)
            for span in spans:span['memory']=None
            manifest['functions'][0]['guest_hash']=None
            manifest['functions'][0]['sha256']='changed'
            manifest['options_hash']='changed-options'
            save(after,manifest,spans)
            tree=Tree(after)
            self.assertEqual(tree.scan()['stats']['memory']['unknown_descriptor_spans'],1)
            change=compare(before,tree)['changed'][0]
            self.assertIsNone(change['guest_hash_changed'])
            self.assertFalse(change['compiler_or_options_metadata_consistent'])

    def test_cli_json_and_malformed_metadata(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)/'tree';manifest,spans=fixture(root)
            output=io.StringIO()
            with contextlib.redirect_stdout(output):main(['scan','--tree',str(root),'--verify'])
            self.assertEqual(json.loads(output.getvalue())['stats']['instruction_count'],3)
            output=io.StringIO()
            with contextlib.redirect_stdout(output):main(['compare','--before',str(root),'--after',str(root)])
            self.assertEqual(json.loads(output.getvalue())['changed'],[])
            spans.append({**spans[0],'function':'missing','source':'funcs/missing.c'})
            save(root,manifest,spans)
            with self.assertRaisesRegex(ValueError,'absent from manifest'):Tree(root)


if __name__=='__main__':unittest.main()
