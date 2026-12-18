# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Helpers: run words through llvm-mc (mipsel, mips32r2) as a test oracle."""
import os
import re
import shutil
import subprocess

def find_llvm_mc():
    for c in ("/usr/lib/llvm-20/bin/llvm-mc", shutil.which("llvm-mc"),
              shutil.which("llvm-mc-20")):
        if c and os.path.exists(c):
            return c
    return None


def llvm_disasm(words, mc=None, mcpu="mips32r2"):
    try:
        return _disasm(words, mc, mcpu)
    except AssertionError:
        if len(words) == 1:
            return [None]
        h = len(words) // 2   # stream resync quirk: bisect
        return llvm_disasm(words[:h], mc, mcpu) + llvm_disasm(words[h:], mc, mcpu)


def _disasm(words, mc, mcpu):
    """Return list parallel to words: text or None if LLVM rejects."""
    mc = mc or find_llvm_mc()
    lines = []
    for w in words:
        b = w.to_bytes(4, "little")
        lines.append("0x%02x 0x%02x 0x%02x 0x%02x" % tuple(b))
    p = subprocess.run([mc, "--disassemble", "-triple=mipsel",
                        "-mcpu=" + mcpu], input="\n".join(lines) + "\n",
                       capture_output=True, text=True)
    bad = set()
    for m in re.finditer(r"<stdin>:(\d+):\d+: warning", p.stderr):
        bad.add(int(m.group(1)) - 1)
    out = [l.strip() for l in p.stdout.splitlines() if l.strip()]
    res, k = [], 0
    for idx in range(len(words)):
        if idx in bad:
            res.append(None)
        else:
            res.append(out[k])
            k += 1
    assert k == len(out), (k, len(out))
    if len(words) == 1 and not out:
        return [None]
    return res


def llvm_asm(lines, mc=None, mcpu="mips32r2"):
    """Assemble text lines (each one instruction); return list of words."""
    mc = mc or find_llvm_mc()
    src = ".set noat\n" + "\n".join(lines) + "\n"
    p = subprocess.run([mc, "-triple=mipsel", "-mcpu=" + mcpu,
                        "-show-encoding"], input=src, capture_output=True,
                       text=True)
    if p.returncode != 0:
        raise RuntimeError(p.stderr[:500])
    words = []
    for l in p.stdout.splitlines():
        m = re.search(r"encoding: \[(.*?)\]", l)
        if m:
            b = [int(x, 16) for x in m.group(1).split(",")]
            words.append(int.from_bytes(bytes(b), "little"))
    return words
