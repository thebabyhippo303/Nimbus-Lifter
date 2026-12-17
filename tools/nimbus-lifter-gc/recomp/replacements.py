# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Versioned replacement metadata shared by emission, call lowering and hand units.

The registry contains declarations and provenance, never replacement bodies.
JSON is the deterministic subset accepted for the .yaml input files.
"""

from recomp.workspace import SOURCE_ROOT
from dataclasses import dataclass
import hashlib
import json
from pathlib import Path
import re

from .source_paths import source_suffix


KINDS = frozenset(("matched_c", "hand", "native", "sc_hle"))
SOURCE_ROLES = frozenset(("wrapper", "hand", "bridge", "fiber", "support", "header", "include"))
SOURCE_OWNERSHIP = frozenset(("owner", "game_derived", "permissive"))
_C_NAME = re.compile(r"[A-Za-z_][A-Za-z_0-9]*\Z")
_SHA256 = re.compile(r"[0-9a-fA-F]{64}\Z")
_HEX_BYTES = re.compile(r"(?:[0-9a-fA-F]{2})+\Z")


def _address(value):
    if isinstance(value, bool):
        raise ValueError("replacement address must be an integer")
    try:
        result = int(value, 16) if isinstance(value, str) else int(value)
    except (TypeError, ValueError) as exc:
        raise ValueError(f"invalid replacement address: {value!r}") from exc
    if not 0 <= result <= 0xFFFFFFFF or result & 3:
        raise ValueError(f"replacement address must be an aligned u32: {value!r}")
    return result


@dataclass(frozen=True)
class Entry:
    address: int
    kind: str
    wrapper: str
    default_enabled: bool
    has_calls: bool
    cycle_rule: str
    provenance: dict
    sources: tuple[str, ...] = ()
    guest_bytes: bytes = b""
    inline_kind: str = ""
    qualification: dict | None = None
    legacy_index: int | None = None

    @property
    def symbol(self):
        return f"func_{self.address:08X}"

    @property
    def handled_entries(self):
        return tuple(_address(value) for value in (self.qualification or {}).get('entries', [self.address]))

    @property
    def needs_dispatch(self):
        return self.kind != "hand"

    @property
    def leaf(self):
        return self.kind == "matched_c" or self.legacy_index is not None


@dataclass(frozen=True)
class ExternalSource:
    path: str
    sha256: str
    role: str
    ownership: str
    ownership_evidence: dict | None = None


@dataclass(frozen=True)
class ExternalLibrary:
    path: str
    sha256: str
    license: str
    license_file: str
    license_sha256: str
    target: str


@dataclass(frozen=True)
class NativeObserverPolicy:
    """Raw hand attachment must not hide source-bound movie observer events."""
    protected: frozenset[int] = frozenset()

    @classmethod
    def from_context(cls, context):
        active = context.get("native_provider_support") is not None or \
                 context.get("movie_interval_observer") is not None
        if not active:
            return cls()
        from .backend.legacy_provider import MOVIE_FUNCTION, MOVIE_SETTER
        return cls(frozenset((MOVIE_FUNCTION[0], MOVIE_SETTER)))

    def validate(self, entries):
        if any(entry.address in self.protected for entry in entries):
            raise ValueError("NativeObserverPolicy forbids hand attachment at FMV entry or interval setter")


class Registry:
    """Immutable, deterministic order; legacy bridge indices occupy the prefix."""

    def __init__(self, entries=(), external_sources=(), context=None, external_libraries=(),
                 *, hand_attachments=(), validation_overlay=False):
        entries = tuple(entries)
        addresses = [entry.address for entry in entries]
        if len(addresses) != len(set(addresses)):
            raise ValueError("duplicate replacement address")
        explicit = [e for e in entries if e.legacy_index is not None]
        if explicit:
            if any(e.kind == "matched_c" and e.legacy_index is None for e in entries):
                raise ValueError("all matched C rows need legacy indices when any are explicit")
            if sorted(e.legacy_index for e in explicit) != list(range(len(explicit))):
                raise ValueError("legacy replacement indices must be unique and contiguous")
            legacy = sorted(explicit, key=lambda e: e.legacy_index)
        else:
            legacy = sorted((e for e in entries if e.kind == "matched_c"), key=lambda e: e.address)
        used = {e.address for e in legacy}
        self.entries = tuple(legacy + sorted((e for e in entries if e.address not in used), key=lambda e: e.address))
        self.legacy_count = len(legacy)
        self.matched_count = sum(e.kind == "matched_c" for e in self.entries)
        self._by_address = {e.address: e for e in self.entries}
        self.context = dict(context or {})
        hooks=self.context.get('sc_hle_hooks',[])
        if not isinstance(hooks,list):
            raise ValueError('sc_hle_hooks context must be a list')
        self._sc_hle_hooks={}
        for row in hooks:
            if not isinstance(row,dict):raise ValueError('sc_hle hook must be an object')
            address=_address(row.get('address'));symbol=row.get('symbol');abi=row.get('abi')
            enabled=row.get('default_enabled')
            if (address in self._sc_hle_hooks or not isinstance(symbol,str) or not _C_NAME.fullmatch(symbol) or
                    abi!='host-n5-tristate-v1' or type(enabled) is not bool):
                raise ValueError(f'0x{address:08X}: invalid or duplicate sc_hle hook policy')
            for key in ('contract_sha256','host_source_sha256','host_binary_sha256'):
                if not isinstance(row.get(key),str) or not _SHA256.fullmatch(row[key]):
                    raise ValueError(f'0x{address:08X}: sc_hle hook needs {key}')
            self._sc_hle_hooks[address]=dict(row,address=address)
        if type(validation_overlay) is not bool:
            raise ValueError("validation overlay must be explicit boolean")
        self.validation_overlay = validation_overlay
        self.hand_attachments = tuple(sorted(hand_attachments, key=lambda entry: entry.address))
        if any(entry.kind != "hand" or entry.legacy_index is not None for entry in self.hand_attachments):
            raise ValueError("raw hand attachment cannot own a primary kind or legacy index")
        raw_hands = tuple(e for e in self.entries if e.kind == "hand") + self.hand_attachments
        if len({entry.address for entry in raw_hands}) != len(raw_hands):
            raise ValueError("two raw hand units at one address")
        NativeObserverPolicy.from_context(self.context).validate(raw_hands)
        self._hand_by_address = {entry.address: entry for entry in raw_hands}
        self._hand_control_indices = {entry.address: index for index, entry in enumerate(self.entries)
                                      if entry.kind == "hand"}
        self._hand_control_indices.update({entry.address: len(self.entries) + index
                                          for index, entry in enumerate(self.hand_attachments)})
        paths_by_hand = [path for entry in raw_hands for path in entry.sources]
        if len(paths_by_hand) != len(set(paths_by_hand)):
            raise ValueError("source shared by multiple raw hand units")
        dispatch_sources = {path for entry in self.entries if entry.kind != "hand" for path in entry.sources}
        if dispatch_sources.intersection(paths_by_hand):
            raise ValueError("hand source also compiled as a primary provider")
        self.external_sources = tuple(sorted(external_sources, key=lambda s: s.path))
        self.external_libraries = tuple(sorted(external_libraries, key=lambda lib: lib.path))
        paths = [s.path for s in self.external_sources]
        if len(paths) != len(set(paths)):
            raise ValueError("duplicate external source path")
        library_paths = [lib.path for lib in self.external_libraries]
        if len(library_paths) != len(set(library_paths)):
            raise ValueError("duplicate external library path")
        missing = set(path for entry in (*entries, *self.hand_attachments) for path in entry.sources) - set(paths)
        if missing:
            raise ValueError(f"replacement source lacks SHA-256 metadata: {sorted(missing)[0]}")
        source_map = {source.path: source for source in self.external_sources}
        orphan_hands = {source.path for source in self.external_sources if source.role == "hand"} - set(paths_by_hand)
        if orphan_hands:
            raise ValueError("orphan hand source is not attached: " + sorted(orphan_hands)[0])
        for entry in self.hand_attachments:
            if any(source_map[path].role != "hand" or source_map[path].ownership != "owner"
                   for path in entry.sources):
                raise ValueError("fallback hand attachment needs owned hand source metadata")

    @property
    def raw_hands(self):
        return tuple(e for e in self.entries if e.kind == "hand") + self.hand_attachments

    @property
    def controls(self):
        return self.entries + self.hand_attachments

    def hand_at(self, address):
        return self._hand_by_address.get(address)

    def hand_control_index(self, address):
        return self._hand_control_indices[address]

    def attachment_validation(self):
        return {"mode": "validation-overlay" if self.validation_overlay else "production",
                "qualified": False,  # registry metadata does not qualify a built core or game
                "pending": {entry.symbol: [gate for gate in ("E2", "C9")
                                           if entry.qualification["gates"][gate] == "pending"]
                            for entry in self.hand_attachments}}

    def get(self, address):
        return self._by_address.get(address)

    def sc_hle_policy(self,address):
        row=self._sc_hle_hooks.get(address)
        return None if row is None else dict(row)

    def has_calls(self, address):
        entry = self.get(address)
        return bool(entry and entry.has_calls)

    def enabled_default(self, address):
        entry = self.get(address)
        return bool(entry and entry.default_enabled)

    def direct_kind(self, address):
        """Call lowering classification: leaf, hand, dispatch, or ordinary."""
        entry = self.get(address)
        if not entry:
            return "ordinary"
        if entry.kind == "hand":
            return "hand"
        return "leaf" if entry.leaf else "dispatch"

    def hand_bases(self):
        return tuple(e.symbol for e in self.raw_hands)

    def dependencies(self):
        """Declared source dependencies; raw hand sources are included by their emitted TU."""
        return tuple(source.path for source in self.external_sources
                     if source.role not in ("header", "include") and
                     source_suffix(source.path) in (".c", ".S", ".s", ".cpp"))

    def verify_external_sources(self, base):
        """Read-only hash check before linking any external source."""
        base = Path(base)
        for source in self.external_sources:
            path = Path(source.path)
            if not path.is_absolute():
                path = base / path
            if not path.is_file():
                raise ValueError(f"missing replacement source: {source.path}")
            hash_state = hashlib.sha256()
            with path.open("rb") as stream:
                for block in iter(lambda: stream.read(1024 * 1024), b""):
                    hash_state.update(block)
            digest = hash_state.hexdigest()
            if digest != source.sha256:
                raise ValueError(f"replacement source SHA-256 mismatch: {source.path}")

    def verify_external_libraries(self, base, target):
        """Check a pinned permissive archive and its license for this target."""
        base = Path(base)
        for library in self.external_libraries:
            if library.target != target:
                raise ValueError(f"external library target mismatch: {library.path}")
            for name, expected in ((library.path, library.sha256),
                                   (library.license_file, library.license_sha256)):
                path = Path(name)
                if not path.is_absolute():
                    path = base / path
                if not path.is_file():
                    raise ValueError(f"missing external library input: {name}")
                digest = hashlib.sha256(path.read_bytes()).hexdigest()
                if digest != expected:
                    raise ValueError(f"external library SHA-256 mismatch: {name}")

    def verify_hand_bytes(self, image):
        """Reject a hand unit unless the loaded guest image has its exact bytes."""
        for entry in self.raw_hands:
            if image.read(entry.address, len(entry.guest_bytes)) != entry.guest_bytes:
                raise ValueError(f"0x{entry.address:08X}: hand guest bytes differ from the image")

    def verify_hand_base(self, address, source, applied_passes, budget):
        """New section-G exports bind E3 to the current emitted normal body."""
        entry = self.hand_at(address)
        if entry is None or not (entry.qualification or {}).get("base_body_sha256"):
            return
        if not source.startswith("/* Nimbus ") or "\n" not in source:
            raise ValueError("hand base must be freshly emitted Nimbus C")
        body = source.split("\n", 1)[1].encode()
        qualification = entry.qualification
        if (hashlib.sha256(body).hexdigest() != qualification["base_body_sha256"] or
                list(applied_passes) != qualification["applied_passes"] or
                budget != qualification["budget"]):
            raise ValueError(f"0x{address:08X}: hand base/policy changed; revalidate this unit")

    def verify_hand_evidence(self, base, *, runtime_manifest_sha256=None):
        """Bind passing gate receipts to this unit's bytes, emitter, and sources."""
        base = Path(base)
        source_records = {source.path: source for source in self.external_sources}
        for entry in self.raw_hands:
            source_hashes = {}
            for name in entry.sources:
                if source_suffix(name) != ".c":
                    continue
                source = source_records[name]
                if source.role != "hand":
                    raise ValueError(f"0x{entry.address:08X}: hand C source needs hand ownership role")
                source_path = Path(name)
                if not source_path.is_absolute():
                    source_path = base / source_path
                if not source_path.is_file() or hashlib.sha256(source_path.read_bytes()).hexdigest() != source.sha256:
                    raise ValueError(f"0x{entry.address:08X}: hand C source SHA-256 mismatch: {name}")
                source_hashes[name] = source.sha256
            if not source_hashes:
                raise ValueError(f"0x{entry.address:08X}: hand unit needs a declared C source")
            support_hashes = entry.qualification.get("support_sha256", {})
            for name, expected in support_hashes.items():
                support = Path(name)
                if not support.is_absolute():
                    support = base / support
                if not support.is_file() or hashlib.sha256(support.read_bytes()).hexdigest() != expected:
                    raise ValueError(f"0x{entry.address:08X}: hand support SHA-256 mismatch: {name}")
                if support.name == "nimbus_hand.h":
                    compiled_header = Path(__file__).parent / 'hand/nimbus_hand.h'
                    if hashlib.sha256(compiled_header.read_bytes()).hexdigest() != expected:
                        raise ValueError(f"0x{entry.address:08X}: compiler hand header differs from gate support")
            for gate in ("E3", "E2", "C9"):
                record = entry.qualification["gate_evidence"][gate]
                if record is None:
                    if (self.validation_overlay and entry in self.hand_attachments and
                            gate in ("E2", "C9") and entry.qualification["gates"][gate] == "pending"):
                        continue
                    raise ValueError(f"0x{entry.address:08X}: missing {gate} evidence artifact")
                path = Path(record["path"])
                if not path.is_absolute():
                    path = base / path
                if not path.is_file():
                    raise ValueError(f"0x{entry.address:08X}: missing {gate} evidence artifact")
                content = path.read_bytes()
                if hashlib.sha256(content).hexdigest() != record["sha256"]:
                    raise ValueError(f"0x{entry.address:08X}: {gate} evidence SHA-256 mismatch")
                try:
                    receipt = json.loads(content.decode("utf-8"))
                except (UnicodeDecodeError, json.JSONDecodeError) as exc:
                    raise ValueError(f"0x{entry.address:08X}: {gate} evidence is not JSON") from exc
                if record.get("format") == "private-shared-callee-v1":
                    self._verify_private_e3(entry, receipt, source_hashes, runtime_manifest_sha256)
                    continue
                evidence_base = Path(entry.qualification.get("evidence_base", base))
                receipt_sources = receipt.get("source_sha256") if isinstance(receipt, dict) else None
                if isinstance(receipt_sources, dict):
                    receipt_sources = {str((evidence_base / name).resolve()): value
                                       for name, value in receipt_sources.items()}
                actual_sources = {str((base / name).resolve()): value for name, value in source_hashes.items()}
                if not isinstance(receipt, dict) or type(receipt.get("schema")) is not int or \
                        receipt["schema"] != 1 or receipt.get("gate") != gate or \
                        receipt.get("pass") is not True or receipt.get("symbol") != entry.symbol or \
                        receipt.get("guest_sha256") != hashlib.sha256(entry.guest_bytes).hexdigest() or \
                        receipt.get("emitter_version") != entry.qualification["validated_emitter"] or \
                        receipt_sources != actual_sources:
                    raise ValueError(f"0x{entry.address:08X}: {gate} evidence receipt does not match this unit")
                if gate == "E3" and any(receipt.get(flag) is not True for flag in
                                        ("forced_fallback", "fp_available", "fp_unavailable")):
                    raise ValueError(f"0x{entry.address:08X}: E3 evidence lacks fallback or FP coverage")
                declared_entries = list(entry.handled_entries)
                observed_entries = receipt.get('handled_entries', [entry.address])
                if observed_entries != declared_entries:
                    raise ValueError(f"0x{entry.address:08X}: {gate} evidence entry policy differs")
                if support_hashes:
                    receipt_support = receipt.get("support_sha256")
                    if not isinstance(receipt_support, dict):
                        raise ValueError(f"0x{entry.address:08X}: {gate} evidence lacks hand support binding")
                    receipt_support = {str((evidence_base / name).resolve()): value
                                       for name, value in receipt_support.items()}
                    actual_support = {str((base / name).resolve()): value for name, value in support_hashes.items()}
                    if receipt_support != actual_support:
                        raise ValueError(f"0x{entry.address:08X}: {gate} hand support binding differs")
                if entry.qualification.get("base_body_sha256") and any(
                        receipt.get(field) != entry.qualification[field]
                        for field in ("base_body_sha256", "applied_passes", "budget")):
                    raise ValueError(f"0x{entry.address:08X}: {gate} base/policy binding differs")

    def _verify_private_e3(self, entry, receipt, source_hashes, runtime_manifest_sha256=None):
        # This adapter exposes existing private evidence for validation builds;
        # it never upgrades it into production E3/E2/C9 qualification.
        if not self.validation_overlay or entry not in self.hand_attachments:
            raise ValueError("private E3 receipts require validation overlay attachments")
        from .runtime_identity import runtime_snapshot
        runtime = SOURCE_ROOT / "runtime/nimbus-cpu-r2"
        if runtime_manifest_sha256 is None:
            runtime_manifest_sha256 = runtime_snapshot(runtime)["manifest_sha256"]
        if (not isinstance(receipt, dict) or receipt.get("schema") != 1 or
                receipt.get("gate") != "E3-private-shared-callee" or receipt.get("pass") is not True or
                receipt.get("qualified") is not False or
                receipt.get("guest", {}).get("proof", {}).get("callee", {}).get("exact_sha256") !=
                hashlib.sha256(entry.guest_bytes).hexdigest() or
                receipt.get("runtime", {}).get("manifest_sha256") != runtime_manifest_sha256):
            raise ValueError("private E3 receipt identity differs")
        for name, expected in source_hashes.items():
            hashes = [value for key, value in receipt.get("source_sha256", {}).items()
                      if Path(key).name == Path(name).name]
            if hashes != [expected]:
                raise ValueError("private E3 hand source identity differs")
        for variant in ("portable", "shipping-fastmem"):
            row = receipt.get("variants", {}).get(variant, {})
            coverage = row.get("coverage", {})
            if (row.get("pass") is not True or row.get("fp_status_modes") != ["fast", "exact"] or
                    row.get("full_CPU_RAM_GP_FEnv") is not True or row.get("pristine_guard_audit") is not True or
                    coverage.get("accepted", 0) < 4000 or coverage.get("fallback", 0) <= 0 or
                    coverage.get("outer", 0) <= 0 or
                    (variant == "shipping-fastmem" and
                     (coverage.get("accepted_slow_cases", 0) <= 0 or coverage.get("journal", 0) <= 0))):
                raise ValueError("private E3 variant coverage incomplete")

    def _manifest_entry(self, entry):
        qualification = None
        if entry.qualification:
            qualification = dict(entry.qualification, source_sha256={name: next(
                source.sha256 for source in self.external_sources if source.path == name)
                for name in entry.sources if source_suffix(name) == ".c"})
        return {"address": entry.address, "kind": entry.kind, "wrapper": entry.wrapper,
                "default_enabled": entry.default_enabled, "has_calls": entry.has_calls,
                "cycle_rule": entry.cycle_rule, "provenance": entry.provenance,
                "sources": list(entry.sources), "guest_bytes": entry.guest_bytes.hex() if entry.guest_bytes else None,
                "guest_sha256": hashlib.sha256(entry.guest_bytes).hexdigest() if entry.guest_bytes else None,
                "inline_kind": entry.inline_kind, "qualification": qualification,
                "legacy_index": entry.legacy_index}

    def manifest(self):
        result = {"replacements": [self._manifest_entry(entry) for entry in self.entries],
                  "external_sources": [vars(source) for source in self.external_sources],
                  "external_libraries": [vars(library) for library in self.external_libraries],
                  "context": self.context}
        if self.hand_attachments:
            result["hand_attachments"] = [self._manifest_entry(entry) for entry in self.hand_attachments]
            result["hand_validation"] = self.attachment_validation()
        return result


def _entry(row, emitter_version, *, validation_attachment=False):
    if not isinstance(row, dict):
        raise ValueError("replacement entry must be an object")
    address = _address(row.get("address"))
    kind = row.get("kind")
    if kind not in KINDS:
        raise ValueError(f"0x{address:08X}: invalid replacement kind")
    wrapper = row.get("wrapper", f"hy_{address:08X}" if kind == "matched_c" else
                      f"func_{address:08X}" if kind == "hand" else "")
    if not isinstance(wrapper, str) or not _C_NAME.fullmatch(wrapper):
        raise ValueError(f"0x{address:08X}: missing or invalid wrapper")
    if kind == "hand" and wrapper != f"func_{address:08X}":
        raise ValueError(f"0x{address:08X}: hand wrapper must attach as func_ADDRESS")
    default_enabled = row.get("default_enabled", True)
    has_calls = row.get("has_calls", False)
    if kind == "matched_c" and ("default_enabled" not in row or "has_calls" not in row):
        raise ValueError(f"0x{address:08X}: matched C needs explicit enable and has_calls metadata")
    if type(default_enabled) is not bool or type(has_calls) is not bool:
        raise ValueError(f"0x{address:08X}: enable and has_calls must be booleans")
    cycle_rule = row.get("cycle_rule")
    if not isinstance(cycle_rule, str) or not cycle_rule.strip():
        raise ValueError(f"0x{address:08X}: missing cycle charge rule")
    provenance = row.get("provenance", {})
    if not isinstance(provenance, dict):
        raise ValueError(f"0x{address:08X}: provenance must be an object")
    if kind == "matched_c":
        sha = provenance.get("store_a_sha256")
        tweak = provenance.get("tweak_rules_version")
        if not isinstance(sha, str) or not _SHA256.fullmatch(sha) or not isinstance(tweak, str) or not tweak:
            raise ValueError(f"0x{address:08X}: matched C needs store A SHA-256 and tweak rules version")
    sources = row.get("sources", [])
    if not isinstance(sources, list) or any(not isinstance(s, str) or not s for s in sources):
        raise ValueError(f"0x{address:08X}: sources must be a list of paths")
    if not sources:
        raise ValueError(f"0x{address:08X}: replacement needs a wrapper or hand source file")
    guest_bytes = b""
    qualification = None
    if kind == "hand":
        for field in ("name", "entries", "preconditions", "state_written", "exactness", "tests", "gain"):
            if not row.get(field):
                raise ValueError(f"0x{address:08X}: hand unit missing {field} evidence")
        raw_bytes = row.get("guest_bytes")
        if not isinstance(raw_bytes, str) or not _HEX_BYTES.fullmatch(raw_bytes) or len(raw_bytes) % 8:
            raise ValueError(f"0x{address:08X}: hand unit needs exact guest instruction bytes")
        guest_bytes = bytes.fromhex(raw_bytes)
        raw_entries = row.get('entries')
        if not isinstance(raw_entries, list) or not raw_entries:
            raise ValueError(f'0x{address:08X}: hand entries must be a nonempty ordered list')
        handled = tuple(_address(value) for value in raw_entries)
        if len(set(handled)) != len(handled) or any(not address <= value < address + len(guest_bytes) for value in handled):
            raise ValueError(f'0x{address:08X}: hand entry outside complete function or duplicated')
        if any(isinstance(value, str) and value != f'0x{normalized:08X}' for value, normalized in zip(raw_entries, handled)):
            raise ValueError(f'0x{address:08X}: hand entry must use canonical u32 or hex spelling')
        expected = row.get("guest_sha256")
        if expected != hashlib.sha256(guest_bytes).hexdigest():
            raise ValueError(f"0x{address:08X}: hand guest bytes SHA-256 mismatch")
        if row.get("validated_emitter") != emitter_version:
            raise ValueError(f"0x{address:08X}: hand unit needs validation for this emitter")
        gates = row.get("gates", {})
        if validation_attachment and (not isinstance(gates, dict) or
                set(gates) != {"E3", "E2", "C9"} or gates.get("E3") != "pass" or
                any(gates.get(gate) not in ("pass", "pending") for gate in ("E2", "C9"))):
            raise ValueError(f"0x{address:08X}: validation overlay requires E3 pass and E2/C9 pass or pending")
        for gate in ("E3", "E2", "C9"):
            if validation_attachment and gate in ("E2", "C9") and gates[gate] == "pending":
                continue
            if gates.get(gate) != "pass":
                raise ValueError(f"0x{address:08X}: hand unit missing passing {gate} evidence")
        evidence = row.get("gate_evidence", {})
        if not isinstance(evidence, dict) or set(evidence) != {"E3", "E2", "C9"}:
            raise ValueError(f"0x{address:08X}: hand unit needs exactly E3/E2/C9 evidence")
        for gate in ("E3", "E2", "C9"):
            record = evidence.get(gate) if isinstance(evidence, dict) else None
            if validation_attachment and gate in ("E2", "C9") and gates[gate] == "pending":
                if record is not None:
                    raise ValueError(f"0x{address:08X}: pending {gate} cannot have a passing artifact")
                continue
            if isinstance(record, dict) and record.get("format") is not None and (
                    not validation_attachment or gate != "E3" or
                    record["format"] != "private-shared-callee-v1"):
                raise ValueError(f"0x{address:08X}: private evidence format requires validation overlay")
            if not isinstance(record, dict) or not isinstance(record.get("path"), str) or not record["path"] or \
                    not isinstance(record.get("sha256"), str) or not _SHA256.fullmatch(record["sha256"]):
                raise ValueError(f"0x{address:08X}: hand unit missing {gate} evidence artifact")
        qualification = {key: row[key] for key in
                         ("name", "entries", "preconditions", "state_written", "exactness",
                          "tests", "gain", "validated_emitter", "gates", "gate_evidence")}
        evidence_base = row.get("evidence_base")
        if evidence_base is not None:
            if not isinstance(evidence_base, str) or not Path(evidence_base).is_absolute():
                raise ValueError(f"0x{address:08X}: hand evidence base must be absolute")
            qualification["evidence_base"] = evidence_base
        support = row.get("support_sha256", {})
        if not isinstance(support, dict) or any(not isinstance(name, str) or not name or
                not isinstance(value, str) or not _SHA256.fullmatch(value) for name, value in support.items()):
            raise ValueError(f"0x{address:08X}: invalid hand support hashes")
        if support:
            qualification["support_sha256"] = support
        base_fields = ("base_body_sha256", "applied_passes", "budget")
        if any(field in row for field in base_fields):
            if (not isinstance(row.get("base_body_sha256"), str) or
                    not _SHA256.fullmatch(row["base_body_sha256"]) or
                    not isinstance(row.get("applied_passes"), list) or
                    any(not isinstance(name, str) or not name for name in row["applied_passes"]) or
                    type(row.get("budget")) is not int or row["budget"] <= 0):
                raise ValueError(f"0x{address:08X}: invalid hand base/policy binding")
            qualification.update({field: row[field] for field in base_fields})
        if not sources:
            raise ValueError(f"0x{address:08X}: hand unit needs a source file")
    inline_kind = row.get("inline_kind", "")
    if not isinstance(inline_kind, str) or (inline_kind and not _C_NAME.fullmatch(inline_kind)):
        raise ValueError(f"0x{address:08X}: invalid inline kind")
    legacy_index = row.get("legacy_index")
    if legacy_index is not None and (type(legacy_index) is not int or legacy_index < 0 or kind == "hand"):
        raise ValueError(f"0x{address:08X}: invalid legacy bridge index")
    return Entry(address, kind, wrapper, default_enabled, has_calls, cycle_rule,
                 provenance, tuple(sources), guest_bytes, inline_kind, qualification, legacy_index)


def parse(data, emitter_version, *, validation_overlay=False):
    """Validate a decoded metadata document without reading wrapper bodies."""
    if not isinstance(data, dict):
        raise ValueError("replacement registry must be an object")
    if data.get("schema") != 1:
        raise ValueError("unsupported replacement registry schema")
    if data.get("libraries") or data.get("link_libraries"):
        raise ValueError("use hash-checked external_libraries metadata")
    rows = data.get("replacements")
    if not isinstance(rows, list):
        raise ValueError("replacement registry needs a replacements list")
    sources = data.get("external_sources", [])
    if not isinstance(sources, list):
        raise ValueError("external_sources must be a list")
    external = []
    for source in sources:
        if not isinstance(source, dict):
            raise ValueError("external source must be an object")
        path, sha = source.get("path"), source.get("sha256")
        role, ownership = source.get("role"), source.get("ownership")
        if not isinstance(path, str) or not path or not isinstance(sha, str) or not _SHA256.fullmatch(sha):
            raise ValueError("external source needs path and SHA-256")
        if role not in SOURCE_ROLES or ownership not in SOURCE_OWNERSHIP:
            raise ValueError(f"external source needs permitted role and ownership: {path}")
        suffix = source_suffix(path)
        if suffix not in (".c", ".S", ".s", ".cpp", ".h", ".inc"):
            raise ValueError(f"external dependency must be C, C++, assembly, or header source: {path}")
        if role == "header" and suffix not in (".h", ".inc"):
            raise ValueError(f"header role needs a header file: {path}")
        if suffix in (".h", ".inc") and role != "header":
            raise ValueError(f"header source needs header role: {path}")
        if role == "include" and suffix not in (".c", ".S", ".s", ".cpp"):
            raise ValueError(f"include role needs a nested translation source: {path}")
        evidence = source.get("ownership_evidence")
        if role in ("header", "include"):
            if not isinstance(evidence, dict) or evidence.get("basis") not in (
                    "green_map", "source_audit", "game_provenance", "permissive_license") or \
                    not isinstance(evidence.get("reference"), str) or not evidence["reference"]:
                raise ValueError(f"transitive include needs ownership evidence: {path}")
        elif evidence is not None and not isinstance(evidence, dict):
            raise ValueError(f"invalid source ownership evidence: {path}")
        external.append(ExternalSource(path, sha.lower(), role, ownership, evidence))
    libraries = data.get("external_libraries", [])
    if not isinstance(libraries, list):
        raise ValueError("external_libraries must be a list")
    external_libraries = []
    for library in libraries:
        if not isinstance(library, dict):
            raise ValueError("external library must be an object")
        path, sha = library.get("path"), library.get("sha256")
        license_file, license_sha = library.get("license_file"), library.get("license_sha256")
        license_name, target = library.get("license"), library.get("target")
        if not isinstance(path, str) or not path.endswith(".a") or not path or \
                not isinstance(sha, str) or not _SHA256.fullmatch(sha):
            raise ValueError("external library needs static archive path and SHA-256")
        if license_name != "BSL-1.0" or not isinstance(license_file, str) or not license_file or \
                not isinstance(license_sha, str) or not _SHA256.fullmatch(license_sha):
            raise ValueError(f"external library needs pinned BSL-1.0 license evidence: {path}")
        if target != "x86_64-linux":
            raise ValueError(f"unsupported external library target: {target}")
        external_libraries.append(ExternalLibrary(path, sha.lower(), license_name,
                                                  license_file, license_sha.lower(), target))
    context = data.get("context", {})
    if not isinstance(context, dict):
        raise ValueError("replacement context must be an object")
    attachments = data.get("hand_attachments", [])
    if not isinstance(attachments, list):
        raise ValueError("hand_attachments must be a list")
    parsed_attachments = []
    for row in attachments:
        if not isinstance(row, dict) or row.get("kind", "hand") != "hand":
            raise ValueError("hand attachment must have kind hand")
        complete = row.get("gates") == {"E3": "pass", "E2": "pass", "C9": "pass"}
        parsed_attachments.append(_entry(dict(row, kind="hand"), emitter_version,
                                         validation_attachment=validation_overlay and not complete))
    expected_validation = data.get("hand_validation")
    registry = Registry((_entry(row, emitter_version) for row in rows), external, context,
                        external_libraries, hand_attachments=parsed_attachments,
                        validation_overlay=validation_overlay)
    if expected_validation is not None and expected_validation != registry.attachment_validation():
        raise ValueError("hand validation mode or pending gates differ from the build request")
    return registry


def load(path, emitter_version, *, validation_overlay=False):
    path = Path(path)
    data = json.loads(path.read_text())
    for row in (*data.get("replacements", []), *data.get("hand_attachments", [])):
        if isinstance(row, dict) and row.get("kind", "hand") == "hand":
            row.setdefault("evidence_base", str(path.parent.resolve()))
            for record in row.get("gate_evidence", {}).values():
                if isinstance(record, dict) and isinstance(record.get("path"), str):
                    artifact = Path(record["path"])
                    if not artifact.is_absolute():
                        record["path"] = str((path.parent / artifact).resolve())
    registry = parse(data, emitter_version, validation_overlay=validation_overlay)
    registry.verify_hand_evidence(path.parent)
    return registry


def from_hand_registry(path, emitter_version):
    """Import active legacy hand records, requiring the new exact-byte evidence."""
    path = Path(path)
    data = json.loads(path.read_text())
    if data.get("schema") != 1:
        raise ValueError("unsupported hand registry schema")
    rows = []
    for unit in data.get("units", []):
        if unit.get("status") != "active":
            continue
        row = dict(unit)
        row.update(kind="hand", wrapper=f"func_{_address(unit['address']):08X}",
                   cycle_rule=unit.get("downcount_rule"), sources=unit.get("files", []))
        for record in row.get("gate_evidence", {}).values():
            if isinstance(record, dict) and isinstance(record.get("path"), str):
                artifact = Path(record["path"])
                if not artifact.is_absolute():
                    record["path"] = str((path.parent / artifact).resolve())
        row["evidence_base"] = str(path.parent.resolve())
        rows.append(row)
    registry = parse({"schema": 1, "replacements": rows,
                      "external_sources": data.get("external_sources", [])}, emitter_version)
    registry.verify_hand_evidence(path.parent)
    return registry
