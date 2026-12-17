#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Split a combined lifted.c (emit.py) into N function TUs + dispatch.c (entry tables, overlay table, dispatcher)
+ module.c (NimbusPspProgram + nimbus_psp_get_module) + preamble.h + MANIFEST.txt.

Functions are distributed in guest-address order into N TUs of roughly equal source size, so a function's
neighbours (its usual callees) tend to share a TU. Output is deterministic (no timestamps; stale TUs removed).

usage: split_tu.py lifted.c OUTDIR --tus N
"""
import argparse
import hashlib
import os
import pathlib
import re

FUNC_RE = re.compile(r'^/\*@FUNC (\w+)\*/$', re.M)


def direct_word_index(table):
    """Immutable word PC -> entry ordinal + 1 for compact, overlay-free lifts."""
    start = table.index("psp_lift_main_entries[] = {")
    end = table.index("};", start)
    entries = table[start:end].splitlines()[1:]
    pcs = [int(re.fullmatch(r"\{0x([0-9a-f]+)u, \w+, \d+u\},", row)[1], 16) for row in entries]
    if not pcs or len(pcs) > 65535 or pcs != sorted(set(pcs)) or any(p & 3 for p in pcs):
        raise ValueError("direct dispatch requires sorted unique aligned entries fitting uint16")
    if "enum { OVERLAY_COUNT = 0," not in table or pcs[-1] - pcs[0] >= 4*1024*1024:
        raise ValueError("direct dispatch requires a compact, overlay-free main image")
    i = table.index("NIMBUS_PSP_GAME_EXPORT void nimbus_psp_game_dispatch(")
    start = table.index("  if (OVERLAY_COUNT", i)
    end = table.index("  if (!fn)", start)
    words = [0] * ((pcs[-1]-pcs[0]) // 4 + 1)
    for k, pc in enumerate(pcs):
        words[(pc-pcs[0]) // 4] = k+1
    decl = "static const uint16_t pc_to_entry[] = {\n" + "".join(
        ",".join(map(str, words[k:k+32])) + ",\n" for k in range(0,len(words),32)) + "};\n"
    lookup = ("  const uint32_t off = a - %#xu;\n"
              "  if (!(off & 3u) && off / 4u < %du) {\n"
              "    uint32_t ordinal = pc_to_entry[off / 4u];\n"
              "    if (ordinal) fn = psp_lift_main_entries[ordinal - 1u].fn;\n  }\n") % (pcs[0],len(words))
    return table[:i] + decl + table[i:start] + lookup + table[end:]


def split(src, outdir, tus, direct_dispatch=False):
    text = pathlib.Path(src).read_text()
    if direct_dispatch:
        a = text.index("/*@TABLES*/")
        b = text.index("/*@MODULE*/", a)
        text = text[:a] + direct_word_index(text[a:b]) + text[b:]
    pre_s = text.index("/*@PREAMBLE*/")
    pre_e = text.index("/*@ENDPREAMBLE*/")
    tab_s = text.index("/*@TABLES*/")
    mod_s = text.index("/*@MODULE*/")
    end_s = text.index("/*@END*/")
    preamble = text[pre_s + len("/*@PREAMBLE*/"):pre_e]
    funcs_blob = text[pre_e + len("/*@ENDPREAMBLE*/"):tab_s]
    marks = list(FUNC_RE.finditer(funcs_blob))
    funcs = []
    for k, m in enumerate(marks):
        e = marks[k + 1].start() if k + 1 < len(marks) else len(funcs_blob)
        funcs.append((m.group(1), funcs_blob[m.end():e].strip("\n")))
    out = pathlib.Path(outdir)
    out.mkdir(parents=True, exist_ok=True)
    for old in out.glob("fn_*.c"):
        old.unlink()
    (out / "preamble.h").write_text("#pragma once\n" + preamble.strip("\n") + "\n")
    total = sum(len(b) for _, b in funcs)
    tus = max(1, min(tus, len(funcs) or 1))
    target = total / tus
    files = []
    cur, size, idx = [], 0, 0

    def flush():
        nonlocal cur, size, idx
        if not cur:
            return
        name = "fn_%03d.c" % idx
        (out / name).write_text('#include "preamble.h"\n' + "\n".join(cur) + "\n")
        files.append(name)
        cur, size, idx = [], 0, idx + 1

    for name, body in funcs:
        cur.append(body)
        size += len(body)
        if size >= target and idx < tus - 1:
            flush()
    flush()
    (out / "dispatch.c").write_text('#define TABLE_LINKAGE\n#include "preamble.h"\n' + text[tab_s + len("/*@TABLES*/"):mod_s].strip("\n") + "\n")
    files.append("dispatch.c")
    (out / "module.c").write_text('#define TABLE_LINKAGE\n#define NIMBUS_PSP_SPLIT_MODULE 1\n#include "preamble.h"\n'
                                  + text[mod_s + len("/*@MODULE*/"):end_s].strip("\n") + "\n")
    files.append("module.c")
    (out / "MANIFEST.txt").write_text("\n".join(files) + "\n")
    digest = hashlib.sha256(text.encode()).hexdigest()
    (out / "SOURCE.sha256").write_text("%s  %s\n" % (digest, os.path.basename(src)))
    print("%d functions -> %d function TUs + dispatch.c + module.c in %s (source sha256 %s)" % (
        len(funcs), len(files) - 2, out, digest[:16]))
    return files


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("lifted")
    ap.add_argument("outdir")
    ap.add_argument("--tus", type=int, default=64)
    ap.add_argument("--direct-dispatch", action="store_true", help="index word PCs directly (compact overlay-free cores only)")
    a = ap.parse_args()
    if a.tus < 1:
        ap.error("--tus must be >= 1")
    split(a.lifted, a.outdir, a.tus, a.direct_dispatch)


if __name__ == "__main__":
    main()
