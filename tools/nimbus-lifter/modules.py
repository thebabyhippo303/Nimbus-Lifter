# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""The extra pieces of code on a GameCube disc: modules (REL files) that a game loads while it runs.

Many games keep part of their code in them: menus, battles, levels. The main executable alone starts, and stops when it loads the first
one. find() searches the whole disc for them, also inside archives and compressed files, and checks each one with the kit's own loader.
As a program it lists them: modules.py DISC
"""
from __future__ import annotations

import bisect
import hashlib
import json
import mmap
import struct
import sys
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

HEADERS = {1: 0x40, 2: 0x48, 3: 0x4C}       # version of the format -> where the list of sections starts, right after the header
BASE = 0x81000000                           # the Lifter's checks want some address


@dataclass(frozen=True)
class Module:
    id: int
    where: str                  # the file on the disc
    data: bytes
    bss: int                    # bytes of its own empty memory
    imports: tuple[int, ...]    # other modules it refers to. 0 is the main program

    @property
    def sha(self) -> str:
        return hashlib.sha256(self.data).hexdigest()


def _unpack_yaz0(src: bytes, at: int = 0, limit: int = 0) -> bytes:
    """Nintendo's Yaz0 compression. limit: only the first bytes, to see what it is."""
    want, = struct.unpack_from(">I", src, at + 4)
    want = min(want, limit) if limit else want
    out, i = bytearray(), at + 16
    try:
        while len(out) < want:
            bits, i = src[i], i + 1
            for k in range(7, -1, -1):
                if bits >> k & 1:
                    out.append(src[i])
                    i += 1
                else:
                    a, b = src[i], src[i + 1]
                    i += 2
                    n = a >> 4
                    if n:
                        n += 2
                    else:
                        n = src[i] + 18
                        i += 1
                    back = ((a & 15) << 8 | b) + 1
                    if back >= n:
                        out += out[len(out) - back:len(out) - back + n]
                    else:
                        for _ in range(n):
                            out.append(out[-back])
                if len(out) >= want:
                    break
    except IndexError:
        return b""
    return bytes(out[:want])


def _unpack_lzss(src: bytes, at: int, size: int, limit: int = 0) -> bytes:
    """The old LZSS with a window of 4 KB, as in the archives of the Pokemon games and in .lz files. size: of the unpacked file."""
    want = min(size, limit) if limit else size
    window, w = bytearray(4096), 0xFEE
    out, i, bits = bytearray(), at, 0
    try:
        while len(out) < want:
            bits >>= 1
            if not bits & 0x100:
                bits, i = src[i] | 0xFF00, i + 1
            if bits & 1:
                chunk = src[i:i + 1]
                i += 1
            else:
                a, b = src[i], src[i + 1]
                i += 2
                back, chunk = a | (b & 0xF0) << 4, bytearray()
                for k in range((b & 15) + 3):
                    c = window[back + k & 4095]
                    chunk.append(c)
                    window[w] = c
                    w = w + 1 & 4095
                out += chunk
                continue
            out += chunk
            window[w] = chunk[0]
            w = w + 1 & 4095
    except IndexError:
        return b""
    return bytes(out[:want])


def _length(raw, at: int) -> int:
    """How long the module at this place is, or 0 when there is none."""
    if at < 0 or at + 0x4C > len(raw):
        return 0
    ident, nxt, prv, count, table = struct.unpack_from(">5I", raw, at)
    version, = struct.unpack_from(">I", raw, at + 0x1C)
    if not 0 < ident < 1 << 24 or nxt or prv or not 2 <= count <= 64 or HEADERS.get(version) != table:
        return 0
    bss, rel, imp, size = struct.unpack_from(">4I", raw, at + 0x20)
    if bss > 24 << 20 or size % 8 or size > 0x4000 or not table <= imp < 24 << 20 or not table <= rel < 24 << 20:
        return 0
    end = max(imp + size, rel)
    for k in range(count):
        if at + table + 8 * k + 8 > len(raw):
            return 0
        where, n = struct.unpack_from(">2I", raw, at + table + 8 * k)
        if where & ~1:
            end = max(end, (where & ~1) + n)
    for k in range(size // 8):                 # the last list of relocations ends the file in most modules
        if at + imp + 8 * k + 8 > len(raw):
            return 0
        stream, = struct.unpack_from(">I", raw, at + imp + 8 * k + 4)
        if not rel <= stream < 24 << 20:
            return 0
        i = at + stream
        while i + 8 <= len(raw) and raw[i + 2] != 203:
            i += 8
        end = max(end, i + 8 - at)
    return end if at + end <= len(raw) else 0


def find(disc: Path, progress: Callable[[float, str], None] | None = None) -> tuple[list[Module], list[str]]:
    """(the disc's modules in the order of their numbers, what is wrong with some of them in words)."""
    say = progress or (lambda f, t: None)
    tools = str(Path(__file__).resolve().parents[1] / "nimbus-lifter-gc")
    if tools not in sys.path:
        sys.path.insert(0, tools)
    from gxtex.disc import Disc
    from recomp.frontend import rel

    found: dict[tuple[int, str], Module] = {}

    def take(raw, at: int, where: str) -> int:
        n = _length(raw, at)
        if not n:
            return 0
        data = bytes(raw[at:at + n])
        try:
            m = rel.load(data, BASE)
        except (ValueError, struct.error, IndexError):
            return 0
        if any(s.executable and s.data for s in m.sections):
            one = Module(m.identifier, where, data, struct.unpack_from(">I", data, 0x20)[0], tuple(sorted({i for i, _ in m.imports} - {m.identifier})))
            found.setdefault((one.id, one.sha), one)
        return n

    def search(raw, where: Callable[[int], str], share: tuple[float, float] | None = None) -> None:
        for k, table in enumerate(HEADERS.values()):
            mark, at = struct.pack(">I", table), -1
            while (at := raw.find(mark, at + 1)) >= 0:
                if at % 4 == 0 and at >= 0x10:
                    take(raw, at - 0x10, where(at))
                if share and at % 4096 == 0:
                    say(share[0] + (share[1] - share[0]) * (k + at / len(raw)) / len(HEADERS), "Looking for extra pieces of code on the disc")

    with Disc(disc) as d:
        files = sorted(((f.offset, f.offset + f.size, f.path) for f in d.files if f.size), key=lambda f: f[0])
        starts = [f[0] for f in files]

        def path_at(at: int) -> str:
            k = bisect.bisect_right(starts, at) - 1
            return files[k][2] if k >= 0 and at < files[k][1] else "outside the files"

        with disc.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as raw:
            search(raw, path_at, (0.0, 0.6))
            packed: list[tuple[int, str, Callable[[int], bytes]]] = []         # (where, file, how to unpack it: all of it, or only so many bytes)
            at = -1
            while (at := raw.find(b"Yaz0", at + 1)) >= 0:
                if at % 4 == 0 and raw[at + 8:at + 16] == bytes(8):
                    packed.append((at, path_at(at), lambda n, a=at: _unpack_yaz0(raw, a, n)))
            at = -1
            while (at := raw.find(b"LZSS", at + 1)) >= 0:
                size, = struct.unpack_from(">I", raw, at + 4) if at % 4 == 0 and at + 16 < len(raw) else (0,)
                if 0x4C <= size < 24 << 20:
                    packed.append((at, path_at(at), lambda n, a=at, s=size: _unpack_lzss(raw, a + 16, s, n)))
            for at, end, path in files:
                if path.lower().endswith(".lz") and end - at > 16:
                    small, size = struct.unpack_from("<2I", raw, at)
                    if abs(small - (end - at)) <= 32 and 0x4C <= size < 24 << 20:
                        packed.append((at, path, lambda n, a=at, s=size: _unpack_lzss(raw, a + 8, s, n)))
            for n, (_, path, unpack) in enumerate(packed):
                say(0.6 + 0.4 * n / len(packed), "Looking for extra pieces of code in compressed files")
                head = unpack(0x80)
                if head[:4] == b"RARC" or _looks_like_one(head):
                    whole = unpack(0)
                    if not take(whole, 0, path):
                        search(whole, lambda _at, p=path: p)
    out = sorted(found.values(), key=lambda m: m.id)
    wrong = []
    for m in out:
        twins = [x for x in out if x.id == m.id]
        if len(twins) > 1 and m is twins[0]:
            wrong.append(f"{len(twins)} different modules have the number {m.id} ({', '.join(x.where for x in twins[:4])})")
        if any(m.imports):
            wrong.append(f"{m.where} refers to other modules ({', '.join(str(i) for i in m.imports if i)})")
    return out, wrong


def _looks_like_one(head: bytes) -> bool:
    if len(head) < 0x4C:
        return False
    ident, nxt, prv, count, table = struct.unpack_from(">5I", head, 0)
    return 0 < ident < 1 << 24 and not nxt and not prv and 2 <= count <= 64 and table in HEADERS.values()


def write_images(modules: list[Module], folder: Path, gx_profile: Path | None) -> list[dict]:
    """Write each module and its profile into folder, and return the entries for a profile's "images". Module 5 gets the prefix m5_.
    gx_profile: the main executable's Direct GX description. A module draws through the main executable's GXBegin."""
    options = {}
    if gx_profile:
        main = json.loads(gx_profile.read_text(encoding="utf-8"))
        layout = {k: main[k] for k in ("gx_lib", "GXBegin", "GXBegin_sth", "GXBegin_count_reg", "gxdata", "own_draws") if k in main}
        (folder / "gx.json").write_text(json.dumps({**layout, "GXBegin_external": True}), encoding="utf-8")
        options["gx_profile"] = "gx.json"
    images = []
    for m in modules:
        (folder / f"m{m.id}.rel").write_bytes(m.data)
        (folder / f"m{m.id}.json").write_text(json.dumps({"schema": 1, "target": "gc", "id": f"M{m.id % 100000:05d}", "options": options}), encoding="utf-8")
        images.append({"file": str(folder / f"m{m.id}.rel"), "profile": str(folder / f"m{m.id}.json"), "prefix": f"m{m.id}_",
                       "relocatable": True, "found_in": m.where})
    return images


if __name__ == "__main__":
    modules, problems = find(Path(sys.argv[1]))
    for m in modules:
        print(f"{m.id:6}  {len(m.data):8,} bytes + {m.bss:8,} of memory  {m.where}")
    print(f"{len(modules)} modules" + "".join(f"\nproblem: {p}" for p in problems))
