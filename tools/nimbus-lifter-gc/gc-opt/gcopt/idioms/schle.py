# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""sc-hle: PPCSync-style `sc; blr` functions call a host HLE hook for their system call.

Signature: an `sc` immediately followed by `blr` in a guest function's own code: the SDK's PPCSync (the whole
function; GXFlush calls it once per flush) and functions that end in the same sync (DCFlushRange-style
`dcbf` loop; sc; blr). DolRecomp emits, in the function and in its _orig copy:
    // ADDR: sc
    ppc_system_call_exception(ctx, 0xADDRu);
    return;
so every call raises the exception, returns to the dispatcher, runs the 0xC00 handler through the host's
vector-stub interpreter and comes back at ADDR+4 through the dispatcher, unwinding the whole host call chain
(every caller up the stack then returns through the dispatcher too).

Transform (tree-cg15 func_80169970.c, generalised): before the exception call
    if (HOOK && HOOK(ctx, 0xADDRu)) <the function's own pc-switch action for ADDR+4>
with `extern int (*HOOK)(CPUState* ctx, u32 cia);` declared in the file and defined (NULL) in the tree's
runtime file (sagas_dc_leaf.c, or gcopt_rt.c). HOOK defaults to the generic name `gc_sc_hle`
(`--sc-hook sagas_sc_hle` matches the current Sagas host's dlsym name).

Exactness: HOOK is NULL until the host sets it, and then the code is the original. A host sets it only after
checking that 0xC00 holds a handler it can run exactly (host.c host_sc_hle: the SDK words or a bare rfi; it
returns 0 for anything else, which takes the exception as before). When it returns 1 it has applied the
exception entry, the handler's effects and the rfi (pc = ADDR+4, downcount charged per handler instruction),
and the function continues exactly as the dispatcher would re-enter it at ADDR+4: the action is copied
verbatim from the function's own `case 0xADDR+4u:` entry (it reloads any register cached in a local). The
only difference is timing: no dispatcher visit between the rfi and ADDR+4 (pending interrupts are taken at the
next dispatcher visit, as with direct calls). The hook itself is host code: it needs an adversarial check per
SDK variant (PLAYBOOK: one verifier for anything difftest cannot reach); difftest checks the HOOK == NULL path.
"""
import os
import re

from ..items import parse_body
from ..tree import split_functions, switch_cases, read, write_atomic

NAME = 'sc-hle'
DEFAULT_HOOK = 'gc_sc_hle'


def own_insns(text, fname):
    """[(addr, mnemonic)] of the main function's instructions (first occurrence of each address)"""
    lines = text.split('\n')
    for name, s, e in split_functions(text):
        if name == fname:
            seen = {}
            for it in parse_body(lines[s + 1:e]):
                if it.kind == 'insn' and it.addr not in seen:
                    seen[it.addr] = it.mn
            return sorted(seen.items())
    return None


def sc_sites(text, fname):
    """addresses A of own `sc` instructions followed by an own `blr` at A+4"""
    ins = own_insns(text, fname) or []
    mn = dict(ins)
    return [a for a, m in ins if m == 'sc' and mn.get(a + 4) == 'blr']


def transform_text(text, fname, hook=DEFAULT_HOOK):
    if ': sc' not in text:
        return text, []
    addrs = sc_sites(text, fname)
    if not addrs:
        return text, []
    lines = text.split('\n')
    recs = []
    for name, s, e in reversed(split_functions(text)):
        cases = switch_cases(lines, s, e)
        for addr in addrs:
            act = cases.get(addr + 4)
            if act is None:
                recs.append({'func': name, 'addr': '%08X' % addr, 'status': 'skipped', 'why': 'no pc-switch entry for %08X' % (addr + 4)})
                continue
            call = '    ppc_system_call_exception(ctx, 0x%08Xu);' % addr
            for k in range(s + 1, e):
                if lines[k] == call and lines[k + 1] == '    return;' and re.match(r'^    // %08X: sc$' % addr, lines[k - 1]):
                    lines.insert(k, '    if (%s && %s(ctx, 0x%08Xu)) %s' % (hook, hook, addr, act))
                    e += 1
                    recs.append({'func': name, 'addr': '%08X' % addr, 'status': 'applied', 'resume': act,
                                 'whole_function': addr == int(fname[5:13], 16)})
                    break
            else:
                recs.append({'func': name, 'addr': '%08X' % addr, 'status': 'skipped', 'why': 'sc code is not the plain exception call + return'})
    if not any(r['status'] == 'applied' for r in recs):
        return text, recs
    decl = ('/* gc-opt sc-hle: sc; blr. The host checks that 0xC00 holds a system-call handler it can run exactly,\n'
            '   applies its effects (exception entry, handler, rfi) and returns 1; 0 = take the exception as before. */\n'
            'extern int (*%s)(CPUState* ctx, u32 cia);' % hook)
    out = '\n'.join(lines)
    m = re.search(r'^#include "sagas_dc\.h"$', out, re.M) or re.search(r'^#include .*generated\.h"$', out, re.M)
    out = out[:m.end()] + '\n' + decl + out[m.end():]
    recs.reverse()
    return out, recs


def ensure_definition(funcs_dir, unity_dir, hook=DEFAULT_HOOK):
    """define the hook pointer once in the tree's runtime file; returns a note"""
    leaf = os.path.join(funcs_dir, 'sagas_dc_leaf.c')
    pat = re.compile(r'\(\*\s*%s\s*\)\s*\(' % re.escape(hook))
    if os.path.exists(leaf):
        t = read(leaf)
        if pat.search(t):
            return 'hook %s already defined in sagas_dc_leaf.c' % hook
        t = t.rstrip('\n') + ('\n/* gc-opt sc-hle: system-call HLE hook, set by the host (NULL = take the exception) */\n'
                              '__attribute__((visibility("default"))) int (*%s)(CPUState* ctx, u32 cia);\n' % hook)
        write_atomic(leaf, t)
        return 'hook %s defined in sagas_dc_leaf.c' % hook
    rt = os.path.join(funcs_dir, 'gcopt_rt.c')
    t = read(rt) if os.path.exists(rt) else '/* gc-opt runtime definitions (included by unity batch_0000.c) */\n'
    if not pat.search(t):
        t += '__attribute__((visibility("default"))) int (*%s)(CPUState* ctx, u32 cia);\n' % hook
        write_atomic(rt, t)
    b0 = os.path.join(unity_dir or '', 'batch_0000.c')
    if unity_dir and os.path.exists(b0) and 'gcopt_rt.c' not in read(b0):
        write_atomic(b0, read(b0).rstrip('\n') + '\n#include "%s"\n' % rt)
    return 'hook %s defined in gcopt_rt.c (included by unity batch_0000.c)' % hook
