# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Synthetic ABI coverage for the test-only r2 difftest symbol adapter."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from recomp.tests import cpu_symbol_adapter as adapter


class CpuSymbolAdapterMetadataTests(unittest.TestCase):
    def test_only_wrapper_names_and_eight_slowpaths_enter_the_map(self):
        metadata=(b'/* W0(int, ppc_comment_not_a_wrapper, ... ) */\n'
                  b'W0(bool, ppc_probe, H_PROBE, (u32 x), (x), x, 0, 0)\n'
                  b'W0(void, ppc_other, H_OTHER, (void), (), 0, 0, 0)\n')
        rows=adapter.symbol_map(metadata)
        by_old={row['to']:row['from'] for row in rows}
        self.assertEqual(len(rows),10)
        self.assertEqual(by_old['ppc_probe'],'nimbus_ppc_probe')
        self.assertEqual(by_old['ppc_other'],'nimbus_ppc_other')
        self.assertNotIn('ppc_comment_not_a_wrapper',by_old)
        for direction in ('read','write'):
            for width in (8,16,32,64):
                old=f'ppc_mem_{direction}{width}_slow'
                self.assertEqual(by_old[old],'nimbus_'+old)

    def test_non_ppc_or_duplicate_wrapper_metadata_fails_closed(self):
        with self.assertRaisesRegex(ValueError,'non-ppc'):
            adapter.wrapper_names(b'W0(int, not_a_wrapper, H, (), (), 0, 0, 0)\n')
        with self.assertRaisesRegex(ValueError,'duplicate'):
            adapter.wrapper_names(b'W0(int, ppc_probe, H, (), (), 0, 0, 0)\n'
                                  b'W0(int, ppc_probe, H, (), (), 0, 0, 0)\n')


class CpuSymbolAdapterIntegrationTests(unittest.TestCase):
    def test_adapt_then_harness_rename_links_and_runs_without_mutating_original(self):
        compiler=shutil.which('cc') or shutil.which('clang') or shutil.which('gcc')
        if not compiler or not shutil.which('objcopy') or not shutil.which('nm'):
            self.skipTest('compiler, nm, and objcopy are required')
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)
            metadata=root/'dt_rt.c'
            metadata.write_text('W0(int, ppc_probe, H_PROBE, (int x), (x), x, 0, 0)\n')
            source=root/'r2_cpu.c'
            definitions=['int nimbus_ppc_probe(int x) { return x + 1; }']
            definitions.extend(f'void nimbus_ppc_mem_{direction}{width}_slow(void) {{}}'
                               for direction in ('read','write') for width in (8,16,32,64))
            source.write_text('\n'.join(definitions)+'\n')
            original=root/'cpu-r2.o'
            subprocess.run([compiler,'-c',str(source),'-o',str(original)],check=True)
            before=adapter.sha256(original)
            out=root/'adapted'
            with patch.object(adapter,'DEFAULT_RUNTIME_METADATA',metadata):
                receipt=adapter.adapt(original,metadata,out)
            self.assertEqual(adapter.sha256(original),before)
            self.assertTrue(receipt['test_only'])
            self.assertFalse(receipt['qualified'])
            self.assertEqual(receipt['runtime_metadata']['sha256'],adapter.sha256(metadata))
            self.assertEqual(receipt['source_object']['sha256'],before)
            probe=next(row for row in receipt['symbol_map'] if row['to']=='ppc_probe')
            self.assertEqual(probe,{'from':'nimbus_ppc_probe','to':'ppc_probe'})
            mapping=out/'harness-redefine.txt'
            mapping.write_text(''.join(f"{row['to']} real_{row['to']}\n"
                                       for row in receipt['symbol_map']))
            real_object=root/'cpu-real.o'
            subprocess.run(['objcopy','--redefine-syms='+str(mapping),
                            receipt['derived_object']['path'],str(real_object)],check=True)
            shim=root/'shim.c';shim.write_text(
                'int real_ppc_probe(int);\n'
                'int nimbus_ppc_probe(int x) { return real_ppc_probe(x); }\n')
            main=root/'main.c';main.write_text(
                'int nimbus_ppc_probe(int);\n'
                'int main(void) { return nimbus_ppc_probe(41) == 42 ? 0 : 1; }\n')
            executable=root/'probe'
            subprocess.run([compiler,str(shim),str(main),str(real_object),'-o',str(executable)],check=True)
            subprocess.run([str(executable)],check=True)
            self.assertEqual(adapter.sha256(original),before)

    def test_output_directory_reuse_and_symlink_inputs_are_rejected(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);metadata=root/'dt_rt.c';metadata.write_text('W0(int, ppc_probe, H, (), (), 0, 0, 0)\n')
            obj=root/'cpu.o';obj.write_bytes(b'not a real object')
            out=root/'reused';out.mkdir()
            with patch.object(adapter,'DEFAULT_RUNTIME_METADATA',metadata):
                with self.assertRaisesRegex(FileExistsError,'must be new'):
                    adapter.adapt(obj,metadata,out)
                link=root/'metadata-link.c';link.symlink_to(metadata)
                with self.assertRaisesRegex(ValueError,'symlink'):
                    adapter.adapt(obj,link,root/'new-output')


if __name__=='__main__':
    unittest.main()
