#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""arm_fold.py SRC.c DST.c: the plain-C (non-x86) copy of a hand-folded source (plan C4).

A hand-folded function file carries x86 vector code beside its scalar paths: `#include <immintrin.h>`, __m256/__m128 typed
helpers, _mm*/_mm256* macros. On x86-64-v2 base builds those helpers compile but are never referenced (the scalar path runs,
proven exact by kit/chain/base_checks_game.sh); on AArch64 the header and the types do not exist, so the file does not even
parse. This tool wraps every run of x86 lines in `#if defined(__x86_64__)` ... `#endif`, extending a run over brace-balanced
function bodies and `\\`-continued macros, and leaves every other line byte for byte. It changes nothing on x86 (the guard is
true there) and makes the file identical to the scalar base-core text on every other ISA. Prints the line ranges it guarded.
Lines already inside an x86-only preprocessor block (`#if defined(__AVX2__)`, `__FMA__`, `__x86_64__`, `__SSE*`) are left
alone: the compiler drops them on AArch64. Exit 1 when the result still names an x86 intrinsic outside a guard.

arm_fold.py --shim NAME,NAME SRC.c DST.c: the same file for a build with work/android/arm/simd-shim on the include path. The
vector code stays: it compiles through SIMDe, and an unreferenced static native costs nothing. Each NAME gets its
NIMBUS_AVX2_NATIVE() gate removed, so that native runs on ARM; every other native keeps the gate, which is 0 there.
n608 is the native written inline in func_801AB608. x86 fastmem asm text and weak markers no ARM core needs are handled here too.
"""
import re, sys
X86 = re.compile(r'<(imm|x86|avx|avx2|fma|smm|emm|pmm|tmm|nmm|wmm)intrin\.h>|_mm_[a-z]|_mm256_|__m128|__m256|__builtin_ia32|_MM_[A-Z]|_CMP_[A-Z]')
GUARD = re.compile(r'^\s*#\s*(if|elif|ifdef)\b.*(__x86_64__|__AVX2__|__FMA__|__SSE|_M_X64|__i386__)')
PP = re.compile(r'^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b')
SHIM = None
if sys.argv[1] == '--shim': SHIM = [x for x in sys.argv[2].split(',') if x]; del sys.argv[1:3]
src, dst = sys.argv[1], sys.argv[2]
text0 = open(src).read()
# x86 register-class asm constraints ("x" = an SSE register, used as an optimisation barrier that keeps a value in an FP register,
# e.g. sagas_dc.h `__asm__("" : "+x"(z))`): the same barrier on AArch64 is "w" (an FP/SIMD register). Replaced by a per-ISA macro
# (defined once, right after the first preprocessor line of the file); the asm text is empty, so the barrier's effect is identical.
BARRIER = re.compile(r'__asm__\s*\(\s*""\s*:\s*"\+x"\s*\((\w+)\)\s*\)')
# AArch64 selects -fma() as fnmadd, which gives +0 on an exact zero where PowerPC and x86 give -0: the barrier keeps the two apart.
text0 = text0.replace('*output = negative ? -r : r;', ('NIMBUS_FP_BARRIER(r); ' if 'define NIMBUS_FP_BARRIER' in text0 else '__asm__("" : "+x"(r)); ') + '*output = negative ? -r : r;')
if BARRIER.search(text0) and 'define NIMBUS_FP_BARRIER' not in text0:
    text0 = BARRIER.sub(r'NIMBUS_FP_BARRIER(\1)', text0)
    macro = ('/* kit/chain/arm_fold.py: the "+x" (SSE register) asm barrier of this file, per ISA */\n#if defined(__x86_64__)\n'
             '#define NIMBUS_FP_BARRIER(v) __asm__("" : "+x"(v))\n#else\n#define NIMBUS_FP_BARRIER(v) __asm__("" : "+w"(v))\n#endif\n')
    ls = text0.split('\n'); k = next((i for i, l in enumerate(ls) if l.startswith('#')), 0)
    # after an include guard's #define, else before the first preprocessor line
    if k + 1 < len(ls) and ls[k].lstrip().startswith('#ifndef') and ls[k + 1].lstrip().startswith('#define'): k += 2
    ls.insert(k, macro.rstrip('\n')); text0 = '\n'.join(ls)
if SHIM is not None:
    done = []
    for name in SHIM:
        if name == 'n608':
            t, k = re.subn(r'#if defined\(__AVX2__\)  /\* base core: the inline native needs AVX2 \*/', '#if defined(__AVX2__) || defined(__aarch64__)  /* base core: the inline native needs AVX2; SIMDe on ARM */', text0)
        else:
            t, k = re.subn(r'NIMBUS_AVX2_NATIVE\((' + re.escape(name) + r'\([^()]*\))\)', r'\1', text0)
        text0 = t
        if k: done.append(f'{name} x{k}')
    # rv5780's fastmem accessors are movbe text: ARM takes the file's plain accessors, downcount current at every access
    text0, k = re.subn(r'#if defined\(SAGAS_FM_LOAD\) && !defined\(SAGAS_NO_FASTMEM\)', '#if defined(__x86_64__) && defined(SAGAS_FM_LOAD) && !defined(SAGAS_NO_FASTMEM)', text0)
    if k: done.append(f'x86 accessors x{k}')
    # sagas_rsc_noop: Sagas always has these symbols. Weak references need a GOT load and a null test on every call.
    text0, k = re.subn(r'^(extern int hy_80240FFC\(CPUState\*\)|extern int \(\*const hy_fn_table\[\]\)\(CPUState\*\)|extern int hy_depth) __attribute__\(\(weak\)\);$',
                       '#if defined(__aarch64__)\n\\1;\n#else\n\\1 __attribute__((weak));\n#endif', text0, flags=re.M)
    if k: done.append(f'strong x{k}')
    open(dst, 'w').write(text0)
    print(f'{src.rsplit("/", 1)[-1]}: shim, ' + (', '.join(done) or 'barriers only'))
    sys.exit(0)
lines = text0.split('\n')
# preprocessor nesting: which lines sit inside an x86-only block (its #if .. matching #endif, the #else part excluded)
inside = [False] * len(lines); stack = []   # (is_x86_block, currently_in_true_part)
for i, l in enumerate(lines):
    m = PP.match(l)
    if m:
        k = m.group(1)
        if k in ('if', 'ifdef', 'ifndef'): stack.append([bool(GUARD.match(l)), True])
        elif k == 'elif' and stack: stack[-1] = [bool(GUARD.match(l)), True]
        elif k == 'else' and stack: stack[-1][1] = False
        elif k == 'endif' and stack: stack.pop()
        inside[i] = any(s[0] and s[1] for s in stack[:-1]) if k == 'endif' else any(s[0] and s[1] for s in stack)
        continue
    inside[i] = any(s[0] and s[1] for s in stack)
# Top-level functions (a `{` ... `}` range at brace depth 0) that use x86 vector values in their body without naming them on
# every line (Sagas nim_dg_entry.inc's nim_dg_mx: __m256d locals, then plain-C lines that read the lanes): the whole function
# goes under the guard. Such a function is never referenced on the scalar path (it did not compile into the x86-64-v2 base
# cores either: clang skips the codegen of unreferenced static functions, so their intrinsics never failed there).
def strip(l): return re.sub(r'"(\\.|[^"\\])*"|\'(\\.|[^\'\\])*\'|//.*$', '', l)
funcs = []; depth = 0; start = None
for i, l in enumerate(lines):
    if PP.match(l): continue
    c = strip(l)
    for ch in c:
        if ch == '{':
            if depth == 0: start = i
            depth += 1
        elif ch == '}':
            depth -= 1
            if depth == 0 and start is not None: funcs.append((start, i)); start = None
whole = set()
for a_, b_ in funcs:
    body = range(a_, b_ + 1)
    if any(X86.search(lines[k]) and not inside[k] and not PP.match(lines[k]) for k in body):
        sig = a_
        while sig > 0 and lines[sig - 1].strip() and not lines[sig - 1].strip().endswith(('}', ';', '/')) and not PP.match(lines[sig - 1]): sig -= 1
        # the signature may sit on the `{` line or the lines just above (attributes / return type)
        if any(X86.search(lines[k]) for k in range(sig, a_ + 1)) or not all(X86.search(lines[k]) or not strip(lines[k]).strip() for k in body if X86.search(lines[k]) is None and strip(lines[k]).strip() and lines[k].strip() not in ('{', '}')):
            whole.update(range(sig, b_ + 1))
# Transitive: a top-level function whose body names a guarded function or a macro defined in a guarded line is guarded too
# (Sagas nim_dg_entry / nim_dg_bone call nim_dg_mx; their callers reach them only through NIMBUS_AVX2_NATIVE(), 0 without AVX2).
# A function still needed on the scalar path would then fail to compile as undeclared: visible, never silent.
NAME = re.compile(r'\b([A-Za-z_]\w*)\s*\(')
EXPORT = re.compile(r'^(?:void|int)\s+(func_[0-9A-Fa-f]{8})\s*\(')   # the exported guest entries: never guarded
def guarded_names():
    names = set()
    for a_, b_ in funcs:
        if a_ in whole or any(k in whole for k in range(a_, b_ + 1)):
            for k in range(max(0, a_ - 3), a_ + 1):
                for m in NAME.finditer(strip(lines[k])):
                    if m.group(1) not in ('if', 'while', 'for', 'switch', 'return', 'sizeof', '__attribute__', 'inline', 'static', 'defined'): names.add(m.group(1)); break
    return names
def refs(k):   # names called on line k, a NIMBUS_AVX2_NATIVE(...) wrapper's content left out (it is 0 without AVX2)
    t = strip(lines[k])
    while True:
        j = t.find('NIMBUS_AVX2_NATIVE(')
        if j < 0: break
        d = 0; e = j + len('NIMBUS_AVX2_NATIVE(')
        for e in range(j + len('NIMBUS_AVX2_NATIVE('), len(t)):
            if t[e] == '(': d += 1
            elif t[e] == ')':
                if d == 0: break
                d -= 1
        t = t[:j] + '0' + t[e + 1:]
    return [m.group(1) for m in NAME.finditer(t)]
n = len(lines)
while True:
    names = guarded_names(); grew = False
    for a_, b_ in funcs:
        if a_ in whole: continue
        if any(r in names for k in range(a_, b_ + 1) if not PP.match(lines[k]) and not inside[k] for r in refs(k)):   # lines already inside an x86-only #if block do not count
            sig = a_
            while sig > 0 and lines[sig - 1].strip() and not lines[sig - 1].strip().endswith(('}', ';', '/')) and not PP.match(lines[sig - 1]): sig -= 1
            if any(EXPORT.match(lines[k]) for k in range(sig, a_ + 1)):
                sys.exit(f'{src}: the exported entry at line {sig + 1} references an x86-only function outside NIMBUS_AVX2_NATIVE(): needs a hand-written scalar path')
            whole.update(range(sig, b_ + 1)); grew = True
    if not grew: break
out = []; i = 0; ranges = []
def x86(i): return i < n and not inside[i] and not PP.match(lines[i]) and (X86.search(lines[i]) is not None or i in whole)
while i < n:
    if not x86(i):
        out.append(lines[i]); i += 1; continue
    start = i; depth = 0; j = i
    while j < n:
        l = lines[j]
        code = re.sub(r'"(\\.|[^"\\])*"|\'(\\.|[^\'\\])*\'|//.*$', '', l)   # braces inside strings / comments do not count
        depth += code.count('{') - code.count('}')
        cont = l.rstrip().endswith('\\')
        j += 1
        if depth <= 0 and not cont:
            # extend over the next line when it is x86 too (one guard for the whole run)
            if x86(j): continue
            break
    # a run must not swallow a preprocessor line of an unrelated block or leave an unbalanced body
    if depth > 0: sys.exit(f'{src}: unbalanced braces in the x86 run starting at line {start + 1}')
    out.append('#if defined(__x86_64__)   /* kit/chain/arm_fold.py: x86 vector code, absent on other ISAs */')
    out.extend(lines[start:j]); out.append('#endif   /* arm_fold.py */')
    ranges.append((start + 1, j)); i = j
text = '\n'.join(out)
open(dst, 'w').write(text)
# verification: re-run the scan on the result (guards included): every x86 line must now be inside an x86-only block
chk = text.split('\n'); st = []; bad = []
for i, l in enumerate(chk):
    m = PP.match(l)
    if m:
        k = m.group(1)
        if k in ('if', 'ifdef', 'ifndef'): st.append([bool(GUARD.match(l)), True])
        elif k == 'elif' and st: st[-1] = [bool(GUARD.match(l)), True]
        elif k == 'else' and st: st[-1][1] = False
        elif k == 'endif' and st: st.pop()
        continue
    if X86.search(l) and not any(s[0] and s[1] for s in st): bad.append(i + 1)
print(f'{src.rsplit("/", 1)[-1]}: {len(ranges)} x86 runs guarded {ranges}' + (f'; UNGUARDED lines left: {bad}' if bad else ''))
sys.exit(1 if bad else 0)
