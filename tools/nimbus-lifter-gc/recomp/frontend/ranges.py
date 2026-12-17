# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""MAP ranges and gap tiling; no dependence on generated C."""
from dataclasses import dataclass
import csv
import re


@dataclass(frozen=True, order=True)
class FunctionRange:
    start: int
    end: int
    name: str = ""
    kind: str = "map"

    @property
    def symbol(self):
        return f"func_{self.start:08X}"


def read_ranges(text):
    rows = csv.DictReader(text.splitlines(), delimiter="\t")
    return validate([FunctionRange(int(r["addr"], 16), int(r["end"], 16),
                                   r.get("name", ""), r.get("kind", "map")) for r in rows])


def validate(ranges, image=None):
    ranges = sorted(ranges)
    for index, r in enumerate(ranges):
        if r.start < 0 or r.end > 1 << 32 or r.start >= r.end or (r.start | r.end) & 3:
            raise ValueError(f"invalid function range {r}")
        if index and r.start < ranges[index - 1].end:
            raise ValueError(f"overlapping function range {r}")
        if image and not any(s.address <= r.start < r.end <= s.end for s in image.text):
            raise ValueError(f"range outside text: {r}")
    return tuple(ranges)


def read_map(text):
    symbols = {}
    hexadecimal = re.compile(r"^(?:0x)?[0-9A-Fa-f]+$")
    for line in text.splitlines():
        words = line.split()
        if len(words) < 3:
            continue
        count = 0
        while count < len(words) and hexadecimal.fullmatch(words[count]):
            count += 1
        # The usual address,size,name layout; CodeWarrior starts with section offset,size,address.
        if count < 2:
            continue
        address = int(words[2] if count >= 3 else words[0], 16)
        size = int(words[1], 16)
        name = " ".join(words[count:])
        if size:
            previous = symbols.get(address)
            row = FunctionRange(address, address + size, name)
            if previous and previous.end != row.end:
                raise ValueError(f"conflicting MAP sizes at {address:08X}")
            symbols.setdefault(address, row)
    return tuple(sorted(symbols.values()))


def tile(image, symbols):
    ranges = []
    for section in image.text:
        cursor = section.address
        for symbol in symbols:
            if not section.address <= symbol.start < section.end:
                continue
            end = min(symbol.end, section.end)
            if symbol.start < cursor:
                raise ValueError(f"MAP overlap at {symbol.start:08X}")
            if cursor < symbol.start:
                ranges.append(FunctionRange(cursor, symbol.start, "", "gap"))
            ranges.append(FunctionRange(symbol.start, end, symbol.name))
            cursor = end
        if cursor < section.end:
            ranges.append(FunctionRange(cursor, section.end, "", "gap"))
    return validate(ranges, image)
