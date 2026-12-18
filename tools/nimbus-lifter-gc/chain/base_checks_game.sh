#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# base_checks_game.sh GAME BASE_NAME V3_CORE.so [REC...]: every check a kit/chain BASE core (x86-64-v2: CPUs without AVX2 / BMI2 /
# MOVBE, the owner's FX) needs before it is wired next to the game's v3 release core. Laptop only (replays), through gameslot.sh.
#   1. ISA: MASTER-TOOL-MIRROR/tools/nimbus-release/isa_scan.py (target x86-64-v2, exit 1 on a violation) and a strict count of the three
#      extensions the FX lacks (AVX2 integer/ymm ops, BMI2, MOVBE) - both must be clean.
#   2. no cg_extable section: the base core is the naked form (-DNIMBUS_FM_NAKED_PLAIN), its faults are decoded by the host
#      (nimbus-host-ee.basefm or later: pass it as HOSTBIN_OVERRIDE). (kit/chain/extable_check.py checks the old goto-form cores.)
#   3. exactness, every recording of games/GAME/replay/REFS plus every bench scene (games/GAME/bench/*/SCENE.txt): the base core
#      AND the v3 core (V3_CORE.so) are replayed uncapped on the same host and renderer with the frame digest on; the RAM hash must
#      equal REFS / SCENE.txt, every checkpoint must match, and the base core's RAM hash, frame digest and checkpoint count must equal the
#      v3 core's (the frame digest of a recording is renderer- and GPU-specific, so it is compared core against core, in this
#      session, not against a REFS line that a re-record may be changing).
#   4. fastmem faults of every base-core replay = 0 (NIMBUS_FM_DIAG=1: the "fastmem: N faults" line of the host log); FAULTS_VS_V3=1: equal to the v3 core's count.
#   Also printed: emulated seconds per wall second of both cores (the laptop is hot and shared: indicative only).
# The host is game.env's NIMBUS_HOST_BIN unless HOSTBIN_OVERRIDE=<binary> (printed by replay_digest.sh as "[replay_digest] host:").
# The renderer is game.env's RENDERER_LIVE unless RENDERER=<so>. Results: games/GAME/core/BASE_NAME-checks/{checks.log,runs.tsv}.
# Exit 1 on any failure. A recording that cannot be replayed (missing file) is a failure, not a skip.
set -uo pipefail
GAME=$1; NAME=$2; V3=$(readlink -f "$3"); shift 3
# no game window on the user's display: replays run on a private Xvfb (start it once: Xvfb :94 -screen 0 1280x1024x24 -nolisten tcp &), as rerecord_refs.sh
export DISPLAY=${BASE_DISPLAY:-:94} MESA_VK_WSI_DEBUG=sw SAGAS_NO_PRESENT=1
[ -S "/tmp/.X11-unix/X${DISPLAY#:}" ] || { echo "no display $DISPLAY (start: Xvfb $DISPLAY -screen 0 1280x1024x24 -nolisten tcp &)"; exit 1; }
N=$HOME/nimbus; G=$N/games/$GAME; K=${NIMBUS_TOOL_ROOT:-$N/MASTER-TOOL-MIRROR}/tools/gamecube-kit/chain; CD=${BASE_CORE_DIR:-$G/core}   # Sagas keeps its cores in llvm-core-20261022: BASE_CORE_DIR=that
B=$CD/$NAME/$GAME.so; D=$CD/$NAME-checks; mkdir -p "$D"
[ -f "$B" ] && [ -f "$V3" ] || { echo "missing $B or $V3"; exit 2; }
set -a; . "$G/game.env"; set +a
SO=${RENDERER:-$RENDERER_LIVE}; GS=$N/MASTER-TOOL-MIRROR/tools/nimbus-bench/gameslot.sh; WALL=${REPLAY_WALL:-1500}
log(){ echo "[$(date +%T)] $*" | tee -a "$D/checks.log"; }
fail=0; bad(){ log "FAIL: $*"; fail=1; }
log "base core $B ($(stat -c %s "$B") bytes, sha256 $(sha256sum "$B" | cut -c1-16)); v3 core $V3; renderer $(basename "$SO"); host ${HOSTBIN_OVERRIDE:-$NIMBUS_HOST_BIN} ($(sha256sum "${HOSTBIN_OVERRIDE:-$NIMBUS_HOST_BIN}" | cut -c1-16))"

# 1. ISA
python3 -I "$N/MASTER-TOOL-MIRROR/tools/nimbus-release/isa_scan.py" "$B" > "$D/isa-scan.txt" 2>&1 && log "1a. isa_scan (x86-64-v2): $(head -1 "$D/isa-scan.txt" | sed 's|^[^:]*: ||')" || bad "isa_scan: $(head -3 "$D/isa-scan.txt" | tr '\n' ' ')"
objdump -d --no-show-raw-insn -w "$B" 2>/dev/null | awk -F'\t' '
  NF>=2 { split($2, a, " "); m=a[1]; if (m=="") next; n++
    if ($0 ~ /%ymm/ && (m ~ /^vp/ || m ~ /^vperm/ || m ~ /i128$/ || m ~ /^vpbroadcast/ || m ~ /^vgather/)) avx2++
    if (m ~ /^(shlx|shrx|sarx|rorx|mulx|pdep|pext|bzhi)$/) bmi2++
    if (m ~ /^movbe/) movbe++ }
  END { printf "instructions %d avx2 %d bmi2 %d movbe %d\n", n, avx2, bmi2, movbe }' > "$D/isa-strict.txt"
log "1b. strict scan: $(cat "$D/isa-strict.txt")"
grep -q 'avx2 0 bmi2 0 movbe 0' "$D/isa-strict.txt" || bad "AVX2 / BMI2 / MOVBE instructions in the base core"

# 2. naked form: no cg_extable (the goto form would have one), no slow-label calls: faults are completed by the host's decode of the plain mov + bswap forms
if readelf -W -S "$B" | grep -q ' cg_extable '; then bad "the core has a cg_extable section (goto form: built without -DNIMBUS_FM_NAKED_PLAIN?)"; else log "2. no cg_extable section (naked fastmem: the host decodes the faults)"; fi

# 3 + 4. replays
mapfile -t RECS < <(
  if [ $# -gt 0 ]; then printf '%s\n' "$@"; else
    [ -f "$G/replay/REFS" ] || { echo "$G/replay/REFS does not exist: name the recordings (path:/abs/seg-001.nimrec[:WANT_RAM] ...)" >&2; exit 2; }
    grep -v '^[[:space:]]*#' "$G/replay/REFS" | awk 'NF{print $1}'
    for s in "$G"/bench/*/SCENE.txt; do [ -f "$s" ] && echo "scene:$(basename "$(dirname "$s")")"; done
  fi)
runs=$D/runs.tsv; [ -s "$runs" ] || echo -e "rec\tcore\tram\tframes\tckpt\tfaults\tguarded\temu_s\twall_s" > "$runs"
one() {  # one CORE TAG REC: replay_digest with frame digest + census (+ FM_DIAG for the base core); one line into runs.tsv (cached)
  local core=$1 tag=$2 rec=$3 path want
  case $rec in scene:*) path=$G/bench/${rec#scene:}/seg-001.nimrec;; path:*) path=$(cut -d: -f2 <<< "$rec");; *) path=$G/recordings/$rec/seg-001.nimrec;; esac
  [ -f "$path" ] || { echo "MISSING $path"; return 1; }
  grep -q "^$rec	$tag	" "$runs" 2>/dev/null && return 0
  local fm=; [ "$tag" = base ] && fm=NIMBUS_FM_DIAG=1
  local r; r=$(env $fm CORE="$core" SAGAS_FRAME_DIGEST=1 NIMBUS_GX_CENSUS=1 REPLAY_WALL=$WALL "$GS" "$N/MASTER-TOOL-MIRROR/tools/nimbus-bench/replay_digest.sh" "$GAME" "$path" "$SO" 1 2>&1 | tail -1)
  local L=$HOST_DIR/out/$(grep -o 'rd-[^ )]*\.log' <<< "$r" | head -1)
  local ram fr ck fl gd es
  ram=$(grep -o 'RAM hash [0-9a-f]*' <<< "$r" | cut -d' ' -f3)
  fr=$(grep -o 'frame digest: [0-9]* of [0-9]* frames, [0-9a-f]*' "$L" 2>/dev/null | tail -1 | awk '{print ($3==$5?"":"INCOMPLETE:") $7 }')
  ck=$(grep -o 'checkpoints: [0-9]* matched, [0-9]* mismatched' "$L" 2>/dev/null | tail -1 | awk '{print $2 "/" $4}')
  fl=$(grep -o 'fastmem: [0-9]* faults' "$L" 2>/dev/null | tail -1 | awk '{print $2}')
  gd=$(grep -o 'fastmem: guest memory at [0-9a-fx]*, [0-9]* guarded' "$L" 2>/dev/null | tail -1 | awk '{print $(NF-1)}')
  es=$(grep -o 'stopped: emulated [0-9.]*s in [0-9.]*s' "$L" 2>/dev/null | tail -1 | tr -dc '0-9. ' | awk '{print $1 "\t" $2}')
  echo -e "$rec\t$tag\t${ram:-none}\t${fr:-none}\t${ck:-none}\t${fl:-?}\t${gd:-?}\t${es:-?	?}" >> "$runs"
}
for rec in "${RECS[@]}"; do
  log "replay $rec: v3 then base"
  one "$V3" v3 "$rec"; one "$B" base "$rec"
  # A frame digest of a long recording can differ by ONE frame between two runs of the same core on this shared, loaded laptop (the capture
  # drops or the decoder probe lands differently; seen on the v3 core against both REFS and the base core, 2026-10-31). RAM and checkpoints are
  # exact then. Equal RAM but different frame digests: both cores are run again, up to 2 more times, before the verdict.
  for attempt in 2 3; do
    r1=$(grep "^$rec	v3	" "$runs" | tail -1 | cut -f3,4); r2=$(grep "^$rec	base	" "$runs" | tail -1 | cut -f3,4)
    [ "$(cut -f1 <<< "$r1")" = "$(cut -f1 <<< "$r2")" ] && [ "$(cut -f2 <<< "$r1")" != "$(cut -f2 <<< "$r2")" ] || break
    log "$rec: frame digests differ with equal RAM ($(cut -f2 <<< "$r1") v3, $(cut -f2 <<< "$r2") base): run $attempt of 3"
    awk -F'\t' -v r="$rec" '!($1==r && ($2=="v3" || $2=="base"))' "$runs" > "$runs.tmp" && mv "$runs.tmp" "$runs"; one "$V3" v3 "$rec"; one "$B" base "$rec"
  done
  read -r _ _ vram vfr vck vfl _ _ _ < <(grep "^$rec	v3	" "$runs" | tail -1); read -r _ _ bram bfr bck bfl bgd bemu bwall < <(grep "^$rec	base	" "$runs" | tail -1)
  case $rec in
    scene:*) want=$(sed -n 's/^ram_hash //p' "$G/bench/${rec#scene:}/SCENE.txt");;
    path:*) want=$(cut -d: -f3 <<< "$rec");;   # path:/abs/seg-001.nimrec[:WANT_RAM] (Sagas: no replay/REFS)
    *) want=$(grep "^$rec " "$G/replay/REFS" | awk '{print $2}');;
  esac
  v=PASS
  if [ -n "$want" ]; then [ "${bram:-}" = "$want" ] || v=FAIL; [ "${vram:-}" = "$want" ] || v=FAIL; else [ "${bram:-x}" = "${vram:-y}" ] || v=FAIL; fi   # RAM hash = the reference (both cores), or the v3 core's when none is given
  [ "$bfr" = "$vfr" ] && [ "${bfr#INCOMPLETE}" = "$bfr" ] || v=FAIL                # base frame digest = v3's, complete
  [ "$bck" = "$vck" ] && { [ "${bck##*/}" = 0 ] || [ "$bck" = none ]; } || v=FAIL    # same checkpoints, 0 mismatched (a recording without checkpoints: none = none)
  if [ "${FAULTS_VS_V3:-0}" = 1 ]; then [ "${bfl:-x}" = "${vfl:-y}" ] || v=FAIL   # Sagas: the release tree itself faults (cold sites, decoded exactly): the base core must fault exactly as often as the v3 core
  else [ "${bfl:-x}" = 0 ] || v=FAIL; fi                                           # fastmem faults 0
  [ "${bgd:-x}" = 0 ] || v=FAIL                                                    # no extable: the host reports 0 guarded accesses
  [ $v = PASS ] || fail=1
  log "$rec $v: RAM base ${bram:-none} v3 ${vram:-none} want ${want:-?}; frames base ${bfr:-none} v3 ${vfr:-none}; ckpt base ${bck:-none} v3 ${vck:-none}; faults ${bfl:-?}; guarded ${bgd:-?}"
done
log "speed (uncapped replay, emulated s / wall s; laptop shared and hot: indicative):"
awk -F'\t' 'NR>1 && $8+0>0 {printf "  %-22s %-5s %7.1f / %7.1f s = %.2fx\n", $1, $2, $8, $9, $8/$9}' "$runs" | tee -a "$D/checks.log"
[ $fail = 0 ] && log "BASE CHECKS PASS: $NAME ($GAME)" || log "BASE CHECKS FAIL: $NAME ($GAME)"
exit $fail
