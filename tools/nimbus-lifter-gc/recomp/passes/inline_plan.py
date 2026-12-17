# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""P7 assessment-only planner. Never rewrites IR or authorizes execution.

All kind information comes from the existing H6 registry. Permissions,
profiles and call summaries are explicit, evidence-bound analysis inputs;
they are not a new runtime ABI and cannot turn a plan into an accepted pass.
"""
from dataclasses import dataclass, field
import re
from ..ir.ops import Node, const

_SHA = re.compile(r'[0-9a-f]{64}\Z')
BLOCKERS = ('explicit_call_site_ir_missing', 'module_callee_clone_lowering_missing',
            'depth48_budget4096_dispatcher_protocol_unbound', 'dispatcher_model_gate_required')


def _address(value):
    if type(value) is not int or not 0 <= value < 1 << 32 or value & 3:
        raise ValueError('expected aligned u32 address')


def _evidence(value):
    if not isinstance(value, str) or not _SHA.fullmatch(value):
        raise ValueError('analysis input requires SHA-256 evidence identity')


@dataclass(frozen=True)
class CallSummary:
    target: int
    leaf: bool
    returns_to_lr: bool
    may_dispatch: bool
    may_raise: bool
    writes_lr: bool
    evidence_sha256: str
    state_reads: tuple[str, ...] = ("*",)
    state_writes: tuple[str, ...] = ("*",)

    def __post_init__(self):
        _address(self.target);_evidence(self.evidence_sha256)
        for slots in (self.state_reads,self.state_writes):
            if not isinstance(slots,tuple) or any(not isinstance(s,str) or not s for s in slots) or len(set(slots))!=len(slots):
                raise ValueError("summary state sets require unique nonempty slot names")
        if any(type(getattr(self, field)) is not bool for field in
               ('leaf','returns_to_lr','may_dispatch','may_raise','writes_lr')):
            raise ValueError('summary flags must be booleans')


@dataclass(frozen=True)
class PermissionEvidence:
    target: int
    allow_generated: bool
    allow_leaf: bool
    evidence_sha256: str

    def __post_init__(self):
        _address(self.target);_evidence(self.evidence_sha256)
        if type(self.allow_generated) is not bool or type(self.allow_leaf) is not bool:
            raise ValueError('permission flags must be booleans')


@dataclass(frozen=True)
class ProfileEvidence:
    site: int
    count: int
    evidence_sha256: str

    def __post_init__(self):
        _address(self.site);_evidence(self.evidence_sha256)
        if type(self.count) is not int or self.count < 0:
            raise ValueError('profile count must be a nonnegative integer')


@dataclass(frozen=True)
class CallSitePlan:
    caller: int
    site: int
    target: int
    continuation: int
    kind: str
    permission: str
    inline_kind: str
    fallback: tuple[Node, ...]
    reasons: tuple[str, ...]
    profile_count: int | None
    evidence: tuple[str, ...]
    status: str = field(default='BLOCKED', init=False)
    executable: bool = field(default=False, init=False)

    def as_dict(self):
        return dict(caller=f'{self.caller:08X}',site=f'{self.site:08X}',
                    target=f'{self.target:08X}',continuation=f'{self.continuation:08X}',
                    kind=self.kind,permission=self.permission,inline_kind=self.inline_kind,reasons=list(self.reasons),
                    profile_count=self.profile_count,evidence=list(self.evidence),
                    status=self.status,executable=self.executable,
                    fallback='original ordered IR nodes retained; no mutation')


def _indexed(rows):
    result={}
    for row in rows:
        key=row.site if isinstance(row, ProfileEvidence) else row.target
        if key in result:raise ValueError('duplicate analysis input')
        result[key]=row
    return result


def plan_module(functions, policies, registry, *, summaries=(), permissions=(), profiles=()):
    """Return deterministic external linked-bl plans, leaving all input IR intact.

    ``functions`` is an explicitly supplied module index keyed by entry address;
    the existing emitter does not yet build this index. Every function policy
    must explicitly name mutable and budget. No absent policy is treated safe.
    """
    for address, function in functions.items():
        _address(address)
        if address != function.range.start:raise ValueError('module index entry mismatch')
        policy=policies.get(address)
        if (not isinstance(policy, dict) or type(policy.get('mutable')) is not bool or
                type(policy.get('budget')) is not int or policy['budget'] <= 0):
            raise ValueError('explicit immutable/mutable and positive budget policy required')
        if function.budget != policy['budget']:raise ValueError('policy differs from lifted budget')
    summaries, permissions, profiles = map(_indexed, (summaries, permissions, profiles))
    plans=[]
    for address, function in sorted(functions.items()):
        for row in function.instructions:
            instruction=row.instruction
            if instruction.name != 'b' or not instruction.link:
                continue
            target=instruction.target
            if function.range.start <= target < function.range.end:
                continue
            continuation=(instruction.address+4)&0xffffffff
            reasons=[];evidence=[]
            fallback=(Node('write',('lr',const(continuation))),
                      Node('write',('pc',const(target))),Node('return',()))
            if tuple(row.nodes) != fallback:reasons.append('noncanonical_fallback_requires_explicit_call_site')
            if continuation not in {r.instruction.address for r in function.instructions}:
                reasons.append('continuation_outside_caller')
            if policies[address]['mutable']:reasons.append('mutable_caller')
            if policies[address]['budget'] != 4096:reasons.append('caller_budget_not4096')
            entry=registry.get(target);hand=registry.hand_at(target)
            if entry is not None and hand is not None and entry is not hand:
                reasons.append('multiple_h6_routes_require_runtime_resolution')
            selected=hand or entry
            kind='hand' if hand is not None else entry.kind if entry is not None else 'generated' if target in functions else 'unresolved'
            permission='allow_generated' if kind=='generated' else 'allow_leaf' if selected else 'unresolved'
            inline_kind=selected.inline_kind if selected else kind
            if selected:
                # Metadata is not proof of the source executed by dispatch.
                if not selected.sources:reasons.append('replacement_exact_source_missing')
                if not selected.qualification:reasons.append('replacement_qualification_missing')
                reasons.append('replacement_exact_source_gate_unverified')
                if selected.has_calls:reasons.append('replacement_not_leaf')
                if not selected.default_enabled:reasons.append('runtime_replacement_enable_can_change_route')
            elif target not in functions:
                reasons.append('target_not_module_entry')
            if target in functions:
                callee=functions[target]
                if policies[target]['mutable']:reasons.append('mutable_callee')
                if callee.budget != 4096:reasons.append('callee_budget_not4096')
                if callee.loops:reasons.append('callee_loop')
                if callee.promoted_slots or callee.dc_local or callee.temp_types:
                    reasons.append('callee_requires_scope_and_temp_remapping')
                if any(getattr(r.instruction,'link',False) for r in callee.instructions):
                    reasons.append('callee_has_linked_call')
                if any(r.instruction.name in ('bcctr','bctr') for r in callee.instructions):
                    reasons.append('callee_dynamic_exit')
            summary=summaries.get(target)
            if summary is None:reasons.append('call_summary_missing')
            else:
                evidence.append(summary.evidence_sha256)
                if not summary.leaf or summary.may_dispatch:reasons.append('summary_not_leaf')
                if not summary.returns_to_lr or summary.writes_lr:reasons.append('summary_return_contract_unsafe')
                if summary.may_raise:reasons.append('exception_exit_reconciliation_required')
            permission_input=permissions.get(target)
            if permission_input is None:reasons.append('permission_evidence_missing')
            else:
                evidence.append(permission_input.evidence_sha256)
                if permission=='unresolved' or not getattr(permission_input,permission):
                    reasons.append('permission_denied')
            profile=profiles.get(instruction.address)
            if profile:evidence.append(profile.evidence_sha256)
            plans.append(CallSitePlan(address,instruction.address,target,continuation,kind,permission,inline_kind,
                                      tuple(row.nodes),tuple(dict.fromkeys(reasons+list(BLOCKERS))),
                                      profile.count if profile else None,tuple(evidence)))
    return tuple(plans)
