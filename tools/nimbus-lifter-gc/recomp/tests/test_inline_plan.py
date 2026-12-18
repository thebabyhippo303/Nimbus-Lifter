# Copyright (c) 2026 The Nimbus Project. All rights reserved.
from dataclasses import replace
import copy
import hashlib
import json
import os
from pathlib import Path
import struct
import unittest

from recomp.backend.cprint import emit
from recomp.frontend.dol import Image, Section
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from recomp.replacements import Entry, ExternalSource, Registry
from recomp.passes.inline_plan import (BLOCKERS, CallSummary, PermissionEvidence,
                                      ProfileEvidence, plan_module)

HASH='a'*64


def function(start, words, budget=4096):
    image=Image((Section(0,start,struct.pack('>'+str(len(words))+'I',*words),True),),start)
    return build(image,FunctionRange(start,start+4*len(words)),budget)


def module():
    functions={0x1000:function(0x1000,[0x48001001,0x48001ffd,0x4e800020]),
               0x2000:function(0x2000,[0x4e800020]),
               0x3000:function(0x3000,[0x38600001,0x4e800020])}
    return functions,{a:{'budget':4096,'mutable':False} for a in functions}


def summary(target):return CallSummary(target,True,True,False,False,False,HASH)
def permission(target):return PermissionEvidence(target,True,True,HASH)


def registry(kind='matched_c', *, qualification=None, hand_attachment=False):
    entry=Entry(0x2000,kind,'owned_wrapper',True,False,'exact guest cycles',{'owner':'fixture'},
                ('owned.c',),inline_kind='owned_leaf',qualification=qualification)
    sources=(ExternalSource('owned.c',HASH,'hand' if kind=='hand' else 'wrapper','owner'),)
    return Registry(() if hand_attachment else (entry,),sources,
                    hand_attachments=(entry,) if hand_attachment else ())


class InlinePlanTests(unittest.TestCase):
    def test_generated_plans_are_blocked_and_leave_fallback_byte_identical(self):
        functions,policies=module();before=copy.deepcopy(functions)
        source_before={a:emit(f,'identity')[0] for a,f in functions.items()}
        plans=plan_module(functions,policies,Registry(),summaries=[summary(0x2000),summary(0x3000)],
                          permissions=[permission(0x2000),permission(0x3000)],
                          profiles=[ProfileEvidence(0x1000,123456,HASH)])
        self.assertEqual([(p.site,p.target,p.continuation) for p in plans],[(0x1000,0x2000,0x1004),(0x1004,0x3000,0x1008)])
        for plan in plans:
            self.assertEqual(plan.kind,'generated');self.assertEqual(plan.permission,'allow_generated')
            self.assertEqual(plan.reasons,BLOCKERS);self.assertFalse(plan.executable)
            self.assertEqual(plan.status,'BLOCKED')
            self.assertEqual(plan.fallback,tuple(functions[0x1000].instructions[(plan.site-0x1000)//4].nodes))
        self.assertEqual(plans[0].profile_count,123456)
        self.assertEqual(functions,before)
        self.assertEqual(source_before,{a:emit(f,'identity')[0] for a,f in functions.items()})
        self.assertEqual(plans,plan_module(dict(reversed(list(functions.items()))),policies,Registry(),
                                          summaries=[summary(0x2000),summary(0x3000)],permissions=[permission(0x2000),permission(0x3000)],
                                          profiles=[ProfileEvidence(0x1000,123456,HASH)]))
        if os.environ.get('INLINE_PLAN_ARTIFACTS'):
            out=Path(os.environ['INLINE_PLAN_ARTIFACTS']);out.mkdir(parents=True,exist_ok=False)
            (out/'plans.json').write_text(json.dumps([p.as_dict() for p in plans],indent=2)+'\n')
            (out/'fallback-hashes.json').write_text(json.dumps({f'{a:08X}':hashlib.sha256(s.encode()).hexdigest() for a,s in source_before.items()},indent=2)+'\n')

    def test_registry_kind_is_single_source_and_metadata_never_qualifies(self):
        functions,policies=module()
        for kind,attachment in (('matched_c',False),('native',False),('hand',False),('hand',True)):
            table=registry(kind,qualification={'gates':{'E1':'pass','E2':'pass','C9':'pass'}},hand_attachment=attachment)
            first=plan_module(functions,policies,table,permissions=[permission(0x2000)],summaries=[summary(0x2000)])[0]
            self.assertEqual(first.kind,kind)
            self.assertEqual(first.permission,'allow_leaf')
            self.assertEqual(first.inline_kind,'owned_leaf')
            self.assertIn('replacement_exact_source_gate_unverified',first.reasons)
            self.assertFalse(first.executable)
        first=plan_module(functions,policies,registry())[0]
        self.assertIn('replacement_qualification_missing',first.reasons)

    def test_mutable_unknown_and_interior_targets_refused(self):
        functions,policies=module();policies[0x1000]['mutable']=True;policies[0x2000]['mutable']=True
        first=plan_module(functions,policies,Registry())[0]
        self.assertIn('mutable_caller',first.reasons);self.assertIn('mutable_callee',first.reasons)
        functions[0x1000]=function(0x1000,[0x48002005,0x4e800020]) # interior3004
        first=plan_module(functions,policies,Registry())[0]
        self.assertEqual(first.kind,'unresolved');self.assertIn('target_not_module_entry',first.reasons)
        self.assertNotEqual(first.kind,'generated')

    def test_budget_and_summary_constraints(self):
        functions,policies=module();functions[0x2000]=function(0x2000,[0x4e800020],256)
        with self.assertRaisesRegex(ValueError,'lifted budget'):plan_module(functions,policies,Registry())
        policies[0x2000]['budget']=256
        first=plan_module(functions,policies,Registry(),
                          summaries=[CallSummary(0x2000,False,False,True,True,True,HASH)],
                          permissions=[PermissionEvidence(0x2000,False,True,HASH)])[0]
        for reason in ('callee_budget_not4096','summary_not_leaf','summary_return_contract_unsafe',
                       'exception_exit_reconciliation_required','permission_denied'):
            self.assertIn(reason,first.reasons)
        del policies[0x3000]
        with self.assertRaisesRegex(ValueError,'explicit'):plan_module(functions,policies,Registry())

    def test_schema_rejects_ambiguous_or_unbound_analysis(self):
        for factory in (lambda:permission(1),lambda:PermissionEvidence(0x2000,1,False,HASH),
                        lambda:ProfileEvidence(0x1000,-1,HASH),lambda:ProfileEvidence(0x1000,1,'unbound'),
                        lambda:CallSummary(0x2000,True,True,False,False,0,HASH)):
            with self.assertRaises(ValueError):factory()
        functions,policies=module()
        with self.assertRaisesRegex(ValueError,'duplicate'):
            plan_module(functions,policies,Registry(),summaries=[summary(0x2000),summary(0x2000)])

    def test_internal_and_conditional_calls_are_not_silently_planned(self):
        internal=function(0x1000,[0x48000009,0x4e800020,0x4e800020])
        self.assertEqual(plan_module({0x1000:internal},{0x1000:{'budget':4096,'mutable':False}},Registry()),())
        conditional=function(0x1000,[0x41821001,0x4e800020])
        self.assertEqual(plan_module({0x1000:conditional},{0x1000:{'budget':4096,'mutable':False}},Registry()),())
        functions,policies=module()
        # A prior transform changing fallback nodes requires explicit call IR.
        row=functions[0x1000].instructions[0]
        row.nodes[0]=replace(row.nodes[0],producer='some-pass')
        plan=plan_module(functions,policies,Registry())[0]
        self.assertIn('noncanonical_fallback_requires_explicit_call_site',plan.reasons)


if __name__=='__main__':unittest.main()
