#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# fold_inventory.sh [GAME...]: the hand-folded x86 intrinsic sources of a kit/chain game's release tree (plan C4): every
# file the release core compiles that names an x86 vector header or intrinsic (immintrin/x86intrin, _mm*/_mm256*, __m128/
# __m256, __AVX2__/__FMA__ guards, __builtin_ia32). Per file: whether the x86 parts sit behind an x86-only guard
# (`guarded`: compiles as plain C on another ISA) or not (`UNGUARDED`: needs an ARM overlay copy, kit/chain/arm/GAME/).
# The release tree comes from games/GAME/core/<RELEASE_CORE dir without -bolt>/BUILD.json (GZEE70: llvm-core c19b);
# .inc files included by those sources are listed too. Default: all three games. Exit 1 when any file is UNGUARDED.
set -uo pipefail
N=$HOME/nimbus; PAT='"[=+&]x"[[:space:]]*\(|immintrin\.h|x86intrin\.h|_mm_[a-z]|_mm256_|__m128|__m256|__AVX2__|__FMA__|__builtin_ia32|__builtin_cpu_supports'
rc=0
for G in ${@:-GZEE70 GD7E70 GZ3E70}; do
  if [ "$G" = GZEE70 ]; then B=$HOME/sagas-gpu-test/llvm-core-20261022/c19b/BUILD.json
    TREE=$(python3 -I -c 'import json,sys; print(json.load(open(sys.argv[1]))["opus_unity"].rsplit("/",1)[0])' "$B")
  else REL=$(set -a; . "$N/games/$G/game.env"; basename "$(dirname "$RELEASE_CORE")" | sed 's/-bolt$//'); B=$N/games/$G/core/$REL/BUILD.json
    TREE=$(python3 -I -c 'import json,sys; print(json.load(open(sys.argv[1]))["tree"])' "$B"); fi
  [ -d "$TREE/funcs" ] || { echo "$G: no tree $TREE"; rc=1; continue; }
  echo "== $G: tree $TREE ($(ls "$TREE/funcs" | wc -l) files)"
  # overlays of the release build (base-redirect and the like) replace files: list them so the reader knows
  python3 -I - "$B" <<'PY'
import json, sys
f = json.load(open(sys.argv[1]))['compile_flags']
ys = [f[i + 1] for i, x in enumerate(f[:-1]) if x == '-ivfsoverlay']
for y in ys:
    for r in json.load(open(y)).get('roots', []):
        for c in r.get('contents', []):
            if c['name'].endswith(('.c', '.inc')): print('  overlay %s: %s -> %s' % (y.rsplit('/', 1)[1], c['name'], c['external-contents']))
PY
  for f in $(grep -lE "$PAT" "$TREE"/funcs/*.c "$TREE"/funcs/*.inc "$TREE"/funcs/*.h 2>/dev/null); do
    n=$(grep -cE "$PAT" "$f")
    # unguarded = an x86 include/intrinsic line that is not inside `#if defined(__x86_64__)` / `__AVX2__` ... (cheap check: the
    # first x86 line of the file precedes any #if that names __x86_64__/__AVX2__/__FMA__/__SSE)
    first=$(grep -nE "$PAT" "$f" | head -1 | cut -d: -f1); guard=$(grep -nE "^#\s*(if|elif|ifdef).*(__x86_64__|__AVX2__|__FMA__|__SSE|_M_X64)" "$f" | head -1 | cut -d: -f1)
    if [ -n "$guard" ] && [ "$guard" -lt "$first" ] && ! awk -v g="$guard" 'NR>g && /^#\s*(else|endif)/ {exit} NR>g && /^#include <(imm|x86)intrin\.h>/ {found=1} END{exit !found}' "$f"; then st=guarded; else st=UNGUARDED; rc=1; fi
    printf '  %-10s %4d x86 lines  %s\n' "$st" "$n" "$f"
  done
done
exit $rc
