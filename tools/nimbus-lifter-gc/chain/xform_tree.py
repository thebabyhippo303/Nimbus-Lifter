#!/usr/bin/env python3
"""port/tools/xform_tree.py (copy of perf/xform/xform.py, piece cpu_perf) TREE_DIR OUT_DIR MODE[,MODE] FUNC_NAME... | --all
Source transformations of DolRecomp-generated functions (the tree is only read; transformed copies
go to OUT_DIR/funcs/). Modes:
  restrict  'CPUState* ctx' -> 'CPUState* __restrict ctx' in the function definition: guest RAM
            (a separate heap object reached through ctx->ram) can then not alias the register file,
            so the compiler may keep guest registers in host registers across guest stores.
            Same semantics (RAM and CPUState never overlap).
  direct    every `bl TARGET` whose target starts a generated function calls that function
            directly (SAGAS_DC_TRY, core/tree/sagas_dc.h) and continues at the return label when it
            came back there; otherwise (disabled, HLE / store-D target, exception, cycle budget used,
            depth limit, the callee left elsewhere) it returns to the dispatcher exactly as before.
  fast      play-mode code shape (core/tree/sagas_fast.h): guest GPRs/FPRs/ps1 + CR/XER/CTR/LR/
            downcount in C locals (written back at returns/calls/helper boundaries), lazy CR for
            the canonical integer compare, per-instruction label-head ctx->pc stores dropped,
            FP-available test hoisted. A function the transform cannot prove is emitted unchanged.
"""
import os, re, sys
tree, out, modes = sys.argv[1], sys.argv[2], sys.argv[3].split(",")
names = sys.argv[4:]
if names == ["--all"]:
    names = sorted(f[:-2] for f in os.listdir(f"{tree}/funcs") if f.endswith(".c"))
os.makedirs(f"{out}/funcs", exist_ok=True)
have = set(f[:-2] for f in os.listdir(f"{tree}/funcs") if f.endswith(".c"))
BL = re.compile(r"(    // [0-9A-F]{8}: bl      0x([0-9A-F]{8})\n    \{\n            ctx->lr = 0x([0-9A-F]{8})u;\n"
                r"            ctx->pc = 0x\2u;\n)            return;\n    \}\n")
ndc = 0

# ---------------- fast mode (see sagas_fast.h) ----------------
# Helper classification by what a helper reads/writes of the cached state (cpu.h contracts):
#   "none": no cached field (RAM accessors return/take values and touch ram/reserve/counters;
#           ppc_fp_available_inline reads msr; ppc_fma/ppc_fctiw take values and write
#           fpscr + an out pointer)
#   "fp":   takes FPR indices, reads/writes ctx->fpr/ps1 (+fpscr)
#   "cr":   ppc_fcmp takes values, writes ctx->cr (+fpscr)
#   "all":  anything else called with ctx (loop helpers, psq, rfi, fallback, ...)
SF_NONE = {"mem_read8", "mem_read16", "mem_read32", "mem_read64",
           "mem_write8", "mem_write16", "mem_write32", "mem_write64",
           "ppc_fp_available_inline", "ppc_fma", "ppc_fctiw", "ppc_fres", "ppc_frsqrte",
           "ppc_ps_res", "ppc_ps_rsqrte", "ppc_trap_condition", "ppc_add_overflowed"}
SF_FP = {"ppc_fadds", "ppc_fsubs", "ppc_fmuls", "ppc_fadd", "ppc_fsub", "ppc_fmul", "ppc_fdiv",
         "ppc_fdivs", "ppc_frsp", "ppc_ps_add_op", "ppc_ps_sub_op", "ppc_ps_mul_op",
         "ppc_ps_div_op", "ppc_ps_madd_op", "ppc_ps_madds0", "ppc_ps_madds1", "ppc_ps_sum0",
         "ppc_ps_sum1", "ppc_ps_muls0", "ppc_ps_muls1", "ppc_ps_res_op", "ppc_ps_rsqrte_op"}
SF_CR = {"ppc_fcmp"}
SF_DEF = re.compile(r"^((?:static void loop_|void func_)([0-9A-F]+))\(CPUState\* (?:__restrict )?ctx\) \{", re.M)
SF_CMP = re.compile(
    r"\{[ \t]*\n[ \t]+(s32|u32) val_a = ([^;]+);\n[ \t]+(?:s32|u32) val_b = ([^;]+);\n"
    r"[ \t]+u32 cr_bits = 0;\n[ \t]+if \(val_a < val_b\)[ \t]+cr_bits \|= 0x8u;\n"
    r"[ \t]+if \(val_a > val_b\)[ \t]+cr_bits \|= 0x4u;\n"
    r"[ \t]+if \(val_a == val_b\) cr_bits \|= 0x2u;\n"
    r"[ \t]+cr_bits \|= \(ctx->xer >> 31\) & 1u;\n"
    r"[ \t]+ctx->cr = \(ctx->cr & ~\(0xFu << (\d+)\)\) \| \(cr_bits << (\d+)\);\n[ \t]*\}")
SF_BC = re.compile(r"bool cr_ok = \(\(\(sf_cr & 0x([0-9A-F]+)u\) != 0\) == (true|false)\);")
SF_DC = re.compile(r"if \(SAGAS_DC_TRY\(ctx, (0x[0-9A-F]+u), (func_[0-9A-F]+), (0x[0-9A-F]+u)\)\) goto (label_[0-9A-F]+);")
SF_FPA = re.compile(r"if \(!ppc_fp_available_inline\(ctx, (0x[0-9A-F]+u)\)\) return;")
SF_CALL = re.compile(r"\b([a-z_][a-z0-9_]*)\(ctx[,)]")
nfast = nfast_bail = 0

SF_TOK = re.compile(r"//[^\n]*|\"(?:\\.|[^\"\\])*\"|[{}();]")
SF_RW = re.compile(r"\b(sf_g\d+|sf_f\d+|sf_p\d+|sf_cr|sf_xer|sf_ctr|sf_lr|sf_dc)\b(\s*(?:\+\+|--|[+\-*/&|^%]?=))?")

def _sf_brace_end(src, i):
    """Index just past the '}' matching the '{' at src[i], skipping // comments and strings."""
    d = 0
    for m in SF_TOK.finditer(src, i):
        c = m.group(0)[0]
        if c == '{':
            d += 1
        elif c == '}':
            d -= 1
            if d == 0:
                return m.end()
    return -1

def _sf_stmts(body):
    """Split into chunks each ending at a ';' at paren depth 0 (comments/strings skipped)."""
    out, d, start = [], 0, 0
    for m in SF_TOK.finditer(body):
        c = m.group(0)
        if c == '(':
            d += 1
        elif c == ')':
            d -= 1
        elif c == ';' and d == 0:
            out.append(body[start:m.end()])
            start = m.end()
    if start < len(body):
        out.append(body[start:])
    return out

def _sf_rw(body):
    """name -> (written, read) for the sf_ locals, in one pass."""
    rw = {}
    for m in SF_RW.finditer(body):
        name, op = m.group(1), (m.group(2) or "").strip()
        if op.endswith('=') and body[m.end():m.end() + 1] == '=':
            op = ''                       # '==' comparison, not a write
        w, r = rw.get(name, (False, False))
        if op in ("++", "--") or (len(op) == 2 and op[1] == '='):
            rw[name] = (True, True)       # read-modify-write
        elif op == '=':
            rw[name] = (True, r)
        else:
            rw[name] = (w, True)
    return rw

def _sf_class(stmt):
    if "ctx" not in stmt:
        return None
    if re.search(r"ctx->(?:gpr|fpr|ps1)\[(?!\d+\])", stmt):
        return "all"
    cls = None
    for name in SF_CALL.findall(stmt):
        c = "none" if name in SF_NONE else "fp" if name in SF_FP else "cr" if name in SF_CR else "all"
        if c == "all":
            return "all"
        if cls is None or (cls == "none" and c != "none"):
            cls = c
        elif cls != "none" and c not in ("none", cls):
            return "all"          # fp+cr in one statement: flush everything (rare)
    return cls

def _sf_fn(orig, fid):
    """Transform one generated function (definition text incl. trailing '}'). None -> bail."""
    global nfast, nfast_bail
    # cache only the most-referenced registers: on hosts with few registers, caching the
    # whole file just trades ctx loads for stack spills around every call
    def _top(pat, src, k):
        cnt = {}
        for x in re.findall(pat, src):
            cnt[int(x)] = cnt.get(int(x), 0) + 1
        return sorted(sorted(cnt, key=lambda r: (-cnt[r], r))[:k])
    gpr = _top(r"ctx->gpr\[(\d+)\]", orig, 5)
    fpr = _top(r"ctx->fpr\[(\d+)\]", orig, 5)
    ps1 = sorted({int(x) for x in re.findall(r"ctx->ps1\[(\d+)\]", orig)} & set(fpr))
    has = {k: (f"ctx->{k}" in orig) for k in ("cr", "xer", "ctr", "lr", "downcount")}
    has_fpa = "ppc_fp_available_inline" in orig
    if orig.count("\nlabel_") < 10:
        nfast_bail += 1
        return None           # leaf functions: any per-entry caching is pure overhead
    mopen = orig.index('{')
    body = orig[mopen + 1:-1]                       # between outer braces ('}' is last char)
    # lazy CR: canonical integer compare blocks become pending-operand records
    cmp_fields = set()
    def cmp_sub(m):
        if m.group(4) != m.group(5):
            return m.group(0)
        field = (28 - int(m.group(4))) // 4
        cmp_fields.add(field)
        return ("{ sf_ca = (u32)(%s); sf_cb = (u32)(%s); sf_cso = (ctx->xer >> 31) & 1u;"
                " sf_crp = SF_CRP_PEND(%du, %d); }"
                % (m.group(2).strip(), m.group(3).strip(), field, 1 if m.group(1) == "s32" else 0))
    body, ncmp = SF_CMP.subn(cmp_sub, body)
    lazy = ncmp > 0 and has["cr"] and has["xer"]
    # Per-entry load/store of cached GPRs/FPRs pays only inside longer straight-line
    # functions; in call-heavy ones it is pure overhead per dispatch (measured, tests/
    # test_xform_fast.py bench). There, cache only the scalars (CR/XER/CTR/LR/downcount).
    _nlabels = body.count("\nlabel_")
    _ncall = body.count("SAGAS_DC_TRY(") + len(re.findall(
        r"\b(?:ppc_psq_load_inline|ppc_psq_store_inline|ppc_fallback_instruction|ppc_rfi|"
        r"ppc_mftb|ppc_tlbie|ppc_system_call_exception|loop_[0-9A-F]+)\(ctx", body))
    if not (_nlabels >= 20 and 6 * _ncall <= _nlabels):
        gpr, fpr, ps1 = [], [], []
    # drop label-head pc stores (indent 4, hex literal); keep exit/call/fall-off pc writes
    pcreads = [t for t in re.findall(r"ctx->pc[^;\n]*", body)
               if not t.startswith("ctx->pc =") and not t.startswith("ctx->pc)") and "==" not in t]
    if not pcreads:
        tail = re.search(r"(\n    ctx->pc = 0x[0-9A-F]+u;)\s*$", body)
        if tail:
            body = body[:tail.start(1)] + "\n\x00TAILPC\x00" + body[tail.end(1):]
        body = re.sub(r"^    ctx->pc = 0x[0-9A-F]+u;\n", "", body, flags=re.M)
        body = body.replace("\x00TAILPC\x00", tail.group(1).lstrip("\n") if tail else "")
    # FP-available hoist (msr can only change where sf_fpok is reset below)
    if has_fpa:
        body = SF_FPA.sub(r"if (!sf_fpok) { if (!ppc_fp_available_inline(ctx, \1)) return; sf_fpok = 1; }", body)
    # register/field renames (cached constant indices only; the rest stay in ctx)
    body = re.sub(r"ctx->gpr\[(\d+)\]",
                  lambda m: f"sf_g{m.group(1)}" if int(m.group(1)) in gpr else m.group(0), body)
    body = re.sub(r"ctx->fpr\[(\d+)\]",
                  lambda m: f"sf_f{m.group(1)}" if int(m.group(1)) in fpr else m.group(0), body)
    body = re.sub(r"ctx->ps1\[(\d+)\]",
                  lambda m: f"sf_p{m.group(1)}" if int(m.group(1)) in ps1 else m.group(0), body)
    for k, v in (("cr", "sf_cr"), ("xer", "sf_xer"), ("ctr", "sf_ctr"), ("lr", "sf_lr"),
                 ("downcount", "sf_dc")):
        if has[k]:
            body = re.sub(rf"ctx->{k}\b", v, body)
    # branch-on-CR-bit fusion against the pending compare
    if lazy:
        def bc_sub(m):
            mask = int(m.group(1), 16)
            if mask & (mask - 1):
                return m.group(0)
            p = mask.bit_length() - 1
            field, bit = (31 - p) // 4, (mask >> (28 - 4 * ((31 - p) // 4))) & 0xF
            d = {8: "SF_CR_BIT_LT()", 4: "SF_CR_BIT_GT()", 2: "SF_CR_BIT_EQ()"}.get(bit)
            if d is None:
                return m.group(0)
            return (f"bool cr_ok = (SF_CR_TEST({field}u, 0x{m.group(1)}u, {d}) == {m.group(2)});")
        body = SF_BC.sub(bc_sub, body)
    # per-statement flush/reload + CR materialisation points
    FL, RL, FFL, FRL, CFL, CRL, CRM = (f"SF_FLUSH_{fid}", f"SF_RELOAD_{fid}", f"SF_FFLUSH_{fid}",
                                       f"SF_FRELOAD_{fid}", f"SF_CFLUSH_{fid}", f"SF_CRELOAD_{fid}",
                                       f"SF_CRMAT_{fid}")
    def fp_partial(st):
        """(pre, post) FPR flush/reload for one FP helper stmt from its literal index
        args (dest first, then read operands), or None to fall back to the full set."""
        m = re.search(r"\b(ppc_[a-z0-9_]+)\(ctx, ([^;]*)\)", st)
        if not m or m.group(1) not in SF_FP:
            return None
        args, depth, cur = [], 0, ""
        for ch in m.group(2):
            if ch == '(':
                depth += 1
            elif ch == ')':
                depth -= 1
            if ch == ',' and depth == 0:
                args.append(cur.strip())
                cur = ""
            else:
                cur += ch
        args.append(cur.strip())
        idx = []
        for a in args:
            mm = re.fullmatch(r"(\d+)u?", a)
            if not mm:
                break
            idx.append(int(mm.group(1)))
        if not idx:
            return None
        dest, reads = idx[0], idx[1:]
        pre = "".join(f"ctx->fpr[{r}] = sf_f{r}; " for r in reads if r in fpr)
        pre += "".join(f"ctx->ps1[{r}] = sf_p{r}; " for r in reads if r in ps1)
        post = ""
        if dest in fpr:
            post += f" sf_f{dest} = ctx->fpr[{dest}];"
        if dest in ps1:
            post += f" sf_p{dest} = ctx->ps1[{dest}];"
        return pre, post
    chunks, bail = _sf_stmts(body), False
    for i, st in enumerate(chunks):
        cls = _sf_class(st)
        pre = post = ""
        # materialise before a pending compare is overwritten (only needed when a pending
        # compare for a different field could exist) or CR is otherwise read/written. The SO
        # bit is captured into sf_cso at the compare, so later XER writes need no trigger.
        if lazy and "SF_CR_TEST" not in st and (re.search(r"\bsf_cr\b", st)
                     or ("sf_ca = (u32)" in st and len(cmp_fields) > 1)):
            pre += CRM + "; "
        if cls in ("fp", "cr", "all"):
            if "goto " in st:
                bail = True
            mctrl = re.search(r"\b(?:if|for|while)\s*\(", st)
            if mctrl and '{' in st[st.find('(', mctrl.start()):]:
                bail = True       # reload after ';' would land inside a braced body
            if i + 1 < len(chunks) and chunks[i + 1].lstrip().startswith("else"):
                bail = True
            part = fp_partial(st) if cls == "fp" else None
            if part:
                pre += part[0]
                post = part[1]
            else:
                pre += {"fp": FFL, "cr": CFL, "all": FL}[cls] + "; "
                post = " " + {"fp": FRL, "cr": CRL, "all": RL}[cls] + ";"
            if cls == "all" and has_fpa:
                post += " sf_fpok = 0;"
        if has_fpa and re.search(r"ctx->msr\s*[^=]=[^=]", st):
            post += " sf_fpok = 0;"
        if pre or post:
            lead = re.match(r"(\s*(?:(?:\}|label_[0-9A-F]+:)\s*)*)", st)
            chunks[i] = lead.group(1) + pre + st[lead.end():] + post
    if bail:
        nfast_bail += 1
        return None
    body = "".join(chunks)
    # direct calls: one shared trampoline per function does flush -> SAGAS_DC_TRY ->
    # reload -> resume, so call-heavy functions do not inline a full write-back per bl
    dc_sites = []
    def dc_sub(m):
        n = len(dc_sites)
        dc_sites.append(n)
        return ("{ sf_tgt_ = %s; sf_fn_ = %s; sf_ret_ = %s; sf_site_ = %d;"
                " goto sf_dc_tramp_; sf_dcr_%d: if (sf_ok_) goto %s; }"
                % (m.group(1), m.group(2), m.group(3), n, n, m.group(4)))
    body = SF_DC.sub(dc_sub, body)
    tramp = ""
    if dc_sites:
        cases = " ".join(f"case {n}: goto sf_dcr_{n};" for n in dc_sites)
        tramp = (f"    sf_dc_tramp_: {FL}; sf_ok_ = SAGAS_DC_TRY(ctx, sf_tgt_, sf_fn_, sf_ret_);"
                 f" {RL};{' sf_fpok = 0;' if has_fpa else ''}"
                 f" switch (sf_site_) {{ {cases} default: goto sf_epilogue_; }}\n")
    # every return leaves through one shared flush epilogue (identity for the entry-switch
    # default); a per-return flush would duplicate the write-back at every cold return site
    body = re.sub(r"\breturn;", "goto sf_epilogue_;", body)
    # locals + macros. The exit/all flush writes back only registers this function's own
    # code writes (a register it never writes cannot diverge from ctx between reloads);
    # reloads refresh only registers it reads. FP helpers index the FPR file themselves,
    # so their flush/reload keep the full used set.
    _rwmap = _sf_rw(body)
    def _wr(name):
        return _rwmap.get(name, (False, False))
    decl, fw, rw = [], [], []
    if gpr:
        decl.append("    u32 " + ", ".join(f"sf_g{r} = ctx->gpr[{r}]" for r in gpr) + ";\n")
        for r in gpr:
            wr, rd = _wr(f"sf_g{r}")
            if wr:
                fw.append(f"ctx->gpr[{r}] = sf_g{r};")
            if rd:
                rw.append(f"sf_g{r} = ctx->gpr[{r}];")
    ffw, frw, ffw_w = [], [], []
    if fpr:
        decl.append("    f64 " + ", ".join(f"sf_f{r} = ctx->fpr[{r}]" for r in fpr) + ";\n")
        ffw += [f"ctx->fpr[{r}] = sf_f{r};" for r in fpr]
        frw += [f"sf_f{r} = ctx->fpr[{r}];" for r in fpr]
        ffw_w += [f"ctx->fpr[{r}] = sf_f{r};" for r in fpr if _wr(f"sf_f{r}")[0]]
    if ps1:
        decl.append("    f64 " + ", ".join(f"sf_p{r} = ctx->ps1[{r}]" for r in ps1) + ";\n")
        ffw += [f"ctx->ps1[{r}] = sf_p{r};" for r in ps1]
        frw += [f"sf_p{r} = ctx->ps1[{r}];" for r in ps1]
        ffw_w += [f"ctx->ps1[{r}] = sf_p{r};" for r in ps1 if _wr(f"sf_p{r}")[0]]
    scalars = [("cr", "sf_cr"), ("xer", "sf_xer"), ("ctr", "sf_ctr"), ("lr", "sf_lr")]
    sc = [(k, v) for k, v in scalars if has[k]]
    if sc:
        decl.append("    u32 " + ", ".join(f"{v} = ctx->{k}" for k, v in sc) + ";\n")
        for k, v in sc:
            wr, rd = _wr(v)
            if k == "cr" and lazy:
                wr = rd = True        # CRMAT writes sf_cr; SF_CR_TEST reads it in the header macro
            if wr:
                fw.append(f"ctx->{k} = {v};")
            if rd:
                rw.append(f"{v} = ctx->{k};")
    if has["downcount"]:
        decl.append("    s64 sf_dc = ctx->downcount;\n")
        wr, rd = _wr("sf_dc")
        if wr:
            fw.append("ctx->downcount = sf_dc;")
        if rd:
            rw.append("sf_dc = ctx->downcount;")
    if has["cr"] or lazy:
        decl.append("    u32 sf_ca = 0, sf_cb = 0, sf_cso = 0, sf_crp = 0;\n")
    if has_fpa:
        decl.append("    int sf_fpok = 0;\n")
    if dc_sites:
        decl.append("    u32 sf_tgt_ = 0, sf_ret_ = 0; void (*sf_fn_)(CPUState*) = 0;"
                    " int sf_site_ = 0, sf_ok_ = 0;\n")
    crmat = ("do { if (sf_crp) { u32 b_ = sf_cso; "
             "if (SF_CR_BIT_LT()) b_ |= 8u; if (SF_CR_BIT_GT()) b_ |= 4u; if (sf_ca == sf_cb) b_ |= 2u; "
             "u32 sh_ = 28u - 4u * SF_CRP_FIELD(sf_crp); "
             "sf_cr = (sf_cr & ~(0xFu << sh_)) | (b_ << sh_); sf_crp = 0; } } while (0)"
             if lazy else "do { } while (0)")
    pre = (f"#define {CRM} {crmat}\n"
           f"#define {FL} do {{ {CRM}; {' '.join(fw + ffw_w)} }} while (0)\n"
           f"#define {RL} do {{ {' '.join(rw + frw)} }} while (0)\n"
           f"#define {FFL} do {{ {' '.join(ffw)} }} while (0)\n"
           f"#define {FRL} do {{ {' '.join(frw)} }} while (0)\n"
           f"#define {CFL} do {{ {CRM}; {'ctx->cr = sf_cr;' if has['cr'] else ''} }} while (0)\n"
           f"#define {CRL} do {{ {'sf_cr = ctx->cr;' if has['cr'] else ''} }} while (0)\n")
    post = "".join(f"#undef {m}\n" for m in (CRM, FL, RL, FFL, FRL, CFL, CRL))
    nfast += 1
    return (pre + orig[:mopen + 1] + "\n" + "".join(decl) + body
            + f"    sf_epilogue_: {FL}; return;\n" + tramp + "}\n" + post)

def sf_transform(src):
    parts, pos = [], 0
    for m in SF_DEF.finditer(src):
        end = _sf_brace_end(src, m.end() - 1)
        if end < 0:
            break
        new = _sf_fn(src[m.start():end], m.group(2))
        parts.append(src[pos:m.start()])
        parts.append(new if new is not None else src[m.start():end])
        pos = end
    parts.append(src[pos:])
    return "".join(parts)
# ---------------- end fast mode ----------------

hdr = os.path.abspath(f"{tree}/generated.h")
n = 0
for name in names:
    src = open(f"{tree}/funcs/{name}.c").read()
    src = src.replace('#include "../generated.h"', f'#include "{hdr}"')
    if "restrict" in modes:
        src, k = re.subn(r"^void (func_[0-9A-F]+)\(CPUState\* ctx\) \{", r"void \1(CPUState* __restrict ctx) {", src, flags=re.M)
        n += k
    if "direct" in modes:
        def sub(m):
            global ndc
            tgt, ret = m.group(2), m.group(3)
            if f"func_{tgt}" not in have or f"label_{ret}:" not in src: return m.group(0)
            ndc += 1
            return (m.group(1) + f"            if (SAGAS_DC_TRY(ctx, 0x{tgt}u, func_{tgt}, 0x{ret}u)) goto label_{ret};\n"
                    "            return;\n    }\n")
        src = BL.sub(sub, src)
        src = src.replace(f'#include "{hdr}"', f'#include "{hdr}"\n#include "sagas_dc.h"', 1)
    if "fast" in modes:
        src = sf_transform(src)
        src = src.replace(f'#include "{hdr}"', f'#include "{hdr}"\n#include "sagas_fast.h"', 1)
    open(f"{out}/funcs/{name}.c", "w").write(src)
print(f"xform: {len(names)} functions, {n} definitions changed, {ndc} bl sites direct"
      + (f", {nfast} functions fast ({nfast_bail} left untransformed)" if "fast" in modes else "")
      + f" ({','.join(modes)}) -> {out}/funcs")
