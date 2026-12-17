#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""prelude_swap.py: a generated.h with the Nimbus prelude in place of the emitter's own.

usage: prelude_swap.py GENERATED_H OUT_H [--prelude PATH]

The emitter writes a 116-line support prelude (knobs, call-depth guard, rotate, float bit conversions) at the top of
generated.h, ahead of the function table. OUT_H keeps the header's guard and everything after the prelude (entry
points, prototypes, dispatch declarations: per-game emitter output) and replaces the prelude with an include of
nimbus_prelude.h. Function files of an existing tree still spell the emitter's helper names, so OUT_H maps those
names onto the Nimbus ones; a tree renamed (or regenerated) to the new names needs none of the mapping, and
--no-compat leaves it out.

The prelude's end is found by its last helper (the paired-single store conversion), not by line count, and the
script refuses a header whose layout it does not recognise.
"""
import argparse
import re
import sys
from pathlib import Path

DEFAULT_PRELUDE = Path.home() / "nimbus/runtime/nimbus-cpu/include/nimbus_prelude.h"
GUARD = "RECOMP_GENERATED_H"

# old spelling -> Nimbus spelling (functions, then knobs)
NAMES = [
    ("dolrecomp_rotl32", "nimbus_rotl32"),
    ("dolrecomp_f32_from_bits", "nimbus_f64_from_f32_bits"),
    ("dolrecomp_f32_to_bits", "nimbus_f32_bits_from_f64"),
    ("dolrecomp_f64_from_bits", "nimbus_f64_from_bits"),
    ("dolrecomp_f64_to_bits", "nimbus_f64_bits"),
    ("dolrecomp_ps_from_bits", "nimbus_ps_f64_from_f32_bits"),
    ("dolrecomp_ps_to_bits", "nimbus_ps_f32_bits_from_f64"),
    ("dolrecomp_call_enter", "nimbus_depth_enter"),
    ("dolrecomp_call_leave", "nimbus_depth_leave"),
    ("dolrecomp_call_depth", "nimbus_call_depth"),
    ("DOLRECOMP_C_LOOP_CYCLE_BUDGET", "NIMBUS_LOOP_BUDGET"),
    ("DOLRECOMP_C_MAX_CALL_DEPTH", "NIMBUS_MAX_CALL_DEPTH"),
    ("DOLRECOMP_CPU_GEKKO", "NIMBUS_CPU_IS_GEKKO"),
    ("DOLRECOMP_CPU_NAME", "NIMBUS_CPU_NAME"),
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("generated")
    ap.add_argument("out")
    ap.add_argument("--prelude", default=str(DEFAULT_PRELUDE))
    ap.add_argument("--no-compat", action="store_true")
    a = ap.parse_args()
    lines = Path(a.generated).read_text().splitlines(keepends=True)
    if '#define NIMBUS_GENERATED_H\n' in lines[:10] and '#include "nimbus_prelude.h"\n' in lines[:10]:
        Path(a.out).write_bytes(Path(a.generated).read_bytes())
        print('%s: Nimbus header already includes its runtime prelude; unchanged' % a.out)
        return
    if not any(l.startswith("#define " + GUARD) for l in lines[:10]):
        sys.exit("no %s guard at the top: not an emitter header" % GUARD)
    # the prelude ends with the closing brace of the paired-single store conversion
    start = next((i for i, l in enumerate(lines) if re.match(r"static inline .*\bdolrecomp_ps_to_bits\(", l)), None)
    if start is None:
        sys.exit("prelude end (dolrecomp_ps_to_bits) not found")
    end = next(i for i in range(start, len(lines)) if lines[i].startswith("}")) + 1
    if not any(GUARD in l for l in lines[-6:]):
        sys.exit("no closing %s guard near the end" % GUARD)
    for old, _ in NAMES:  # the rest must not define any helper the prelude now provides
        if any(re.search(r"\bstatic inline\b.*\b%s\(" % old, l) for l in lines[end:]):
            sys.exit("%s is defined after the prelude: unexpected layout" % old)
    head = ["/* generated.h with the Nimbus prelude (prelude_swap.py from %s) */\n" % Path(a.generated).name,
            "#ifndef %s\n" % GUARD, "#define %s\n" % GUARD]
    if not a.no_compat:
        head.append("/* this tree's function files still use the emitter's names for the prelude helpers */\n")
        head += ["#define %s %s\n" % (o, n) for o, n in NAMES]
        head.append("#if defined(DOLRECOMP_CPU_HEADER) && !defined(NIMBUS_CPU_STATE_HEADER)\n"
                    "#define NIMBUS_CPU_STATE_HEADER DOLRECOMP_CPU_HEADER\n#endif\n")
    head.append('#include "%s"\n' % Path(a.prelude).resolve())
    Path(a.out).write_text("".join(head + lines[end:]))
    print("%s: prelude lines 1-%d replaced, %d lines kept" % (a.out, end, len(lines) - end))


if __name__ == "__main__":
    main()
