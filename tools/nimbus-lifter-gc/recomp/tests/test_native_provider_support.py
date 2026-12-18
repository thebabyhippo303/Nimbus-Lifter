# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Fail-closed tests for the native-provider support suppression marker."""
import copy
import hashlib
import json
import unittest

from recomp.backend.module import emit_sagas_native_support, validate_native_provider_support


def digest(value):
    return hashlib.sha256(json.dumps(value,sort_keys=True,separators=(',',':')).encode()).hexdigest()


def marker_hashes(manifest):
    triples=[];roster=set()
    for row in manifest['replacements']:
        provenance=row['provenance']
        triples.append((f"0x{row['address']:08X}",provenance['accepted_provider_object'],
                        provenance['accepted_provider_source']))
        roster.add(provenance['accepted_provider_source'])
    marker=manifest['context']['native_provider_support']
    marker['provider_address_map_sha256']=digest(sorted(triples))
    marker['provider_source_roster_sha256']=digest(sorted(roster))


def fixture_manifest():
    setter_sha='daea30da96ba1b8ff39f530e18cd4df10448cccd829a82ea493a50d38653dfea'
    provider_sources=[f'/owned/providers/provider-{index:03d}.c' for index in range(143)]
    wrappers=[];external=[]
    for source_index,path in enumerate(provider_sources):
        external.append({'path':path,'sha256':setter_sha if source_index==0 else f'{source_index+1:064x}',
                         'role':'wrapper','ownership':'owner'})
    for index in range(5935):
        address=0x80228890 if index==0 else 0x80000000+index*4
        path=provider_sources[index%len(provider_sources)]
        wrappers.append({
            'address':address,'legacy_index':index,'wrapper':f'hy_{address:08X}',
            'sources':[path],
            'provenance':{'accepted_provider_object':f'/owned/objects/provider-{index%143:03d}.o',
                          'accepted_provider_source':path,
                          'compiled_source_sha256':external[index%143]['sha256']},
        })
    support={}
    draw_path=provider_sources[0]
    support['draw_prepare']={'path':draw_path,'sha256':external[0]['sha256']}
    for index,key in enumerate(('native_modules','mesh_publish')):
        path=f'/owned/support/{key}.c';sha=f'{0x100+index:064x}'
        support[key]={'path':path,'sha256':sha}
        external.append({'path':path,'sha256':sha,'role':'support','ownership':'game_derived'})
    policy={'schema':1,'dol_sha256':'eaa4457d9c67647ce6901aecf3bc53681b12bc44b7c09532145d4f1b064efdf1',
            'function':{'start':0x801D9420,'end':0x801D9424,'name':'Fmv__PlaybackThreadMain',
                        'kind':'map','guest_sha256':'a'*64,'return_points':[0x801D9424]},
            'setter':{'address':0x80228890,'source':draw_path,'source_sha256':setter_sha}}
    manifest={'context':{'game':'GZEE70','legacy_table_count':5935,
                         'native_provider_support':{'schema':1,'provider_address_map_sha256':'',
                             'provider_source_roster_sha256':'','support_sources':support},
                         'movie_interval_observer':policy},
              'replacements':wrappers,'external_sources':external}
    manifest['options']={'image':{'format':'dol','sha256':policy['dol_sha256']}}
    manifest['functions']=[{'start':0x801D9420,'end':0x801D9424,
        'name':'Fmv__PlaybackThreadMain','kind':'map','mutable':False,
        'guest_hash':'0123456789ABCDEF','guest_sha256':policy['function']['guest_sha256'],
        'movie_interval_observer':policy}]
    manifest['validation']={'movie_interval_observer':policy}
    marker_hashes(manifest)
    return manifest


class NativeProviderSupportTests(unittest.TestCase):
    def test_complete_source_bound_marker_suppresses_fallback(self):
        manifest=fixture_manifest()
        self.assertTrue(validate_native_provider_support(manifest))
        source=emit_sagas_native_support(manifest,canonical=True)
        self.assertIn('sagas_movie_interval_enter',source)
        self.assertIn('sagas_movie_interval_return',source)
        self.assertIn('sagas_refresh_native_enabled',source)
        self.assertNotIn('native_modules_enabled',source)
        self.assertNotIn('sagas_draw_prepare_call',source)
        self.assertNotIn('sagas_publish_native_mesh',source)

    def test_tampered_map_support_hash_role_index_and_partial_marker_fail(self):
        mutations=(
            ('map',lambda m:m['context']['native_provider_support'].__setitem__(
                'provider_address_map_sha256','0'*64),'layout or source roster'),
            ('support_hash',lambda m:m['external_sources'][-1].__setitem__('sha256','f'*64),
             'support source differs'),
            ('provider_role',lambda m:m['external_sources'][0].__setitem__('role','support'),
             'provider is not a recorded'),
            ('index_roster',lambda m:m['replacements'][1].__setitem__('legacy_index',0),
             'complete indexed replacement table'),
            ('partial_marker',lambda m:m['context']['native_provider_support'].pop('support_sources'),
             'invalid native provider support marker'),
        )
        for name,mutate,message in mutations:
            with self.subTest(name=name):
                manifest=copy.deepcopy(fixture_manifest());mutate(manifest)
                with self.assertRaisesRegex(ValueError,message):
                    validate_native_provider_support(manifest)

    def test_provider_source_path_and_hash_must_match_compiled_source_binding(self):
        manifest=fixture_manifest()
        row=manifest['replacements'][0]
        source=next(item for item in manifest['external_sources'] if item['path']==row['sources'][0])
        source['sha256']='f'*64
        with self.assertRaisesRegex(ValueError,'compiled source hash|provider source binding'):
            validate_native_provider_support(manifest)

        manifest=fixture_manifest();path=manifest['replacements'][0]['sources'][0]
        for row in manifest['replacements']:
            if row['sources'][0]==path:row['provenance']['accepted_provider_source']='/unrelated/provider.c'
        marker_hashes(manifest)  # prove path provenance, not a stale digest, is checked
        with self.assertRaisesRegex(ValueError,'provider source path'):
            validate_native_provider_support(manifest)

    def test_old_marker_without_typed_observer_proof_is_rejected(self):
        manifest=fixture_manifest()
        manifest['context'].pop('movie_interval_observer')
        manifest['validation'].pop('movie_interval_observer')
        with self.assertRaisesRegex(ValueError,'source-bound movie observer policy'):
            validate_native_provider_support(manifest)

    def test_observer_proof_binds_dol_immutable_target_and_setter_source(self):
        mutations=(
            ('dol',lambda m:m['options']['image'].__setitem__('sha256','0'*64),'different DOL'),
            ('mutable',lambda m:m['functions'][0].__setitem__('mutable',True),'missing or target is replaceable'),
            ('setter_sha',lambda m:m['context']['movie_interval_observer']['setter'].__setitem__(
                'source_sha256','0'*64),'approved call-bearing unit'),
            ('setter_path',lambda m:m['context']['movie_interval_observer']['setter'].__setitem__(
                'source','/wrong.c'),'approved call-bearing unit'),
        )
        for name,mutate,message in mutations:
            with self.subTest(name=name):
                manifest=copy.deepcopy(fixture_manifest());mutate(manifest)
                with self.assertRaisesRegex(ValueError,message):
                    validate_native_provider_support(manifest)

    def test_support_units_must_be_three_distinct_owned_sources(self):
        manifest=fixture_manifest()
        marker=manifest['context']['native_provider_support']
        marker['support_sources']['mesh_publish']=copy.deepcopy(marker['support_sources']['draw_prepare'])
        with self.assertRaisesRegex(ValueError,'support source differs|three distinct|distinct'):
            validate_native_provider_support(manifest)

    def test_only_draw_prepare_may_overlap_a_provider_and_each_provider_source_is_unique(self):
        manifest=fixture_manifest()
        marker=manifest['context']['native_provider_support']
        marker['support_sources']['native_modules']=copy.deepcopy(marker['support_sources']['draw_prepare'])
        with self.assertRaisesRegex(ValueError,'support source differs|draw_prepare|overlap|distinct'):
            validate_native_provider_support(manifest)


if __name__=='__main__':
    unittest.main()
