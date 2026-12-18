# Copyright (c) 2026 The Nimbus Project. All rights reserved.
from recomp.workspace import SOURCE_ROOT
import importlib.util
import hashlib
import json
from pathlib import Path
import tempfile
import unittest
from collections import OrderedDict


_ADAPTER_PATH=SOURCE_ROOT/'tools/nimbus-codegen/regalloc_nimbus.py'
_SPEC=importlib.util.spec_from_file_location('nimbus_regalloc_audit',_ADAPTER_PATH)
audit_module=importlib.util.module_from_spec(_SPEC)
_SPEC.loader.exec_module(audit_module)


def sha(data):return hashlib.sha256(data).hexdigest()


class NimbusRegallocAdapterTests(unittest.TestCase):
    symbol='func_80001000'
    options={'version':'fixture','candidate_passes':['promote'],
             'functions':{'func_80001000':{'mutable':False,'candidate_passes':['promote']}}}
    options_hash=sha(json.dumps(options,sort_keys=True,separators=(',',':')).encode())

    def source(self,promoted):
        init='    u32 n_gpr_3 = cpu->gpr[3];\n' if promoted else ''
        update='        n_gpr_3 = n_gpr_3 + 1;\n' if promoted else \
               '        cpu->gpr[3] = cpu->gpr[3] + 1;\n'
        flush='        cpu->gpr[3] = n_gpr_3;\n' if promoted else ''
        return (f'/* Nimbus fixture; options {self.options_hash}. Independently emitted from guest instructions. */\n'
                '#include "../generated.h"\n'
                f'void {self.symbol}(NimbusCPU *cpu) {{\n'
                +init+
                '    switch (cpu->pc) {\n'
                '        case 0x80001000u: goto n_80001000;\n'
                '        case 0x80001004u: goto n_80001004;\n'
                '        default: return;\n'
                '    }\n'
                '    n_80001000: {\n'
                '        /* @nimbus pc=80001000 word=38630001 op=addi */\n'
                +update+
                '    }\n'
                '    n_80001004: {\n'
                '        /* @nimbus pc=80001004 word=4E800020 op=bclr */\n'
                +flush+
                '        return;\n'
                '    }\n'
                'cpu->pc = 0x80001008u;\n'
                'return;\n'
                '}\n')

    def test_raw_nimbus_gpr_body_is_nonvacuously_transformed(self):
        source=self.source(False).encode()
        details=audit_module.analyze_function_source(
            source,self.symbol,self.options_hash,
            {'symbol':self.symbol,'start':0x80001000,'end':0x80001008},())
        self.assertEqual(details['instruction_count'],2)
        self.assertTrue(details['eligible'])
        self.assertTrue(details['remaining_transform'])

    def test_historical_header_remains_accepted_for_old_audits(self):
        source=self.source(False).replace('NimbusCPU *cpu','CPUState *cpu').encode()
        details=audit_module.analyze_function_source(
            source,self.symbol,self.options_hash,
            {'symbol':self.symbol,'start':0x80001000,'end':0x80001008},())
        self.assertEqual(details['instruction_count'],2)

    def test_canonical_helpers_normalize_only_inside_analysis(self):
        self.assertEqual(
            audit_module._normalize_line('    nimbus_ppc_fadds(cpu, 3u, 4u, 5u);'),
            '    ppc_fadds(ctx, 3, 4, 5);')
        self.assertEqual(
            audit_module._normalize_line('    nimbus_mem_read32(cpu, 0x20u);'),
            '    mem_read32(ctx, 0x20u);')

    def test_manifest_attributed_promote_transfers_are_not_counted_as_remaining(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)/'candidate';(root/'funcs').mkdir(parents=True)
            (root/'line_tables').mkdir()
            source=self.source(True).encode();path=root/'funcs'/(self.symbol+'.c')
            path.write_bytes(source);lines=source.decode().splitlines()
            promoted=[index+1 for index,line in enumerate(lines)
                      if 'u32 n_gpr_3 = cpu->gpr[3];' in line or 'cpu->gpr[3] = n_gpr_3;' in line]
            spans=[{'source':f'funcs/{self.symbol}.c','function':self.symbol,
                    'line':number,'line_end':number,
                    'ir_op':('local_init' if 'u32 n_gpr_3 =' in lines[number-1]
                             else 'state_flush' if number in promoted else 'bookkeeping'),
                    'producer':'promote' if number in promoted else 'raw'}
                   for number in range(1,len(lines)+1)]
            shard=(json.dumps(spans,separators=(',',':'))+'\n').encode()
            shard_rel=f'line_tables/{self.symbol}.json'
            (root/shard_rel).write_bytes(shard)
            line_index={'schema':2,'files':{f'funcs/{self.symbol}.c':{
                'path':shard_rel,'sha256':sha(shard),'functions':[self.symbol]}}}
            line_bytes=(json.dumps(line_index,separators=(',',':'))+'\n').encode()
            (root/'lines.json').write_bytes(line_bytes)
            manifest={'schema':1,'options_hash':self.options_hash,'options':self.options,
                      'function_count':1,'functions':[{'symbol':self.symbol,'start':0x80001000,
                          'end':0x80001008,'sha256':sha(source),'mutable':False}],
                      'validation':{'candidate_passes':['promote']},
                      'support_sha256':{'lines.json':sha(line_bytes),shard_rel:sha(shard)}}
            manifest_bytes=json.dumps(manifest).encode()
            (root/'manifest.json').write_bytes(manifest_bytes)
            promotion_report={'role':'NIMBUS_MODULE_IR_PROMOTION_INSPECTION','pass':True,
                              'remaining_changes':0,'manifest_sha256':sha(manifest_bytes),
                              'options_hash':self.options_hash,'function_count':1,'recognized':1,
                              'functions':{self.symbol:{'recognized':True,'source_sha256':sha(source),
                                  'recorded_promote_enabled':True,'promoted_slots':['gpr[3]']}}}

            report=audit_module.audit_tree(root,promotion_report)

            self.assertTrue(report['complete'])
            self.assertEqual(report['recognized_count'],1)
            self.assertEqual(report['remaining_transform_count'],0)
            self.assertTrue(report['pass'])
            self.assertEqual(report['functions'][self.symbol]['promote_transfer_lines_masked'],len(promoted))

    def test_unsupported_promote_gpr_write_is_fail_closed(self):
        source=self.source(True).replace('cpu->gpr[3] = n_gpr_3;',
                                         'cpu->gpr[3] = n_gpr_3 + 1;').encode()
        with self.assertRaisesRegex(ValueError,'unsupported form'):
            audit_module.parse_function_source(
                source,self.symbol,self.options_hash,
                {'symbol':self.symbol,'start':0x80001000,'end':0x80001008},
                {index+1 for index,line in enumerate(source.decode().splitlines())
                 if 'cpu->gpr[3] = n_gpr_3 + 1;' in line})

    def test_promote_tagged_cpu_gpr_alias_node_is_not_masked(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);(root/'line_tables').mkdir()
            source=self.source(True).replace(
                '        n_gpr_3 = n_gpr_3 + 1;\n',
                '        cpu->gpr[4] = cpu->gpr[4] + 1;\n'
                '        n_gpr_3 = n_gpr_3 + 1;\n').encode()
            lines=source.decode().splitlines()
            alias=next(index+1 for index,line in enumerate(lines) if 'cpu->gpr[4]' in line)
            promoted={index+1 for index,line in enumerate(lines)
                      if 'u32 n_gpr_3 = cpu->gpr[3];' in line or 'cpu->gpr[3] = n_gpr_3;' in line}
            spans=[]
            for number in range(1,len(lines)+1):
                operation=('local_init' if 'u32 n_gpr_3 = cpu->gpr[3];' in lines[number-1]
                           else 'state_flush' if 'cpu->gpr[3] = n_gpr_3;' in lines[number-1]
                           else 'local_write' if number==alias else 'bookkeeping')
                producer='promote' if number in promoted or number==alias else 'raw'
                spans.append({'source':f'funcs/{self.symbol}.c','function':self.symbol,
                              'line':number,'line_end':number,'producer':producer,'ir_op':operation})
            shard=(json.dumps(spans,separators=(',',':'))+'\n').encode()
            shard_rel=f'line_tables/{self.symbol}.json'
            (root/shard_rel).write_bytes(shard)
            line_index={'schema':2,'files':{f'funcs/{self.symbol}.c':{
                'path':shard_rel,'sha256':sha(shard),'functions':[self.symbol]}}}
            line_bytes=(json.dumps(line_index,separators=(',',':'))+'\n').encode()
            (root/'lines.json').write_bytes(line_bytes)
            manifest={'support_sha256':{'lines.json':sha(line_bytes),shard_rel:sha(shard)}}
            table=audit_module._load_line_index(root,manifest)

            masked=audit_module._line_metadata(root,manifest,table,self.symbol,source,
                                               {'gpr[3]'},OrderedDict())

            self.assertNotIn(alias,masked)
            self.assertEqual(masked,promoted)


if __name__=='__main__':unittest.main()
