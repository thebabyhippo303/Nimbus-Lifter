# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import hashlib
import importlib.util
import json
import ctypes
from pathlib import Path
import subprocess
import tempfile
import unittest


_HELPER_PATH=Path(__file__).with_name('build_cpu_object.py')
_SPEC=importlib.util.spec_from_file_location('nimbus_cpu_object_builder_test',_HELPER_PATH)
builder=importlib.util.module_from_spec(_SPEC)
_SPEC.loader.exec_module(builder)


def sha(data):return hashlib.sha256(data).hexdigest()


class CpuObjectReceiptTests(unittest.TestCase):
    def test_r2_recipe_uses_published_quote_roots_contract_and_canonical_no_fastmem(self):
        runtime=Path('/owned/runtime/nimbus-cpu-r2')
        flags=builder.compile_flags(runtime,'nimbus-cpu-r2')
        self.assertIn('-ffp-contract=off',flags)
        self.assertIn('-DNIMBUS_NO_FASTMEM',flags)
        self.assertIn('-DSAGAS_NO_FASTMEM',flags)
        self.assertEqual(flags[flags.index('-iquote')+1],str(runtime/'include'))
        source_quote=flags.index('-iquote',flags.index('-iquote')+1)
        self.assertEqual(flags[source_quote+1],str(runtime/'src'))
        self.assertNotIn('-I'+str(runtime/'include'),flags)

    def test_legacy_recipe_remains_byte_for_byte_unchanged(self):
        runtime=Path('/owned/runtime/nimbus-cpu')
        self.assertEqual(builder.compile_flags(runtime,'nimbus-cpu'),
                         [*builder.BASE_FLAGS,'-I'+str(runtime/'include')])

    def test_historical_depth_alias_shares_the_owned_counter_storage(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)
            source=root/'counter.c';library_path=root/'counter.so'
            source.write_text('unsigned nimbus_call_depth;\n'
                              'void advance(void) { ++nimbus_call_depth; }\n')
            subprocess.run(['clang-20','-shared','-fPIC',str(source),
                            '-Wl,--defsym,dolrecomp_call_depth=nimbus_call_depth',
                            '-o',str(library_path)],check=True)
            library=ctypes.CDLL(str(library_path))
            owned=ctypes.c_uint.in_dll(library,'nimbus_call_depth')
            historical=ctypes.c_uint.in_dll(library,'dolrecomp_call_depth')
            self.assertEqual(ctypes.addressof(owned),ctypes.addressof(historical))
            historical.value=7
            library.advance.restype=None
            library.advance()
            self.assertEqual((owned.value,historical.value),(8,8))

    def setUp(self):
        self.temporary=tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        root=Path(self.temporary.name)
        self.runtime=root/'nimbus-cpu';(self.runtime/'src').mkdir(parents=True)
        (self.runtime/'include/cpu').mkdir(parents=True)
        self.old_legacy_runtime=builder._IDENTITY.LEGACY_RUNTIME
        builder._IDENTITY.LEGACY_RUNTIME=self.runtime
        self.addCleanup(setattr,builder._IDENTITY,'LEGACY_RUNTIME',self.old_legacy_runtime)
        self.source=self.runtime/'src/nimbus_cpu.c';self.source.write_text('/* owned CPU runtime */\n')
        self.header=self.runtime/'include/cpu/cpu.h';self.header.write_text('/* owned CPU interface */\n')
        self.estimates=self.runtime/'src/nimbus_estimates.inc';self.estimates.write_text('/* owned estimates */\n')
        self.extra=self.runtime/'include/cpu/nimbus_types.h';self.extra.write_text('/* owned include */\n')
        self.object=root/'candidate-cpu.o';self.object.write_bytes(b'owned object bytes')
        self.receipt_path=root/'candidate-cpu.receipt.json'
        self.depfile=self.object.with_suffix('.o.d')
        self.dependencies=[self.source,self.header,self.estimates,self.extra]
        dep_bytes=(str(self.object)+': '+' '.join(str(path) for path in self.dependencies)+'\n').encode()
        self.depfile.write_bytes(dep_bytes)
        dependencies=[{'path':str(path),'sha256':sha(path.read_bytes())} for path in self.dependencies]
        flags=[*builder.BASE_FLAGS,'-I'+str(self.runtime/'include')]
        compiler='clang-20'
        command=[compiler,*flags,'-MMD','-MF',str(self.depfile),'-MT',str(self.object),
                 '-c',str(self.source),'-o',str(self.object)]
        self.receipt={
            'schema':1,'role':builder.ROLE,'pass':True,'runtime_root':str(self.runtime),
            'object':{'path':str(self.object),'sha256':sha(self.object.read_bytes())},
            'source':{'path':str(self.source),'sha256':sha(self.source.read_bytes())},
            'cpu_header':{'path':str(self.header),'sha256':sha(self.header.read_bytes())},
            'estimates':{'path':str(self.estimates),'sha256':sha(self.estimates.read_bytes())},
            'dependencies':dependencies,
            'depfile':{'path':str(self.depfile),'sha256':sha(dep_bytes)},
            'compiler':{'path':compiler,'version':'clang test','target':'x86_64-test'},
            'compile_flags':flags,'command':command,
        }
        self.write_receipt()

    def write_receipt(self):
        self.receipt_path.write_text(json.dumps(self.receipt),encoding='utf-8')

    def test_valid_owned_receipt_binds_actual_depfile_and_flags(self):
        result=builder.validate_receipt(self.object,self.receipt_path)
        self.assertEqual(result['object']['sha256'],sha(self.object.read_bytes()))
        self.assertEqual(len(result['dependencies']),4)

    def test_non_owned_depfile_dependency_fails_closed(self):
        external=Path(self.temporary.name)/'external.h';external.write_text('external\n')
        self.receipt['dependencies'].append({'path':str(external),'sha256':sha(external.read_bytes())})
        self.depfile.write_text(str(self.object)+': '+' '.join(map(str,[*self.dependencies,external]))+'\n')
        self.receipt['depfile']['sha256']=sha(self.depfile.read_bytes())
        self.write_receipt()
        with self.assertRaisesRegex(ValueError,'non-owned'):
            builder.validate_receipt(self.object,self.receipt_path)

    def test_changed_runtime_input_or_compile_flags_invalidates_receipt(self):
        self.header.write_text('changed after compile\n')
        with self.assertRaisesRegex(ValueError,'changed after object build'):
            builder.validate_receipt(self.object,self.receipt_path)
        self.setUpFreshReceipt()
        self.receipt['compile_flags'].append('-include /unowned/source.h')
        self.write_receipt()
        with self.assertRaisesRegex(ValueError,'compile flags'):
            builder.validate_receipt(self.object,self.receipt_path)

    def setUpFreshReceipt(self):
        self.header.write_text('/* owned CPU interface */\n')
        self.receipt['cpu_header']['sha256']=sha(self.header.read_bytes())
        for row in self.receipt['dependencies']:
            if row['path']==str(self.header):row['sha256']=sha(self.header.read_bytes())
        self.write_receipt()


if __name__=='__main__':unittest.main()
