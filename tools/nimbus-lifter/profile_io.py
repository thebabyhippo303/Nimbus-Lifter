# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Validated input profiles. No executable config, shell expansion or title registry."""
import json
import copy
import re
from pathlib import Path
from native import digest


TARGETS = ('gc', 'gba', 'psp', 'ps2')
ALLOWED = {
    'gc': {'map', 'ranges', 'signatures', 'passes', 'budget', 'batch', 'threshold', 'yield_points', 'chain', 'mmio_profile', 'gx_profile',
           'rel_base','rel_bss','rel_imports','images','modules','known_stops','direct_calls','ps_fast'},
    'gba': {'accepted', 'trace', 'entries', 'entries_file', 'code_ranges', 'ram_copies',
            'lz77', 'ram_seed_check', 'rule_seeds', 'literal_entries', 'block_size', 'pointer_scan', 'infer_ram'},
    'psp': {'seeds', 'imports', 'prx_base', 'overlay_region', 'overlay_format', 'overlays',
            'archive_member', 'executable', 'pack_member',
            'iso', 'archive', 'pack_extent', 'overlay_bank_bytes', 'overlay_members',
            'fpu_policy', 'reg_cache', 'vfpu_inline'},
    'ps2': {'seeds', 'functions', 'code_ranges', 'overlays', 'overlay', 'spin_skip',
            'io_kseg1', 'icache_hook', 'iop', 'irx', 'vu0', 'vu1', 'processor'},
}


def unique(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("duplicate profile field: " + key)
        result[key] = value
    return result


def number(x, minimum=0, maximum=0xffffffff):
    if isinstance(x, str):
        x = int(x, 0)
    if type(x) is not int or not minimum <= x <= maximum:
        raise ValueError(f"expected an integer in [{minimum}, {maximum}]")
    return x


def array(seq, field):
    if not isinstance(seq, list):
        raise ValueError(f"{field} must be an array")
    return seq


def words(values, count, field):
    if len(array(values, field)) != count:
        raise ValueError(f"{field} requires exactly {count} integers")
    return tuple(map(number, values))


class Profile:
    def __init__(self, args):
        self.source = args.profile.resolve(strict=True) if args.profile else None
        self.base = self.source.parent if self.source else Path.cwd()
        data = json.loads(self.source.read_text(encoding='utf-8'), object_pairs_hook=unique) if self.source else {}
        if not isinstance(data, dict) or type(data.get("schema", 1)) is not int or data.get("schema", 1) != 1:
            raise ValueError("expected a schema 1 JSON object")
        extra = data.keys() - {'schema', 'target', 'input', 'id', 'sha256', 'options'}
        if extra:
            raise ValueError('unknown profile fields: ' + ', '.join(sorted(extra)))
        target = data.get('target', args.target)
        if target not in TARGETS or (args.target and target != args.target):
            raise ValueError('choose a single matching target: gc, gba, psp or ps2')
        self.target = target
        self.raw = data.get('options', {})
        if not isinstance(self.raw, dict):
            raise ValueError('options must be an object')
        extra = self.raw.keys() - ALLOWED[target] - {'image_sha256'}
        if extra:
            raise ValueError('unknown options for ' + target + ': ' + ', '.join(sorted(extra)))
        self.options = copy.deepcopy(self.raw)
        self.files = {}
        self.observed = {}
        self.input = self.file(str(args.input.resolve()) if args.input else data.get("input"), 'input')
        self.sha = self.files['input']
        self.media = self.input
        if 'sha256' in data and self.sha != data['sha256']:
            raise ValueError("input SHA-256 differs from the profile")
        if target == 'gc':
            default = self.sha[:6].upper()
        else:
            default = "image-" + self.sha[:12]
        self.id = data.get('id', default)
        rule = r'[A-Z0-9]{6}' if target == 'gc' else r'[a-zA-Z0-9][a-zA-Z0-9_.-]{0,62}'
        if not isinstance(self.id, str) or not re.fullmatch(rule, self.id):
            raise ValueError("invalid module ID for " + target)
        if self.source:
            self.files["profile"] = digest(self.source)

    def file(self, value, role):
        if not isinstance(value, str) or not value:
            raise ValueError(f"missing path for {role}")
        path = (self.base / value).resolve(strict=True)
        if not path.is_file():
            raise ValueError(f"expected a regular file for {role}")
        st = path.stat()
        version = (st.st_dev, st.st_ino, st.st_size, st.st_mtime_ns, st.st_ctime_ns)
        if path not in self.observed:
            self.observed[path] = (version, digest(path))
        if version != self.observed[path][0]:
            raise ValueError(f"changed input file for {role}")
        self.files[role] = self.observed[path][1]
        return path

    def verify_inputs(self):
        for path, (expected, _) in self.observed.items():
            st = path.stat()
            if (st.st_dev, st.st_ino, st.st_size, st.st_mtime_ns, st.st_ctime_ns) != expected:
                raise ValueError(f"input changed during generation: {path.name}")
        if self.source and digest(self.source) != self.files["profile"]:
            raise ValueError("profile changed during generation")

    def pop_file(self, key):
        return self.file(self.options.pop(key), key)

    def pop_files(self, key):
        return [self.file(v, f"{key}[{i}]") for i, v in enumerate(array(self.options.pop(key, []), key))]

    def flag(self, key, default=False):
        value = self.options.pop(key, default)
        if type(value) is not bool:
            raise ValueError(f"{key} must be true or false")
        return value

    def checked(self):
        if self.options:
            raise ValueError("unused or conflicting profile fields: " + ", ".join(sorted(self.options)))
