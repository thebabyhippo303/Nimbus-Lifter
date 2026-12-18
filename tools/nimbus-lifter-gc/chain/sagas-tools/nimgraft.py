#!/usr/bin/env python3
"""nimgraft.py - carry a hand-written fast path from one generated tree onto a regenerated one.

    nimgraft.py BASE MODIFIED TARGET OUT

BASE is the generated file the fast path was written against (e.g. tree-cg13/funcs/func_X.c), MODIFIED is
that file with the fast path (tree-hot-nimbus5/funcs/func_X.c), TARGET is the same function from a newer
generator (tree-c16g2/funcs/func_X.c). Every BASE->MODIFIED hunk is re-applied to TARGET by content:

  - a replaced/deleted run of BASE lines must occur exactly once in TARGET;
  - an insertion is anchored on the BASE line before it (or, at the top, the line after it), which must
    occur exactly once in TARGET;
  - an insertion after the last BASE line is appended.

Nothing is guessed: a missing or ambiguous anchor is an error. After applying, identifiers the inserted text
uses that look generator-local (label_/loop_/cg_bail_/func_X_orig/n*_cg_) must be defined in OUT.
Exit 0 = OUT written, 1 = refused (reason on stderr).
"""
import difflib
import re
import sys


def die(msg):
    sys.stderr.write("nimgraft: " + msg + "\n")
    sys.exit(1)


def find_unique(lines, seq, what):
    n = len(seq)
    hits = [i for i in range(len(lines) - n + 1) if lines[i:i + n] == seq]
    if len(hits) != 1:
        die("%s: %d matches in target for %r" % (what, len(hits), seq[0][:120]))
    return hits[0]


def main():
    if len(sys.argv) != 5:
        die("usage: nimgraft.py BASE MODIFIED TARGET OUT")
    base, mod, tgt = (open(p).read().split("\n") for p in sys.argv[1:4])
    ops = [o for o in difflib.SequenceMatcher(None, base, mod, autojunk=False).get_opcodes() if o[0] != "equal"]
    # Resolve every hunk to a target position first (against the unmodified target), then apply bottom-up.
    edits = []   # (start, end, new_lines) in target coordinates
    inserted = []
    for tag, i1, i2, j1, j2 in ops:
        new = mod[j1:j2]
        inserted += new
        if tag in ("replace", "delete"):
            s = find_unique(tgt, base[i1:i2], "hunk @base:%d" % (i1 + 1))
            edits.append((s, s + (i2 - i1), new))
        elif i1 >= len(base) or (i1 == len(base) - 1 and base[i1] == ""):
            # insertion at end of file (keep the trailing empty element last)
            pos = len(tgt) - 1 if tgt and tgt[-1] == "" else len(tgt)
            edits.append((pos, pos, new))
        elif i1 > 0:
            a = find_unique(tgt, [base[i1 - 1]], "anchor @base:%d" % i1)
            edits.append((a + 1, a + 1, new))
        else:
            a = find_unique(tgt, [base[0]], "anchor @base:1")
            edits.append((a, a, new))
    edits.sort(key=lambda e: e[0])
    for k in range(1, len(edits)):
        if edits[k][0] < edits[k - 1][1]:
            die("overlapping hunks at target line %d" % (edits[k][0] + 1))
    out = list(tgt)
    for s, e, new in reversed(edits):
        out[s:e] = new
    text = "\n".join(out)
    body = "\n".join(inserted)
    local = set(re.findall(r"\b((?:label|loop|cg_bail)_[A-Za-z0-9_]+|func_[0-9A-F]{8}_orig|n[0-9]*_cg_[0-9A-F]{8})\b", body))
    missing = []
    for ident in sorted(local):
        if ident.startswith("label_"):
            ok = re.search(r"^\s*" + re.escape(ident) + r":", text, re.M)
        else:
            ok = re.search(r"\b" + re.escape(ident) + r"\s*\(CPUState\*", text)
        if not ok:
            missing.append(ident)
    if missing:
        die("inserted code uses symbols not defined in the result: " + " ".join(missing))
    open(sys.argv[4], "w").write(text)
    sys.stderr.write("nimgraft: %d hunks, +%d lines -> %s\n" % (len(edits), len(inserted), sys.argv[4]))


if __name__ == "__main__":
    main()
