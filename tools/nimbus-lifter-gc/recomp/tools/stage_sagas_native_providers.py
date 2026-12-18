# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Stage c18p4's proven C provider layout without importing compiled objects.

This is an experimental private registry transform. Every provider C byte must
be reproducible from a pinned green-stage source and owned source transforms.
The original registry, original C inputs, and c18p4 cache are never modified.
No generated guest-function C is read or copied.
"""

from recomp.workspace import PACKAGE_ROOT
import argparse
import copy
import hashlib
import json
from pathlib import Path
import re
import sqlite3
import subprocess

from recomp import VERSION
from recomp import replacements
from recomp.backend.include_overlay import preflight, _interface, _DIRECTIVE, _LITERAL, _SYSTEM
from recomp.runtime_identity import runtime_kind
from recomp.tools.stage_sagas_r30_repair import verify_guest_dol, DOL_SHA256


SAGAS = Path.home() / "sagas-gpu-test"
CORE = SAGAS / "llvm-core-20261022"
PLAN = CORE / "PLAN.json"
BUILD = CORE / "c18p4/BUILD.json"
FUNCTIONS = CORE / "FUNCTION_MANIFEST.json"
TUNING = CORE / "TUNING.json"
DIRECTLINK = SAGAS / "core-opt-20261021/tools/cg/directlink_transform.py"
ADAPTER_SNAPSHOT = SAGAS / "nimbus-registry-audit-q3_sau7k/snapshot/db/tweaked.sqlite"
PINNED = {
    PLAN: "74ce3c6feec18d45cfaf14910d81e0c526c35b468604d1a129d538ac92c35caa",
    BUILD: "f5287475f8f8c448d4e3ce8db44b47122d4144c7c8db7c01a7a692b70f54b783",
    FUNCTIONS: "ca28421a716217a8884685f3ef71637834bdc747e4a00d37cb2eafb49ba53c00",
    TUNING: "aee41008d9a6b1e8733398dbf8486b8e9d4b3d59e1fccce990867d54b1a144a9",
    DIRECTLINK: "4f56d07a07a387a6f2aa1bdda57351ec018ec7842514fae383fb714e9af0e718",
}
GREEN_RECEIPTS = {
    SAGAS / "native-modules-all-20261020/candidate/BUILD.json":
        "1951e4e0e8d6ffab547335d6de1433ab82d67ed22bc408245dfee008b15bbbc4",
    SAGAS / "matrix-stack-native-20261020/candidate/BUILD.json":
        "55bc5ab349cf62f3635eeb3886105a32d2da882b9b53a1a0df363f1ded0b3df5",
    SAGAS / "native-draw-prepare-20261020/candidate/BUILD.json":
        "457a7c1d3d685758c6b2e23a2cf4661c61ea6dc3655c818a3de875c96bc4d6b3",
    SAGAS / "hybrid-refresh-20261021/candidate/BUILD.json":
        "ba18d77ba619c4cacf25c4571825c9286c95b4d66cc608ea9be925db9c617847",
    SAGAS / "native-data-math-20261020/candidate/BUILD.json":
        "e831c94eaae4a2ebac55c4a55a17b50b95fb9e6b430ac41e72b046c982fc4aeb",
    SAGAS / "native-matrix-handoff-20261020/candidate/BUILD.json":
        "f14810f94e2f2a88c7b9d8f4e6fc1c3c871ba840faf55ba73f9773be932fbb8d",
    SAGAS / "native-drawmesh-20261020/candidate/BUILD.json":
        "3c7f9578b64b645bd49fea259d29c97af462e3033c1b6a3d6c091fc85468e91a",
}
EXTRA_OWN_HEADERS = {
    SAGAS / "hybrid-modular-next-20261021/new_declarations.h":
        "e6df6e08415c187f7ad982fe3df5520d1d3a4bfb42287314c18d593ba676c0e9",
    SAGAS / "native-mesh-submit-20261020/drawmesh_adapter.h":
        "fbde4e0aed8f43a8888bbfbd810ec30aaec4a8db235a24da6c79e31efa600699",
}
GREEN_STAGES = frozenset((
    "native-modules-all-20261020", "hybrid-modular-next-20261021",
    "hybrid-refresh-20261021", "llvm-core-20261022",
    "native-draw-prepare-20261020", "matrix-stack-native-20261020",
    "native-mesh-submit-20261020", "native-matrix-handoff-20261020",
    "native-data-math-20261020",
))
PROVIDER_MAP_SHA256 = "d906f420df84a7ebcd59b8d93705c273880aaf3c344383b3a19de699ec942bd2"
PROVIDER_ROSTER_SHA256 = "49748d8d34dacffd44e77bdce898485474c0408740e926ea1a2ee6c1e79466ec"
SIX = {"native_matrix.o": 20, "native_random.o": 18, "native_texture.o": 20,
       "native_pool.o": 10, "native_spatial.o": 3, "native_renderstate.o": 48}
SUPPORT = {"native_modules": "native_modules.o",
           "draw_prepare": "native_draw_prepare.o",
           "mesh_publish": "mesh_publish.o"}
R30_CACHE_SHA256 = "401ad8fd0fb42d260ea6b10285b317d1e7c0c05fca4de19d800dec59e9830625"
R30_DECLARATION = (b"static void tw_impl_802A3370(CPUState* ctx, GPTR l_arg0, s32 l_arg1, s32 l_arg2)\n"
                   b"{\n    s16 l_tex;\n    s32 l_old;\n")
R30_REPAIRED = (b"static void tw_impl_802A3370(CPUState* ctx, GPTR l_arg0, s32 l_arg1, s32 l_arg2)\n"
                b"{\n    s16 l_tex;\n    s32 l_old = (s32)ctx->gpr[30];\n")
ODD_C_ORIGIN = SAGAS / "native-modules-all-20261020/families/.c"
ODD_C_GREEN_SHA256 = "6edb74f8ec2c6d449428ac79b802e5213a10db491df7d3b6fba6d1d1017e1370"
ODD_C_CACHED_SHA256 = "b6313fa250d33a653ccc61aeecdbee1d02ca34ff9116fe02b86559d256aba0d1"
INTERFACES = frozenset(("cpu.h", "types.h", "nimbus_types.h", "generated.h",
                        "hy_rt.h", "tw_prelude.h", "native_mesh_api.h"))
FP_FIXES = (
    ("for(int i=0;i<nf && i<8;i++){ctx->fpr[1+i]=fa[i];ctx->ps1[1+i]=fa[i];}",
     "if(nf>0)hy_fp_claim(ctx);for(int i=0;i<nf && i<8;i++){ctx->fpr[1+i]=fa[i];ctx->ps1[1+i]=fa[i];}"),
    ("unit_call(c,t,ni,ia,nf,fa);return c->fpr[1];",
     "unit_call(c,t,ni,ia,nf,fa);hy_fp_claim(c);return c->fpr[1];"),
    ("ctx->fpr[1] = HY_F64_OF_F32(HY_CANON32(r)); ctx->ps1[1] = ctx->fpr[1];  /* T5n */",
     "hy_fp_claim(ctx); ctx->fpr[1] = HY_F64_OF_F32(HY_CANON32(r)); ctx->ps1[1] = ctx->fpr[1];  /* T5n */"),
)
FP_HEADER_FIXES = (
    ("for(int i=0;i<nf&&i<8;i++){c->fpr[1+i]=fa[i];c->ps1[1+i]=fa[i];}",
     "if(nf>0)hy_fp_claim(c);for(int i=0;i<nf&&i<8;i++){c->fpr[1+i]=fa[i];c->ps1[1+i]=fa[i];}"),
    ("nm_call(c,t,ni,ia,nf,fa,fn,i);return c->fpr[1];",
     "nm_call(c,t,ni,ia,nf,fa,fn,i);hy_fp_claim(c);return c->fpr[1];"),
)
FP_HEADER_ORIGINS = {
    SAGAS / "hybrid-modular-next-20261021/native_modules.h":
        ("bd7b8a14d32e60b6b9ba19b9be378f9e0f1182268f3f633c8f3637989b06665a",
         "da56304e4dde2927f2bd7ebfbbda9832df737344438a7108ba012e4221a0f919"),
    SAGAS / "native-modules-all-20261020/native_modules.h":
        ("35a24c6eee41d49104ef5c7b5ce83dc4ebea9175fa8b78af9597d14f2af7d329",
         "7df2ed20579bc94fc0efd99acfc02946f96c5233d37f292ef9776b653e3236a9"),
}
DIRECT_CALL = re.compile(
    r'\bhy_call_([ivlf])\(\s*ctx\s*,\s*(\(GPTR\)\s*|\(u32\)\s*)?0x([0-9A-Fa-f]{8})u?\s*,'
    r'|\bhy_call_([ivlf])\(\s*ctx\s*,\s*\(GPTR\)\(\(\(GPTR\)\(0x([0-9A-Fa-f]{8})u?\)\)\)\s*,')
NATIVE_CALL = re.compile(r'\bhy_call_([vifl])\(\s*ctx\s*,\s*0x([0-9A-Fa-f]+)u\s*,')
INCLUDE = re.compile(r'^\s*#include\s+"([^"]+)"', re.M)
HY_SYMBOL = re.compile(r'\bhy_([0-9A-F]{8})\b')


def digest(data):
    return hashlib.sha256(data).hexdigest()


def file_hash(path):
    return digest(Path(path).read_bytes())


def pinned_metadata():
    for path, expected in PINNED.items():
        if file_hash(path) != expected:
            raise ValueError(f"accepted green/c18p4 metadata changed: {path}")
    return (json.loads(PLAN.read_bytes()), json.loads(BUILD.read_bytes()),
            json.loads(FUNCTIONS.read_bytes()), json.loads(TUNING.read_bytes()))


def provider_roster(plan, build, functions, registry_addresses, *, nm="nm"):
    """Read ELF symbol tables only; bind every wrapper to one pinned object."""
    selected = {int(row["address"], 16): row["replacement_index"]
                for row in functions["rows"] if row["replacement_index"] is not None}
    if (len(selected) != 5935 or set(selected) != set(registry_addresses) or
            any(selected[address] != index for index, address in enumerate(registry_addresses))):
        raise ValueError("c18p4 and private replacement indices differ")
    provided = {}
    jobs = {}
    for job in plan["jobs"]:
        if job["kind"] != "native":
            continue
        output = CORE / "c18p4" / job["output"]
        if not output.is_file():
            continue  # missing providers fail the complete roster check below
        result = subprocess.run([nm, "-g", "--defined-only", str(output)],
                                capture_output=True, text=True, check=True)
        symbols = {int(address, 16) for address in HY_SYMBOL.findall(result.stdout)}
        if symbols:
            expected = build["object_sha256"].get(str(output))
            if expected is None or file_hash(output) != expected:
                raise ValueError(f"c18p4 provider object differs from BUILD receipt: {output}")
            jobs[job["output"]] = job
        for address in symbols:
            if address in provided:
                raise ValueError(f"duplicate c18p4 hy symbol: 0x{address:08X}")
            provided[address] = job
    if set(provided) != set(selected) or len(jobs) != 143:
        raise ValueError("c18p4 native providers do not cover 5,935 entries exactly once")
    triples = sorted((f"0x{address:08X}", job["output"], job["source"])
                     for address, job in provided.items())
    mapping_hash = digest(json.dumps(triples, separators=(",", ":")).encode())
    sources = sorted({job["source"] for job in provided.values()})
    roster_hash = digest(json.dumps(sources, separators=(",", ":")).encode())
    if mapping_hash != PROVIDER_MAP_SHA256 or roster_hash != PROVIDER_ROSTER_SHA256:
        raise ValueError("c18p4 provider layout changed")
    for basename, count in SIX.items():
        if sum(Path(job["output"]).name == basename for job in provided.values()) != count:
            raise ValueError(f"specialized provider address count changed: {basename}")
    if sum("native_families_" in name for name in jobs) != 29:
        raise ValueError("c18p4 family shard count changed")
    return provided, jobs, mapping_hash, roster_hash


def cloned_path(original):
    original = Path(original).resolve()
    return CORE / "sources/deps" / digest(str(original).encode())[:12] / original.name


def original_for_cached(plan):
    paths = {}
    for original in plan["source_pins"]:
        source = Path(original)
        cached = cloned_path(source)
        if cached in paths and paths[cached] != source:
            raise ValueError(f"ambiguous c18p4 cloned source: {cached}")
        paths[cached] = source
    return paths


def clone_includes(source, plan, source_text=None):
    """Reproduce prepare.py's include-path rewrite without opening includes."""
    source = Path(source)
    search = [Path(directory) for directory in plan["include_dirs"]]
    def replace(match):
        name = Path(match[1])
        candidates = ([name] if name.is_absolute() else
                      [source.parent / name, *(directory / name for directory in search)])
        target = next((path for path in candidates if path.is_file()), None)
        if target is None:
            return match[0]
        return f'#include "{cloned_path(target)}"'
    return INCLUDE.sub(replace, source.read_text() if source_text is None else source_text)


def is_c_implementation(source, original, green_sha256):
    """One historical empty-family C filename has no pathlib suffix."""
    source, original = Path(source), Path(original)
    if source.suffix == ".c":
        return True
    if (source.name == ".c" and original == ODD_C_ORIGIN and
            green_sha256 == ODD_C_GREEN_SHA256 and source == cloned_path(original)):
        return True
    return False


def read_addition_adapters(plan):
    """Recover only 25 PLAN-pinned game-derived adapter bytes in one RO txn."""
    additions = plan.get("additions")
    if not isinstance(additions, list) or len(additions) != 25 or not ADAPTER_SNAPSHOT.is_file():
        raise ValueError("complete private tweaked-adapter snapshot is unavailable")
    wal = Path(str(ADAPTER_SNAPSHOT) + "-wal")
    before = {str(path): file_hash(path) for path in (ADAPTER_SNAPSHOT, wal) if path.is_file()}
    results = {}
    database = sqlite3.connect(f"file:{ADAPTER_SNAPSHOT}?mode=ro", uri=True)
    database.row_factory = sqlite3.Row
    try:
        database.execute("BEGIN")
        for row in additions:
            address = int(row["address"], 16)
            path = Path(row["source"])
            if (path != CORE / "sources" / f"new_{address:08X}.c" or
                    plan["source_pins"].get(str(path)) != row["adapter_sha256"] or
                    row["test"].get("verdict") != "pass" or
                    row["test"].get("n_cases") != row["test"].get("n_pass") or
                    row["test"].get("n_cases", 0) < 256):
                raise ValueError(f"PLAN addition lacks exact adapter/test binding: {row['address']}")
            tweak = database.execute(
                "SELECT tw_c,tw_c_sha256,solved_src_sha256,status FROM tweaked WHERE tweak_id=?",
                (row["tweak_id"],)).fetchone()
            if (tweak is None or tweak["status"] != "ok" or
                    tweak["solved_src_sha256"] != row["source_sha256"] or
                    tweak["tw_c_sha256"] != row["adapter_sha256"] or
                    digest(tweak["tw_c"]) != row["adapter_sha256"]):
                raise ValueError(f"SQLite adapter bytes differ from pinned tweak: {row['address']}")
            test = database.execute("SELECT * FROM difftest WHERE difftest_id=?",
                                    (row["test"]["difftest_id"],)).fetchone()
            if test is None or any(test[key] != expected for key, expected in row["test"].items()):
                raise ValueError(f"SQLite historical difftest facts differ: {row['address']}")
            results[str(path)] = bytes(tweak["tw_c"])
        database.execute("COMMIT")
    finally:
        database.close()
    after = {str(path): file_hash(path) for path in (ADAPTER_SNAPSHOT, wal) if path.is_file()}
    if before != after or len(results) != 25:
        raise ValueError("private SQLite adapter snapshot changed during read")
    return results, before


def fp_claims(text, fixes=FP_FIXES):
    counts = []
    for old, new in fixes:
        count = 0
        def replace(match):
            nonlocal count
            if match.group(0) == new:
                return new
            count += 1
            return new
        # Some old spans are suffixes of the repaired form. Consume an
        # existing repaired span first so replay never doubles a claim.
        text = re.sub(re.escape(new) + '|' + re.escape(old), replace, text)
        counts.append(count)
    return text, tuple(counts)


def directlink(text, replacements, generated):
    """Reproduce the owned static-call transform; emit no guest implementation."""
    if "hy_call_" not in text or "_dl(ctx" in text:
        return text
    used = {}
    def replace(match):
        kind = match[1] or match[4]
        address = int(match[3] or match[5], 16)
        if address in replacements:
            symbol, is_replacement = f"hy_{address:08X}", 1
        elif address in generated:
            symbol, is_replacement = f"func_{address:08X}", 0
        else:
            return match[0]
        used[address] = (symbol, is_replacement)
        return f"hy_call_{kind}_dl(ctx, 0x{address:08X}, (void*){symbol}, {is_replacement},"
    converted, _ = DIRECT_CALL.subn(replace, text)
    if not used:
        return text
    declarations = "".join(
        ("int %s(CPUState*) __attribute__((weak));\n" if is_replacement else
         "void %s(CPUState*) __attribute__((weak));\n") % symbol
        for symbol, is_replacement in sorted(set(used.values())))
    prototypes = (
        "u32 hy_call_i_dl(CPUState* ctx, u32 target, void* fn, int is_repl, int nint, const u32* iargs, int nflt, const f64* fargs);\n"
        "u64 hy_call_l_dl(CPUState* ctx, u32 target, void* fn, int is_repl, int nint, const u32* iargs, int nflt, const f64* fargs);\n"
        "f64 hy_call_f_dl(CPUState* ctx, u32 target, void* fn, int is_repl, int nint, const u32* iargs, int nflt, const f64* fargs);\n"
        "void hy_call_v_dl(CPUState* ctx, u32 target, void* fn, int is_repl, int nint, const u32* iargs, int nflt, const f64* fargs);\n")
    lines = converted.splitlines(keepends=True)
    anchor = next((index + 1 for index, line in enumerate(lines[:40])
                   if "tw_prelude.h" in line and "#include" in line), None)
    if anchor is None:
        last = max((index for index, line in enumerate(lines[:40])
                    if line.startswith("#include")), default=-1)
        anchor = last + 1 if last >= 0 else None
    if anchor is None:
        return text
    lines.insert(anchor, "/* directlink: statically-known callee entry points (weak: absent in hy_diff -> fallback) */\n"
                 + declarations + prototypes)
    return "".join(lines)


def tuned_native_calls(text, address_index, header):
    """Reproduce tune.py's exact statically-known nm_* call rewrite."""
    edits = []
    for match in NATIVE_CALL.finditer(text):
        address = int(match[2], 16)
        if address not in address_index:
            continue
        position = text.index("(", match.start()) + 1
        depth = 1
        while depth:
            if position >= len(text):
                raise ValueError("unbalanced native call during tuning")
            depth += (text[position] == "(") - (text[position] == ")")
            position += 1
        edits.extend(((match.start(), match.start() + 9, "nm_" + match[1]),
                      (position - 1, position - 1,
                       f",hy_{address:08X},{address_index[address]}u")))
    for first, last, value in sorted(edits, reverse=True):
        text = text[:first] + value + text[last:]
    return (f'#include "{header}"\n' + text) if edits else text


def derive_cached(source, original, plan, tuning, replacements, generated, address_index,
                  addition_adapters=None):
    """Return reproducible cache bytes and the exact transform receipt."""
    source, original = Path(source), Path(original)
    addition_adapters = addition_adapters or {}
    green_bytes = addition_adapters.get(str(original))
    if green_bytes is None:
        green_bytes = original.read_bytes()
    if digest(green_bytes) != plan["source_pins"].get(str(original)):
        raise ValueError(f"PLAN green source changed: {original}")
    clone = clone_includes(original, plan, green_bytes.decode("utf-8"))
    c_source = is_c_implementation(source, original, digest(green_bytes))
    if c_source:
        after_fp, fp_counts = fp_claims(clone)
    elif source.suffix in (".h", ".inc") and original in FP_HEADER_ORIGINS:
        expected_green, expected_cache = FP_HEADER_ORIGINS[original]
        if digest(green_bytes) != expected_green:
            raise ValueError(f"native module header origin changed: {original}")
        after_fp, header_counts = fp_claims(clone, FP_HEADER_FIXES)
        if header_counts != (1, 1) or digest(after_fp.encode()) != expected_cache:
            raise ValueError(f"native module header FP claim derivation changed: {original}")
        fp_counts = (*header_counts, 0)
    else:
        after_fp, fp_counts = clone, (0, 0, 0)
    tuned = after_fp
    patches = [row for row in tuning["patches"] if row["file"] == str(source)]
    if patches:
        if len(patches) != 1 or digest(after_fp.encode()) != patches[0]["before"]:
            raise ValueError(f"unrecognized c18p4 provider tuning: {source}")
        if patches[0]["change"] == "guarded native C calls" and c_source:
            tuned = tuned_native_calls(after_fp, address_index,
                                       CORE / "sources/support/llvm_native_calls.h")
        elif patches[0]["change"] == "disjoint local matrix buffers aligned32; restrict only on pure kernel" and source.suffix == ".h":
            tuned = after_fp.replace("const float m[16],float o[16]",
                                     "const float* __restrict__ m,float* __restrict__ o")
            tuned = tuned.replace("float input[16],output[16];",
                                  "float input[16] __attribute__((aligned(32))),output[16] __attribute__((aligned(32)));")
        else:
            raise ValueError(f"unsupported c18p4 tuning change: {source}")
        if digest(tuned.encode()) != patches[0]["after"]:
            raise ValueError(f"c18p4 tune receipt differs: {source}")
    linked = directlink(tuned, replacements, generated) if c_source else tuned
    if original == ODD_C_ORIGIN and digest(linked.encode()) != ODD_C_CACHED_SHA256:
        raise ValueError("empty-family C derivation differs from reviewed cache hash")
    if linked.encode() != source.read_bytes():
        raise ValueError(f"cached provider is not reproducible from pinned green source: {source}")
    return {"cached_path": str(source), "cached_sha256": digest(linked.encode()),
            "green_path": str(original), "green_sha256": plan["source_pins"][str(original)],
            "green_source_kind": ("db_matched_adapter" if str(original) in addition_adapters
                                  else "pinned_green_file"),
            "clone_sha256": digest(clone.encode()), "fp_claim_counts": list(fp_counts),
            "tuned_sha256": digest(tuned.encode()), "directlink_sha256": digest(linked.encode())}


def green_header_pins():
    """Collect receipt claims; read header bytes only if selected by closure."""
    pins = {}
    for receipt, expected_receipt in GREEN_RECEIPTS.items():
        if file_hash(receipt) != expected_receipt:
            raise ValueError(f"green ownership receipt changed: {receipt}")
        data = json.loads(receipt.read_bytes())
        for field in ("build_tools", "tools", "authored_tools_sha256", "sources"):
            for name, expected in data.get(field, {}).items():
                if Path(name).suffix not in (".h", ".inc"):
                    continue
                path = receipt.parent.parent / name
                pins.setdefault(path.resolve(), set()).add(expected)
    for path, expected in EXTRA_OWN_HEADERS.items():
        pins.setdefault(path.resolve(), set()).add(expected)
    return pins


def selected_header_pin(pins, path, actual_sha):
    """A reached header must match one unambiguous exact green receipt."""
    path = Path(path).resolve()
    expected = pins.get(path)
    if not expected or len(expected) != 1 or actual_sha not in expected:
        raise ValueError(f"selected header lacks one matching green ownership pin: {path}")
    return actual_sha


def source_closure(roots, plan, tuning, providers, functions, old_records, reverse,
                   addition_adapters):
    """Derive each selected clone before opening it; never traverse oracle C."""
    approved_headers = green_header_pins()
    replacements_set = set(providers)
    generated = {address for job in plan["jobs"] if job["kind"] == "batch"
                 for address in job["functions"]}
    index = {int(row["address"], 16): row["replacement_index"]
             for row in functions["rows"] if row["replacement_index"] is not None}
    provider_paths = {job["source"] for job in providers.values()}
    support_paths = {job["source"] for job in roots["support"].values()}
    records = {}
    derivations = {}
    directories = tuple(Path(directory) for directory in roots["include_dirs"])

    def inspect(path):
        path = Path(path).resolve()
        if str(path) in records:
            return
        original = reverse.get(path)
        if original is None:
            if path == CORE / "sources/support/llvm_native_calls.h":
                ordered = sorted(index.items(), key=lambda item: item[1])
                expected = ('#include "' +
                            str(SAGAS / 'hybrid-modular-next-20261021/native_modules.h') +
                            '"\n' + ''.join(f'int hy_{address:08X}(CPUState*);\n'
                                          for address, _ in ordered)).encode()
                if path.read_bytes() != expected:
                    raise ValueError("owned native-call declaration header differs from tune.py")
                records[str(path)] = {
                    "path": str(path), "sha256": digest(expected),
                    "role": "header", "ownership": "owner",
                    "ownership_evidence": {"basis": "source_audit",
                                           "reference": "tune.py: exact replacement-index declaration generation"},
                }
            elif path in approved_headers:
                actual = file_hash(path)
                selected_header_pin(approved_headers, path, actual)
                records[str(path)] = {
                    "path": str(path), "sha256": actual,
                    "role": "header", "ownership": "owner",
                    "ownership_evidence": {"basis": "green_map",
                                           "reference": "exact authored green build receipt header pin"},
                }
            else:
                old = old_records.get(str(path))
                if old is None or file_hash(path) != old["sha256"]:
                    raise ValueError(f"include is not a pinned green source: {path}")
                if old["role"] == "wrapper":
                    raise ValueError(f"old individual wrapper cannot enter provider closure: {path}")
                records[str(path)] = copy.deepcopy(old)
        else:
            if re.fullmatch(r"func_[0-9A-F]{8}\.c", original.name) or \
                    not original.is_relative_to(SAGAS):
                raise ValueError(f"generated or foreign C cannot enter provider closure: {original}")
            relative = original.relative_to(SAGAS)
            if relative.parts[0] not in GREEN_STAGES or \
                    (relative.parts[0] == "llvm-core-20261022" and
                     not re.fullmatch(r"sources/new_[0-9A-F]{8}\.c",
                                      Path(*relative.parts[1:]).as_posix())):
                raise ValueError(f"source is outside exact green provider roots: {original}")
            receipt = derive_cached(path, original, plan, tuning,
                                    replacements_set, generated, index,
                                    addition_adapters)
            derivations[str(path)] = receipt
            if path.suffix in (".h", ".inc"):
                old = old_records.get(str(original))
                if original in approved_headers:
                    selected_header_pin(approved_headers, original,
                                        receipt["green_sha256"])
                if original not in approved_headers and \
                        not (old and old["role"] == "header" and
                             old["sha256"] == receipt["green_sha256"]):
                    raise ValueError(f"header has no exact green ownership receipt: {original}")
                role, ownership = "header", old["ownership"] if old else "owner"
            elif is_c_implementation(path, original, receipt["green_sha256"]):
                role = ("wrapper" if str(path) in provider_paths else
                        "support" if str(path) in support_paths else "include")
                ownership = "owner" if role == "support" else "game_derived"
            else:
                raise ValueError(f"unsupported provider include suffix: {path}")
            records[str(path)] = {
                "path": str(path), "sha256": receipt["cached_sha256"],
                "role": role, "ownership": ownership,
                "ownership_evidence": {"basis": "game_provenance",
                                       "reference": "provider-derivation.json: exact green source pin and byte transform"},
            }
        # Inspect only a source already proven green. Interface includes are
        # mapped by the builder's overlay and their historical bytes stay closed.
        for line_number, line in enumerate(path.read_text().splitlines(), 1):
            match = _DIRECTIVE.match(line)
            if not match:
                continue
            if match[1] != "include":
                raise ValueError(f"include_next in provider closure: {path}:{line_number}")
            literal = _LITERAL.match(match[2])
            if literal is None:
                raise ValueError(f"nonliteral provider include: {path}:{line_number}")
            spelling = literal[2]
            if _interface(spelling):
                continue
            name = Path(spelling)
            if name.name in ("cpu.c", "replacements.c", "fntable.c"):
                raise ValueError(f"forbidden implementation include: {path}:{line_number}")
            candidates = ([name] if name.is_absolute() else
                          ([path.parent / name] if literal[1] == '"' else []) +
                          [directory / name for directory in directories])
            target = next((candidate for candidate in candidates if candidate.is_file()), None)
            if target is None:
                if literal[1] == "<" and (spelling in _SYSTEM or spelling.startswith("boost/")):
                    continue
                raise ValueError(f"unresolved provider include: {path}:{line_number}: {spelling}")
            inspect(target)

    for path in roots["sources"]:
        inspect(path)
    return records, derivations


def support_jobs(plan, build, *, nm="nm"):
    jobs = {}
    for key, name in SUPPORT.items():
        found = [job for job in plan["jobs"] if job["kind"] == "native"
                 and Path(job["output"]).name == name]
        if len(found) != 1:
            raise ValueError(f"missing or duplicate c18p4 support job: {name}")
        job = found[0]
        output = CORE / "c18p4" / job["output"]
        if file_hash(output) != build["object_sha256"].get(str(output)):
            raise ValueError(f"c18p4 support object differs: {name}")
        jobs[key] = job
    return jobs


def retarget_row(row, path, provider_object, provider_receipt, old_source_hash):
    """Keep old adapter/repair facts historical; never inherit gate claims."""
    address, kind = row.get("address"), row.get("kind")
    old_path = row["sources"][0]
    provenance = row["provenance"]
    old_compiled = provenance.get("compiled_source_sha256")
    obsolete_claims = {key: row.pop(key) for key in
                       ("qualification", "validated_emitter", "gates", "gate_evidence",
                        "tests", "gain", "exactness", "qualified") if key in row}
    previous_repair = provenance.pop("private_repair", None)
    if previous_repair is not None or obsolete_claims:
        provenance["historical_provider_input"] = {
            "status": "superseded_not_provider_qualification",
            "old_source": old_path, "old_source_sha256": old_source_hash,
            "old_compiled_source_sha256": old_compiled,
            "old_private_repair": previous_repair,
            "old_qualification_sha256": (digest(json.dumps(
                obsolete_claims, sort_keys=True, separators=(",", ":")).encode())
                if obsolete_claims else None),
        }
    old_rules = provenance.pop("rules_applied", None)
    if old_rules is not None:
        provenance["historical_selected_adapter_rules"] = old_rules
    selected_sha = provenance.get("selected_adapter_sha256")
    if kind == "matched_c" and (not isinstance(selected_sha, str) or
                                 not re.fullmatch(r"[0-9a-f]{64}", selected_sha)):
        raise ValueError(f"{address} matched-C row lacks a selected adapter SHA-256")
    if kind == "native" and selected_sha is not None and \
            (not isinstance(selected_sha, str) or not re.fullmatch(r"[0-9a-f]{64}", selected_sha)):
        raise ValueError(f"{address} native row has an invalid selected source SHA-256")
    if kind not in ("matched_c", "native"):
        raise ValueError(f"{address} has unexpected provider kind: {kind}")
    provenance["selected_adapter_sha256"] = selected_sha
    provenance["compiled_source_sha256"] = provider_receipt["cached_sha256"]
    provenance["source_matches_selected_adapter"] = (
        None if selected_sha is None else provider_receipt["cached_sha256"] == selected_sha)
    provenance["accepted_provider_object"] = provider_object
    provenance["accepted_provider_source"] = path
    provenance["provider_gate_status"] = "not_gated"
    provenance["private_provider_derivation_sha256"] = digest(
        json.dumps(provider_receipt, sort_keys=True, separators=(",", ":")).encode())
    row["sources"] = [path]


def source_adapter_comparison(rows):
    mismatches = 0
    compared = 0
    not_applicable = []
    for row in rows:
        address, kind = row.get("address"), row.get("kind")
        provenance = row["provenance"]
        selected = provenance.get("selected_adapter_sha256")
        compiled = provenance.get("compiled_source_sha256")
        if not isinstance(compiled, str) or not re.fullmatch(r"[0-9a-f]{64}", compiled):
            raise ValueError(f"{address} {kind} provider lacks compiled source SHA-256")
        if selected is None and kind == "native":
            if provenance.get("source_matches_selected_adapter") is not None:
                raise ValueError(f"{address} native source comparison must be not applicable")
            not_applicable.append(address)
            continue
        if not isinstance(selected, str) or not re.fullmatch(r"[0-9a-f]{64}", selected):
            raise ValueError(f"{address} {kind} lacks exact selected adapter SHA-256")
        if provenance.get("source_matches_selected_adapter") is not (selected == compiled):
            raise ValueError(f"{address} {kind} source-match flag disagrees with hashes")
        compared += 1
        mismatches += selected != compiled
    return {"compared_rows": compared, "not_applicable_rows": len(not_applicable),
            "not_applicable_addresses": not_applicable,
            "mismatches": mismatches}


def repair_shared_r30(data):
    """One guest-proven r30 initialization in the shared DrawPrepare provider."""
    if digest(data) != R30_CACHE_SHA256 or data.count(R30_DECLARATION) != 1 or \
            R30_REPAIRED in data:
        raise ValueError("c18p4 DrawPrepare provider differs from reviewed r30 input")
    return data.replace(R30_DECLARATION, R30_REPAIRED, 1)


def stage(registry_path, registry_sha256, output, generated_header, bridge_dir,
          runtime_root, dol_path, *, nm="nm"):
    """Stage only after every provider and include has exact byte provenance."""
    registry_path = Path(registry_path).resolve(strict=True)
    output = Path(output).resolve()
    if not registry_path.is_relative_to(SAGAS) or not output.is_relative_to(SAGAS) or output.exists():
        raise ValueError("requires a private Sagas registry and a fresh private output directory")
    raw = registry_path.read_bytes()
    if digest(raw) != registry_sha256:
        raise ValueError("private registry differs from specified SHA-256")
    source_registry = json.loads(raw)
    accepted = replacements.parse(source_registry, VERSION)
    if accepted.legacy_count != 5935:
        raise ValueError("expected exactly 5,935 indexed green replacements")
    plan, build, functions, tuning = pinned_metadata()
    addition_adapters, snapshot_hashes = read_addition_adapters(plan)
    verify_guest_dol(dol_path)
    original_addresses = [entry.address for entry in accepted.entries[:5935]]
    providers, jobs, map_sha, roster_sha = provider_roster(
        plan, build, functions, original_addresses, nm=nm)
    support = support_jobs(plan, build, nm=nm)
    reverse = original_for_cached(plan)
    derivative = copy.deepcopy(source_registry)
    old_by_path = {record["path"]: record for record in derivative["external_sources"]}
    roots = {"sources": {job["source"] for job in providers.values()} |
                         {job["source"] for job in support.values()},
             "support": support,
             "include_dirs": (Path(bridge_dir), *map(Path, derivative["context"].get("include_dirs", ())))}
    records, receipts = source_closure(roots, plan, tuning, providers, functions,
                                       old_by_path, reverse, addition_adapters)
    six_paths = {job["source"] for job in jobs.values()
                 if Path(job["output"]).name in SIX}
    fp_counts = tuple(sum(receipts[path]["fp_claim_counts"][index]
                          for path in six_paths) for index in range(3))
    if fp_counts != (6, 6, 11):
        raise ValueError("six green native providers have unexpected FP ABI fix counts")
    draw_job = support["draw_prepare"]
    production_draw = draw_job["source"]
    if draw_job["output"] not in jobs or production_draw not in records:
        raise ValueError("DrawPrepare must be one indexed provider and support unit")
    variant_bytes = repair_shared_r30(Path(production_draw).read_bytes())
    variant_path = output / "native_draw_prepare_r30.c"
    variant_source = str(variant_path)
    variant_sha = digest(variant_bytes)
    variant_receipt = {
        **receipts[production_draw],
        "cached_path": variant_source, "cached_sha256": variant_sha,
        "production_reference_path": production_draw,
        "production_reference_sha256": receipts[production_draw]["cached_sha256"],
        "private_r30_guest_dol_sha256": DOL_SHA256,
        "private_r30_change": "one declaration initialized from incoming guest r30",
        "provider_gate_status": "not_gated",
    }
    receipts[variant_source] = variant_receipt
    # The shared DrawPrepare object defines hy_802A3370 as well as its support
    # ABI. The one variant replaces that entire TU; every address it defines
    # must reference the same variant, and the old TU must leave compile scope.
    old_draw_record = records.pop(production_draw)
    records[variant_source] = {**old_draw_record,
                               "path": variant_source, "sha256": variant_sha,
                               "role": "wrapper", "ownership": "game_derived",
                               "ownership_evidence": {"basis": "game_provenance",
                                                      "reference": "provider-derivation.json: green source plus guest-proven shared r30 repair"}}
    roots["sources"].remove(production_draw)
    roots["sources"].add(variant_source)
    def actual_source(job):
        return variant_source if job["source"] == production_draw else job["source"]
    actual_triples = sorted((f"0x{address:08X}", job["output"], actual_source(job))
                            for address, job in providers.items())
    actual_map_sha = digest(json.dumps(actual_triples, separators=(",", ":")).encode())
    actual_roster = sorted({actual_source(job) for job in providers.values()})
    actual_roster_sha = digest(json.dumps(actual_roster, separators=(",", ":")).encode())
    provider_by_address = {int(row["address"], 16): row for row in derivative["replacements"]}
    for address, job in providers.items():
        row = provider_by_address[address]
        old_path = row["sources"][0]
        path = actual_source(job)
        retarget_row(row, path, job["output"], receipts[path],
                     old_by_path[old_path]["sha256"])
        if path == variant_source:
            row["provenance"]["production_reference_source"] = production_draw
            row["provenance"]["production_reference_source_sha256"] = R30_CACHE_SHA256
    # Every selected old wrapper is replaced by exactly one provider. No old
    # individual wrapper can be compiled alongside a shared provider unit.
    retained = {path: copy.deepcopy(row) for path, row in old_by_path.items()
                if row["role"] != "wrapper"}
    for path, record in records.items():
        if path in retained and retained[path]["sha256"] != record["sha256"]:
            raise ValueError(f"provider closure conflicts with approved source: {path}")
        retained[path] = record
    allowed_compiled = ({actual_source(job) for job in jobs.values()} |
                        {actual_source(job) for job in support.values()})
    compiled = {path for path, row in retained.items()
                if row["role"] not in ("header", "include", "bridge", "fiber") and
                Path(path).suffix in (".c", ".cpp", ".S", ".s")}
    if compiled != allowed_compiled:
        raise ValueError("compiled source roster contains old or unproven providers")
    derivative["external_sources"] = sorted(retained.values(), key=lambda row: row["path"])
    support_records = {key: {"path": actual_source(job),
                             "sha256": receipts[actual_source(job)]["cached_sha256"]}
                       for key, job in support.items()}
    derivative["context"]["native_provider_support"] = {
        "schema": 1, "provider_address_map_sha256": actual_map_sha,
        "provider_source_roster_sha256": actual_roster_sha,
        "support_sources": support_records,
    }
    derivative["context"]["production_reference_provider_map_sha256"] = map_sha
    derivative["context"]["production_reference_source_roster_sha256"] = roster_sha
    old_repairs = derivative["context"].pop("private_repairs", ())
    if old_repairs:
        derivative["context"]["historical_private_repairs"] = {
            "status": "superseded_not_provider_qualification", "receipts": old_repairs}
    historical_metadata = {key: derivative["context"].pop(key)
                           for key in ("core_elf_sha256", "legacy_support")
                           if key in derivative["context"]}
    if historical_metadata:
        derivative["context"]["historical_selection_core"] = {
            "status": "selection_metadata_only_not_current_provider",
            **historical_metadata}
    derivative["context"]["native_provider_gate_status"] = "not_gated"
    comparison = source_adapter_comparison(derivative["replacements"])
    derivative["context"]["source_adapter_mismatches"] = comparison["mismatches"]
    derivative["context"]["source_adapter_comparison_scope"] = comparison
    registry = replacements.parse(derivative, VERSION)
    # The existing include auditor must confirm the complete nested C/header
    # closure, with no unapproved source and no legacy interface body read.
    runtime, _ = runtime_kind(runtime_root)
    bridge = Path(bridge_dir).resolve(strict=True)
    generated = Path(generated_header).resolve(strict=True)
    interfaces = {"cpu": generated,
                  "types": runtime / "include/cpu/nimbus_types.h",
                  "generated": generated,
                  "runtime": bridge / "nimbus_hy_rt.h",
                  "prelude": bridge / "tw_prelude.h",
                  "mesh": PACKAGE_ROOT /
                          "runtime/nimbus_native_mesh_api.h"}
    output.mkdir(parents=True)
    variant_path.write_bytes(variant_bytes)
    try:
        include_plan = preflight(
            [retained[path] for path in sorted(roots["sources"])],
            include_dirs=roots["include_dirs"],
            approved_sources=derivative["external_sources"], interfaces=interfaces)
        include_paths = {row["path"] for row in include_plan.audit["sources"]}
        if not set(roots["sources"]) <= include_paths:
            raise ValueError("provider or support source absent from approved include closure")
    except Exception:
        variant_path.unlink(missing_ok=True)
        output.rmdir()
        raise
    registry_bytes = (json.dumps(derivative, sort_keys=True, indent=2) + "\n").encode()
    (output / "registry.json").write_bytes(registry_bytes)
    proof = {"schema": 1, "status": "private_provider_source_not_gated",
             "base_registry": str(registry_path), "base_registry_sha256": registry_sha256,
             "registry_sha256": digest(registry_bytes),
             "provider_address_map_sha256": actual_map_sha,
             "provider_source_roster_sha256": actual_roster_sha,
             "production_reference_provider_map_sha256": map_sha,
             "production_reference_source_roster_sha256": roster_sha,
             "shared_r30_variant": {"path": variant_source, "sha256": variant_sha,
                                    "production_reference_path": production_draw,
                                    "production_reference_sha256": R30_CACHE_SHA256,
                                    "guest_dol_sha256": DOL_SHA256,
                                    "status": "not_gated"},
             "provider_count": len(jobs), "replacement_count": len(providers),
             "source_derivations": receipts,
             "adapter_snapshot_sha256": snapshot_hashes,
             "include_audit_sha256": digest(include_plan.audit_json().encode()),
             "owned_transform_sha256": {str(path): value for path, value in PINNED.items()},
             "green_receipts_sha256": {str(path): value for path, value in GREEN_RECEIPTS.items()},
             "exact_owned_interface_sha256": {str(path): value for path, value in EXTRA_OWN_HEADERS.items()}}
    (output / "provider-derivation.json").write_text(json.dumps(proof, sort_keys=True, indent=2) + "\n")
    (output / "include-audit.json").write_text(include_plan.audit_json())
    return proof


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--registry", required=True, type=Path)
    parser.add_argument("--registry-sha256", required=True)
    parser.add_argument("--out-dir", required=True, type=Path)
    parser.add_argument("--generated-header", required=True, type=Path)
    parser.add_argument("--bridge-dir", required=True, type=Path)
    parser.add_argument("--runtime-root", required=True, type=Path)
    parser.add_argument("--dol", required=True, type=Path)
    parser.add_argument("--nm", default="nm")
    args = parser.parse_args(argv)
    proof = stage(args.registry, args.registry_sha256, args.out_dir,
                  args.generated_header, args.bridge_dir, args.runtime_root,
                  args.dol, nm=args.nm)
    print(json.dumps({"registry": str(args.out_dir / "registry.json"),
                      "sha256": proof["registry_sha256"],
                      "status": proof["status"]}, sort_keys=True))


if __name__ == "__main__":
    main()
