# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Export Sagas replacement *metadata* from pinned manifests and ELF data.

This adapter never reads generated C or GPL templates. It reads JSON provenance,
SQLite metadata columns (never source blobs), exact source file hashes, and data
symbols from an existing ELF core without loading or executing it. The output
contains no C bodies. Keep the output private: addresses and source paths refer
to a game-derived build. Run only on the desktop after the coordinator approves
the specific build inputs.
"""

from recomp.workspace import PACKAGE_ROOT
import argparse
import hashlib
import json
import mmap
from pathlib import Path
import sqlite3
import struct

from recomp import VERSION
from recomp.replacements import parse


def sha(path):
    state = hashlib.sha256()
    with Path(path).open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            state.update(block)
    return state.hexdigest()


def document(path):
    return json.loads(Path(path).read_text())


def _elf_data_symbols(path, names, *, with_sections=False, allow_nobits=False):
    """Read named ELF64 little-endian object data by section; no dlopen.

    Required registry inputs must be initialized objects in .data/.rodata/
    .data.rel.ro. allow_nobits is for format diagnostics only: SHT_NOBITS has
    no file payload and cannot supply a runtime replacement default.
    """
    result = {}
    with Path(path).open("rb") as stream, mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as data:
        if data[:6] != b"\x7fELF\x02\x01":
            raise ValueError("core must be little-endian ELF64")
        section_offset = struct.unpack_from("<Q", data, 40)[0]
        section_size, section_count, names_index = struct.unpack_from("<HHH", data, 58)
        if section_size < 64 or not section_count:
            raise ValueError("ELF section headers are missing")
        if section_offset + section_size * section_count > len(data):
            raise ValueError("ELF section headers exceed the file")
        section_format = "<IIQQQQIIQQ"
        sections = [struct.unpack_from(section_format, data, section_offset + i * section_size)
                    for i in range(section_count)]
        if names_index >= len(sections):
            raise ValueError("ELF section-name table is missing")
        section_names = sections[names_index]
        names_start, names_size = section_names[4], section_names[5]
        if section_names[1] != 3 or names_start + names_size > len(data):
            raise ValueError("ELF section-name table is invalid")

        def section_name(section):
            offset = section[0]
            if offset >= names_size:
                raise ValueError("ELF section name is outside its string table")
            end = data.find(b"\0", names_start + offset, names_start + names_size)
            if end < 0:
                raise ValueError("ELF section name is unterminated")
            return data[names_start + offset:end].decode("ascii", "replace")
        for section in sections:
            if section[1] not in (2, 11):  # SYMTAB or DYNSYM
                continue
            strings = sections[section[6]]
            str_start, str_size = strings[4], strings[5]
            table_start, table_size, item_size = section[4], section[5], section[9]
            if item_size < 24:
                raise ValueError("ELF symbol entry size is invalid")
            if table_start + table_size > len(data) or table_size % item_size:
                raise ValueError("ELF symbol table exceeds the file")
            for offset in range(table_start, table_start + table_size, item_size):
                name_off, info, _, sec_index, value, size = struct.unpack_from("<IBBHQQ", data, offset)
                if not name_off or sec_index >= len(sections):
                    continue
                if name_off >= str_size or str_start + str_size > len(data):
                    raise ValueError("ELF symbol name is outside its string table")
                end = data.find(b"\0", str_start + name_off, str_start + str_size)
                if end < 0:
                    raise ValueError("ELF symbol name is unterminated")
                name = data[str_start + name_off:end].decode("ascii", "replace")
                if name not in names:
                    continue
                if info & 15 != 1:  # STT_OBJECT
                    raise ValueError(f"ELF replacement data symbol is not an object: {name}")
                target = sections[sec_index]
                delta = value - target[3]
                if delta < 0 or size > target[5] or delta > target[5] - size:
                    raise ValueError(f"ELF data symbol outside its section: {name}")
                if target[1] == 8:  # SHT_NOBITS (.bss): zero-filled by the loader
                    if not allow_nobits:
                        raise ValueError(f"ELF required data symbol is in SHT_NOBITS: {name}")
                    raw = bytes(size)
                elif target[1] == 1:  # SHT_PROGBITS
                    if section_name(target) not in (".data", ".rodata", ".data.rel.ro"):
                        raise ValueError(f"ELF data symbol is not in an initialized data section: {name}")
                    file_offset = target[4] + delta
                    if file_offset + size > len(data):
                        raise ValueError(f"ELF data symbol exceeds the file: {name}")
                    raw = bytes(data[file_offset:file_offset + size])
                else:
                    raise ValueError(f"ELF data symbol has unsupported section type: {name}")
                record = (raw, target[1])
                if name in result and result[name] != record:
                    raise ValueError(f"ELF has conflicting definitions for data symbol: {name}")
                result[name] = record
    missing = names - result.keys()
    if missing:
        raise ValueError(f"ELF lacks replacement data symbol: {sorted(missing)[0]}")
    values = {name: record[0] for name, record in result.items()}
    if with_sections:
        return values, {name: record[1] for name, record in result.items()}
    return values


def _u32_words(raw):
    if len(raw) % 4:
        raise ValueError("u32 data symbol has a partial word")
    return struct.unpack("<" + "I" * (len(raw) // 4), raw)


def _selected_sources(sagas_root, core_root, manifest):
    """Join the immutable selection ledger and subsequent import inventories."""
    selected = {}

    def add(address, kind, source, solved_sha, tweak_id=None, adapter_sha=None, origin=None,
            alternate_rules=None, adaptation=None):
        address = int(address, 16) if isinstance(address, str) else address
        if address in selected:
            raise ValueError(f"duplicate source selection: 0x{address:08X}")
        selected[address] = dict(kind=kind, source=Path(source), solved_sha=solved_sha,
                                 tweak_id=tweak_id, adapter_sha=adapter_sha, origin=origin,
                                 alternate_rules=alternate_rules, adaptation=adaptation)

    audit = sagas_root / "hybrid-audit-20261020"
    for row in document(audit / "source/selection-manifest.json")["entries"]:
        if row["store"] != "D":
            continue
        address = int(row["addr"], 16)
        add(address, "matched_c", audit / "source/tw" / f"tw_{address:08X}.c",
            row["solved_src_sha256"], row["tweak_id"], row["tw_c_sha256"],
            "selection-manifest.json")

    for area in ("matrix-stack-native-20261020", "renderstate-native-20261020"):
        base = sagas_root / area
        for row in document(base / "imported/INVENTORY.json"):
            if not row.get("adapted"):
                continue
            address = row["solved"]["addr"]
            if address not in manifest or address in selected:
                continue
            add(address, "matched_c", base / "imported" / f"tw_{address:08X}.c",
                row["solved"]["src_sha256"], row["adapted"]["tweak_id"],
                row["adapted"]["tw_c_sha256"], f"{area}/INVENTORY.json")

    drawmesh = sagas_root / "native-drawmesh-20261020"
    native_inventory = document(drawmesh / "imported/INVENTORY.json")
    native_address = native_inventory["solved"]["addr"]
    add(native_address, "native", drawmesh / "native_drawmesh.c",
        native_inventory["solved"]["src_sha256"], origin="native-drawmesh/INVENTORY.json")

    for area in ("hybrid-refresh-20261021", "hybrid-modular-next-20261021"):
        base = sagas_root / area
        for row in document(base / "IMPORT.json")["new_verified"]:
            address = int(row["address"], 16)
            kind = "native" if row.get("adaptation") == "handwritten native semantic leaf" else "matched_c"
            add(address, kind, base / "imported" / f"tw_{address:08X}.c",
                row.get("solved_sha256") or row.get("source_sha256"), row.get("tweak_id"),
                row["adapter_sha256"], f"{area}/IMPORT.json",
                row.get("rules"), row.get("adaptation"))

    for row in document(core_root / "PLAN.json")["additions"]:
        address = int(row["address"], 16)
        # This is the exact pinned compile input. The original source path may
        # have changed after PLAN.json was frozen.
        pin = next((job["source"] for job in document(core_root / "PLAN.json")["jobs"]
                    if job.get("output") == f"objects/new_{address:08X}.o"), None)
        if pin is None:
            raise ValueError(f"missing pinned source for 0x{address:08X}")
        add(address, "matched_c", pin, row["source_sha256"], row["tweak_id"],
            row["adapter_sha256"], "PLAN.json/additions")
    if selected.keys() != manifest.keys():
        missing = sorted(manifest.keys() - selected.keys())
        extra = sorted(selected.keys() - manifest.keys())
        raise ValueError(f"selection differs from function manifest: missing={missing[:8]}, extra={extra[:8]}")
    return selected


def export(sagas_root, db_root, core_root, output):
    sagas_root, db_root, core_root, output = map(Path, (sagas_root, db_root, core_root, output))
    if output.exists():
        raise ValueError(f"output already exists: {output}")
    function_path = core_root / "FUNCTION_MANIFEST.json"
    plan_path = core_root / "PLAN.json"
    plan = document(plan_path)
    include_dirs = plan.get("include_dirs")
    if not isinstance(include_dirs, list) or not include_dirs or any(
            not isinstance(path, str) or not Path(path).is_absolute() for path in include_dirs):
        raise ValueError("PLAN include_dirs must be nonempty absolute paths")
    function_rows = document(function_path)["rows"]
    all_starts = {int(row["address"], 16) for row in function_rows}
    legacy = {int(row["address"], 16): row["replacement_index"]
              for row in function_rows if row["kind"] == "replacement"}
    if (len(legacy) != 5935 or
            sum(row["kind"] == "replacement" for row in function_rows) != 5935 or
            sorted(legacy.values()) != list(range(5935))):
        raise ValueError("function manifest lacks 5,935 contiguous replacement indices")

    # The manifest is the complete selection/index ledger. Initial enable
    # state comes from the compiled library's default-disable flag.
    # In particular, hy_enabled is mutable loader state in .bss and is never
    # read as a source for export defaults.
    library = core_root / "c18i-ncpu/GZEE70.so"
    # These are counts, guest u32 addresses, and byte flags. No host pointer
    # table is consumed, so no ELF relative relocation is needed here.
    symbols = _elf_data_symbols(
        library, {"hy_repl_count", "hy_repl_addrs", "sagas_hybrid_has_calls",
                  "hy_range_starts", "sagas_hybrid_default_disable"})
    count = _u32_words(symbols["hy_repl_count"])
    addresses = _u32_words(symbols["hy_repl_addrs"])
    ranges = _u32_words(symbols["hy_range_starts"])
    callbacks = symbols["sagas_hybrid_has_calls"]
    default_disable = symbols["sagas_hybrid_default_disable"]
    if count != (5935,) or len(addresses) != 5935 or len(callbacks) != 5935:
        raise ValueError("ELF legacy replacement ABI has unexpected sizes")
    if len(ranges) != len(all_starts) or set(ranges) != all_starts:
        raise ValueError("ELF range starts differ from function manifest")
    if any(legacy.get(address) != index for index, address in enumerate(addresses)):
        raise ValueError("ELF replacement order differs from function manifest indices")
    if len(default_disable) != 1 or default_disable[0] not in (0, 1):
        raise ValueError("ELF default-disable flag is not a boolean byte")
    if set(callbacks) - {0, 1}:
        raise ValueError("ELF has-calls table contains non-boolean bytes")
    if default_disable[0] != 0:
        raise ValueError("initialized ELF default-disable flag differs from the supported all-on export")
    library_sha256 = sha(library)
    default_enable_provenance = {
        "basis": "initialized ELF default-disable flag projected over complete selection ledger",
        "selection_ledger_path": str(function_path),
        "selection_ledger_sha256": sha(function_path),
        "library_path": str(library),
        "library_sha256": library_sha256,
        "selected_count": len(legacy),
        "initialized_elf_crosscheck": {"symbol": "sagas_hybrid_default_disable", "value": 0},
        "runtime_table_ignored": "hy_enabled",
    }

    selected = _selected_sources(sagas_root, core_root, legacy)
    tweak_db = sqlite3.connect(f"file:{db_root / 'tweaked.sqlite'}?mode=ro", uri=True)
    rows = []
    source_records = {}
    for index, address in enumerate(addresses):
        item = selected[address]
        source = item["source"].resolve()
        if not source.is_file():
            raise ValueError(f"missing wrapper source for 0x{address:08X}: {source}")
        source_hash = sha(source)
        source_records[str(source)] = {"path": str(source), "sha256": source_hash,
                                       "role": "wrapper", "ownership": "game_derived"}
        provenance = {"selection": item["origin"], "compiled_source_sha256": source_hash,
                      "selected_adapter_sha256": item["adapter_sha"],
                      "source_matches_selected_adapter": source_hash == item["adapter_sha"],
                      "default_enable": {"basis": "initialized ELF default-disable flag plus manifest selection",
                                         "selection_ledger_index": index,
                                         "library_sha256": library_sha256},
                      "has_calls": {"basis": "initialized ELF table indexed by manifest selection",
                                    "symbol": "sagas_hybrid_has_calls", "selection_ledger_index": index}}
        if item["kind"] == "matched_c" and item["tweak_id"]:
            tweak = tweak_db.execute(
                "select solved_src_sha256,rules_version,tw_c_sha256,rules_applied "
                "from tweaked where tweak_id=? limit 1", (item["tweak_id"],)).fetchone()
            if not tweak or tweak[0] != item["solved_sha"] or tweak[2] != item["adapter_sha"]:
                raise ValueError(f"tweak provenance mismatch for 0x{address:08X}")
            provenance.update(store_a_sha256=item["solved_sha"],
                              tweak_rules_version=str(tweak[1]), tweak_id=item["tweak_id"],
                              rules_applied=json.loads(tweak[3] or "[]"))
            cycle = f"dynamic wrapper/block charges: tweak {item['tweak_id']} rules v{tweak[1]}"
        elif item["kind"] == "matched_c":
            if not item["solved_sha"] or not item["alternate_rules"]:
                raise ValueError(f"SOLVED* provenance incomplete for 0x{address:08X}")
            provenance.update(store_a_sha256=item["solved_sha"],
                              tweak_rules_version="SOLVED*-import-20261021",
                              rules_applied=item["alternate_rules"])
            cycle = f"dynamic wrapper/block charges: SOLVED* rules, source SHA-256 {source_hash}"
        else:
            provenance.update(solved_source_sha256=item["solved_sha"],
                              native_adaptation=item["adaptation"], cycle_audit="pending")
            cycle = (document(sagas_root / "native-drawmesh-20261020/candidate/BUILD.json")["limits"]
                     if address == 0x80244C6C else
                     f"native wrapper cycle rule requires audit: source SHA-256 {source_hash}")
        rows.append({"address": f"0x{address:08X}", "kind": item["kind"],
                     "legacy_index": index, "wrapper": f"hy_{address:08X}",
                     "default_enabled": True, "has_calls": bool(callbacks[index]),
                     "cycle_rule": cycle, "provenance": provenance, "sources": [str(source)]})
    tweak_db.close()

    bridge_inputs = {
        "bridge_source": core_root / "c16-inline-overlay/bridge_fcontext_dcfix.c",
        "runtime_source": core_root / "sources/deps/bcca2bee2049/hy_rt.c",
        "runtime_header": core_root / "c16-inline-overlay/hy_rt_fast.h",
        "prelude_header": sagas_root / "hybrid-audit-20261020/source/tools/tweak/tw_prelude.h",
    }
    bridge_inputs = {name: {"path": str(path), "sha256": sha(path)}
                     for name, path in bridge_inputs.items()}
    yield_header = core_root / "c16-inline-overlay/dc_yield_reach.h"
    boost_context = sagas_root / "hybrid-audit-20261020/source/context_boost.cpp"
    for path, role, ownership in ((yield_header, "header", "owner"),
                                  (boost_context, "fiber", "owner")):
        source_records[str(path)] = {"path": str(path), "sha256": sha(path),
                                     "role": role, "ownership": ownership}
    source_records[str(yield_header)]["ownership_evidence"] = {
        "basis": "source_audit",
        "reference": "K10 c16-inline-overlay dc_yield_reach.h owner review"}

    # Resolve only the headers reached by the selected wrappers. Three are
    # pinned in the original PLAN source map; the generated call-declaration
    # header is separately pinned to the exact inspected core build. The
    # current-core runtime map classifies these generated/owner headers, while
    # the native mesh handoff records the authored DrawMesh adaptation.
    plan_sha256 = sha(plan_path)
    runtime_map = ("Downloads/Runtime license map (current core).csv "
                   "SHA-256 78cc409b1ecc47b0a8ed9e8618d440d86ff3d98a019ca1f9b5353b79a6bfae99")
    headers = (
        (sagas_root / "hybrid-modular-next-20261021/native_modules.h",
         "bd7b8a14d32e60b6b9ba19b9be378f9e0f1182268f3f633c8f3637989b06665a",
         "owner", "green_map", f"{runtime_map}:81; PLAN.json source_pins"),
        (sagas_root / "hybrid-modular-next-20261021/new_declarations.h",
         "e6df6e08415c187f7ad982fe3df5520d1d3a4bfb42287314c18d593ba676c0e9",
         "game_derived", "green_map", f"{runtime_map}:116; PLAN.json source_pins"),
        (core_root / "sources/support/llvm_native_calls.h",
         "1373090c52a0555ec754e0186cff96bc6baae6dc11bd8794f3dba13457ee27d9",
         "game_derived", "green_map", f"{runtime_map}:116; exact c18i support-header SHA-256"),
        (sagas_root / "native-mesh-submit-20261020/drawmesh_adapter.h",
         "fbde4e0aed8f43a8888bbfbd810ec30aaec4a8db235a24da6c79e31efa600699",
         "game_derived", "game_provenance",
         "PLAN.json source_pins; native-mesh-submit-20261020/NATIVE_GEOMETRY_HANDOFF.txt "
         "SHA-256 e6cc6ada1cf646ec402f3ea0eb6cd271df67089a7f5fcd1d28db6d7d85856793"),
    )
    for path, expected, ownership, basis, reference in headers:
        if path.name != "llvm_native_calls.h" and plan["source_pins"].get(str(path)) != expected:
            raise ValueError(f"PLAN source pin changed for reviewed header: {path}")
        if sha(path) != expected:
            raise ValueError(f"reviewed header bytes changed: {path}")
        source_records[str(path)] = {
            "path": str(path), "sha256": expected, "role": "header", "ownership": ownership,
            "ownership_evidence": {"basis": basis, "reference": reference,
                                   "plan_sha256": plan_sha256},
        }
    mesh_interface = PACKAGE_ROOT / "runtime/nimbus_native_mesh_api.h"
    mesh_interface_sha256 = "99a7928bd12306ad18c4d236e500a9fdfc2122baa51fbb88c47cf72edc70ad12"
    if sha(mesh_interface) != mesh_interface_sha256:
        raise ValueError("owned native mesh ABI interface changed from reviewed bytes")
    boost_archive = core_root / "frozen/libboost_context.a"
    boost_license = sagas_root / "hybrid-audit-20261020/source/boost-context-copyright.txt"
    external_libraries = [{"path": str(boost_archive), "sha256": sha(boost_archive),
                           "license": "BSL-1.0", "license_file": str(boost_license),
                           "license_sha256": sha(boost_license), "target": "x86_64-linux"}]

    support = []
    for job in plan["jobs"]:
        # The old function table is superseded by emit_fn_table(registry).
        # Do not open its generated source for a historical support hash.
        if job.get("output") in ("objects/runtime.o", "objects/bridge_fcontext.o",
                                 "objects/context_boost.o", "objects/libboost_context.a"):
            path = Path(job.get("source") or job.get("frozen"))
            support.append({"output": job["output"], "path": str(path), "sha256": sha(path),
                            "link_status": "audit_pending"})
    inputs = [function_path, plan_path,
              sagas_root / "hybrid-audit-20261020/source/selection-manifest.json",
              sagas_root / "hybrid-refresh-20261021/IMPORT.json",
              sagas_root / "hybrid-modular-next-20261021/IMPORT.json",
              sagas_root / "matrix-stack-native-20261020/imported/INVENTORY.json",
              sagas_root / "renderstate-native-20261020/imported/INVENTORY.json",
              sagas_root / "native-drawmesh-20261020/imported/INVENTORY.json"]
    result = {"schema": 1, "replacements": rows,
              "external_sources": sorted(source_records.values(), key=lambda value: value["path"]),
              "external_libraries": external_libraries,
              "context": {"game": "GZEE70", "legacy_table_count": 5935,
                          "default_enable_provenance": default_enable_provenance,
                          "bridge_inputs": bridge_inputs,
                          "native_mesh_interface": {
                              "path": str(mesh_interface), "sha256": mesh_interface_sha256,
                              "virtual_include": "native_mesh_api.h",
                              "basis": "owned ABI restatement mapped before legacy header read",
                              "original_map": f"{runtime_map}:80 (18 owner ABI lines, one excluded template SPDX line)",
                              "adapter_plan_sha256": plan_sha256,
                              "adapter_source_sha256":
                                  "fbde4e0aed8f43a8888bbfbd810ec30aaec4a8db235a24da6c79e31efa600699"},
                          "bridge_yield_header": str(yield_header),
                          "include_dirs": include_dirs,
                          "include_dirs_provenance": {"path": str(plan_path),
                                                      "sha256": sha(plan_path),
                                                      "field": "include_dirs"},
                          "selected_matched_c": sum(row["kind"] == "matched_c" for row in rows),
                          "source_adapter_mismatches": sum(not row["provenance"]["source_matches_selected_adapter"]
                                                           for row in rows if row["kind"] == "matched_c"),
                          "metadata_inputs": {str(path): sha(path) for path in inputs},
                          "core_elf_sha256": sha(library), "legacy_support": support}}
    registry = parse(result, VERSION)
    if registry.legacy_count != 5935 or registry.matched_count != 5930:
        raise ValueError("unexpected final registry kind counts")
    registry.verify_external_sources("/")
    registry.verify_external_libraries("/", "x86_64-linux")
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(result, sort_keys=True, indent=2) + "\n")
    return result["context"]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sagas-root", type=Path, default=Path.home() / "sagas-gpu-test")
    parser.add_argument("--core-root", type=Path,
                        default=Path.home() / "sagas-gpu-test/llvm-core-20261022")
    parser.add_argument("--db-root", type=Path,
                        default=Path.home() / "agentlab/luna-01-disk/workspace/dbzsagas/experiments/"
                        "dolrecomp_hybrid_20261019/db")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args(argv)
    print(json.dumps(export(args.sagas_root, args.db_root, args.core_root, args.output),
                     sort_keys=True))


if __name__ == "__main__":
    main()
