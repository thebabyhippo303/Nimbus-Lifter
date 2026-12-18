# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Section-G hand catalog; candidates never imply an active replacement."""
import hashlib
import json
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parent
STATUSES = {'unported', 'candidate', 'active', 'retired', 'promoted', 'blocked'}
KINDS = {'guard', 'replace', 'kernel', 'generated'}
GATES = ('E3', 'E2', 'C9')


def address(value):
    if isinstance(value, str) and value.startswith('func_'):
        value = value[5:]
    result = int(value, 16) if isinstance(value, str) else value
    if type(result) is not int or result < 0 or result > 0xffffffff or result & 3:
        raise ValueError('hand address must be an aligned u32')
    return result


def file_path(root, name):
    path = Path(name)
    if path.is_absolute() or '..' in path.parts:
        raise ValueError('hand source must be relative to its catalog')
    result = (Path(root) / path).resolve()
    if not result.is_relative_to(Path(root).resolve()):
        raise ValueError('hand source escapes its catalog')
    return result


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


class Catalog:
    def __init__(self, path=ROOT / 'registry.yaml'):
        self.path = Path(path).resolve()
        self.data = json.loads(self.path.read_text())
        self.root = Path(self.data.get('source_root', self.path.parent)).resolve()
        if self.data.get('schema') != 1 or not re.fullmatch('[A-Z0-9]{6}', self.data.get('game', '')):
            raise ValueError('invalid hand catalog schema/game')
        self.units = self.data.get('units')
        if not isinstance(self.units, list):
            raise ValueError('hand catalog needs a units list')
        seen = set()
        for unit in self.units:
            at = address(unit['address'])
            if at in seen:
                raise ValueError('duplicate hand address')
            seen.add(at)
            if unit.get('status') not in STATUSES or unit.get('kind') not in KINDS or not unit.get('name'):
                raise ValueError('invalid hand status/kind/name')
            entries = unit.get('entries')
            if not isinstance(entries, list) or not entries:
                raise ValueError('hand entries must be a nonempty ordered list')
            normalized = [address(value) for value in entries]
            end = address(unit['end']) if unit.get('end') else at + 4
            if len(set(normalized)) != len(normalized) or any(not at <= value < end for value in normalized):
                raise ValueError('hand entries must be unique and inside the complete function')
            if any(isinstance(value, str) and value != f'0x{number:08X}' for value, number in zip(entries, normalized)):
                raise ValueError('hand entries must use canonical u32 or hex spelling')
            for source in unit.get('sources', []):
                file_path(self.root, source)
            if unit['status'] in ('candidate', 'active') and not unit.get('sources'):
                raise ValueError('implemented hand unit needs sources')
            if unit['status'] == 'active':
                if any(unit.get('gates', {}).get(gate) != 'pass' for gate in GATES):
                    raise ValueError('active hand unit requires E3/E2/C9')
                if not unit.get('gate_evidence'):
                    raise ValueError('active hand unit requires source-bound receipts')

    def find(self, key):
        try:
            at = address(key)
        except (ValueError, TypeError):
            rows = [unit for unit in self.units if unit['name'] == key]
        else:
            rows = [unit for unit in self.units if address(unit['address']) == at]
        if len(rows) != 1:
            raise ValueError('hand unit is missing or ambiguous: ' + str(key))
        return rows[0]

    def selected(self, keys):
        rows = [self.find(key) for key in keys]
        if len({row['address'] for row in rows}) != len(rows):
            raise ValueError('duplicate selected hand unit')
        return sorted(rows, key=lambda row: address(row['address']))

    def snapshot(self, unit):
        """Bind the authored unit and its explicit targeted test driver."""
        files = list(unit.get('sources', []))
        driver = unit.get('tests', {}).get('driver')
        if driver:
            files.append(driver)
        result = {str(file_path(self.root, name)): digest(file_path(self.root, name)) for name in files}
        result[str(ROOT / 'nimbus_hand.h')] = digest(ROOT / 'nimbus_hand.h')
        return result
