#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""prelude_rename.py: copy a generated tree with the prelude helpers under their Nimbus names.

usage: prelude_rename.py TREE_IN TREE_OUT [--replace NAME=FILE]...

TREE_IN/funcs/*.c and *.h get every emitter spelling of a prelude helper (prelude_swap.py's NAMES) renamed to its
Nimbus name and the emitter's first-line marker replaced; the other files are copied (not linked: an in-place edit
in one tree must never reach the other). TREE_OUT/unity/*.c are TREE_IN's batches with their includes pointed at TREE_OUT/funcs.
--replace puts FILE in place of funcs/NAME (after renaming it too), e.g. a hand-edited sagas_dc.h.
The function table and the guard in generated.h stay as they are; build with prelude_swap.py's header.
"""
import argparse
import os
import re
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from prelude_swap import NAMES  # noqa: E402

MARKER_OLD = "// DolRecomp output"
MARKER_NEW = "// Nimbus: recompiled guest function"
WORD = re.compile(r"\b(%s)\b" % "|".join(re.escape(o) for o, _ in NAMES))
NEW = dict(NAMES)


def rename(text):
    text = WORD.sub(lambda m: NEW[m.group(1)], text)
    if text.startswith(MARKER_OLD):
        text = MARKER_NEW + text[len(MARKER_OLD):]
    return text


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("tree_in")
    ap.add_argument("tree_out")
    ap.add_argument("--replace", action="append", default=[])
    a = ap.parse_args()
    src, dst = Path(a.tree_in).resolve(), Path(a.tree_out)
    if dst.exists():
        sys.exit("%s exists" % dst)
    if (src / 'manifest.json').is_file():
        if a.replace:
            sys.exit('Nimbus trees attach hand units through the registry; emitted files are immutable')
        shutil.copytree(src, dst)
        print('%s: Nimbus tree copied unchanged' % dst)
        return
    repl = dict(r.split("=", 1) for r in a.replace)
    (dst / "funcs").mkdir(parents=True)
    (dst / "unity").mkdir()
    changed = linked = 0
    for f in sorted((src / "funcs").iterdir()):
        out = dst / "funcs" / f.name
        if f.name in repl:
            out.write_text(rename(Path(repl.pop(f.name)).read_text()))
            changed += 1
            continue
        if f.suffix not in (".c", ".h"):
            shutil.copy2(f, out)
            linked += 1
            continue
        text = f.read_text()
        new = rename(text)
        if new == text:
            shutil.copy2(f, out)
            linked += 1
        else:
            out.write_text(new)
            changed += 1
    if repl:
        sys.exit("--replace names not in the tree: %s" % ", ".join(repl))
    # the batches name function files by their /workspace path; point them at the new tree
    old_ws = [str(src / "funcs") + "/"]
    ws = Path("/workspace").resolve()
    if str(src).startswith(str(ws) + "/"):
        old_ws.append("/workspace/" + str(src.relative_to(ws)) + "/funcs/")
    new_dir = str(dst.resolve() / "funcs") + "/"
    if str(dst.resolve()).startswith(str(ws) + "/"):
        new_dir = "/workspace/" + str(dst.resolve().relative_to(ws)) + "/funcs/"
    for b in sorted((src / "unity").glob("*.c")):
        t = b.read_text()
        for o in old_ws:
            t = t.replace('#include "' + o, '#include "' + new_dir)
        (dst / "unity" / b.name).write_text(t)
    for extra in ("MANIFEST.json",):
        if (src / extra).exists():
            shutil.copy2(src / extra, dst / extra)
    left = sum(1 for f in (dst / "funcs").glob("*.[ch]") if WORD.search(f.read_text(errors="replace")))
    print("%s: %d files renamed, %d copied as they are; %d still use an old name" % (dst, changed, linked, left))


if __name__ == "__main__":
    main()
