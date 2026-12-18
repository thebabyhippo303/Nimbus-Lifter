# Lessons from Sagas (what cost us time, what paid off)

Each entry: what happened, the evidence, and what to do on the next game.

## Build and toolchain
- **A comment silently disabled the fast header.** A `#` comment in build.py's fast() swallowed the `return`; every
  matched-C file then compiled against the slow header (gather-pipe writes and VMEM reads through host hooks, ~6% of the
  CPU thread) and nothing failed. *Do:* after any build-script edit, check that a known matched-C object references the
  fast header (count `fastdeps` includes, or grep the object for movbe fastmem loads).
- **Include rewriting must follow every include.** The fast-header rewrite only followed direct `#include`s of
  tw_prelude.h/hy_rt.h; 613 matched-C files reach cpu.h through native_modules.h, included .c files or headers outside
  `deps/`. Result: 238M VMEM reads + 75M writes per 95 s through the host hook. Fixed by following every quoted include
  (resolve like the compiler: including file's directory, then -I dirs) and rewriting only files whose mapping changes.
  *Check:* `SAGAS_MMIO_HIST=1` must show vmem=0 for reads and writes.
- **build.py's object cache key is source sha + command line, not included-file content.** Always build into a fresh
  out dir (or delete the objects whose headers changed). A ThinLTO cache makes relinks after small changes ~1 min.
- **Unity batches**: hand-written files that share a batch collide on static helper names (nim_f32bits, nim_gx_ok).
  Give each file's private helpers a file prefix; syntax-check all batches before a long build.
- **argparse**: pass values that start with `-` as `--cflags=VALUE`.
- **Scripts**: chmod +x before use; never `nohup ... &` from a tool call (it died with the shell; the pipeline "ran"
  for hours without starting).

## Dispatcher and calls (the biggest wins)
- **Always-cold inline gates.** The inliner tagged GXSetArray's inline sites kind=gen (gate on sagas_dc_allow) although
  GXSetArray is a matched-C replacement (allow is always 0): every call and return went through the dispatcher, ~51M
  round trips per 90 s. Root cause: the generator's replacement list (repl_eff.json, 5910) was older than the core's
  (5935). *Do:* generators read the core's live replacement table (core_repl.py); look at the top
  `SAGAS_DISPATCH_HIST` entries and explain each one.
- **`sc` unwinds.** GXFlush calls PPCSync (`sc; blr`); each one raised an exception, ran the 0xC00 handler through the
  host's vector-stub interpreter and unwound the whole host call chain (~6 dispatcher entries per flush, ~32M per run).
  Fixed with a host HLE hook that runs the exact handler effects in place. *Check the handler words per game* (the SDK
  variant differs; the hook logs "PPCSync HLE off" with the words when it does not recognise them).
- **No-op calls**: RenderState__Change (48M calls/run) usually changes nothing; a precondition-checked no-op path in
  sagas_dc_try removes the call entirely, exactly.
- **Direct-linked matched C** (hy_call -> callee in place): 88% of 40M bridge calls completed in place. Needed seven
  exactness fixes (exception parking, depth-8 park, -1024 service threshold, replacement-returns-0 path, missing
  generated table, harness hook, per-fiber direct-call depth).
- **Bigger direct-call budget is a trap**: raising SAGAS_DC_BUDGET to 16384 livelocked (the bridge, compiled
  separately, kept 4096). Budgets must be one shared definition.

## Hot functions
- Exact hand fast paths with a fallback work: FindBestFitBlock 3.4x, Matrix__Invert 9.9x, GX matrix loads 2.5-2.8x,
  ComposeMatrix 1.93x, ReverbSTDCallback ~4x. Pattern: validate preconditions up front, compute in host locals, commit
  only when everything is proven, otherwise run the generated code from the start.
- **Exhaustive checks beat argument**: lfs/stfs round trip verified for all 2^32 bit patterns made the
  Matrix__Copy4x4 word copy provably exact.
- Adversarial verifiers find what difftest cannot (its random states rarely reach fast paths): the reverb rewrite had
  a signed-zero bug (f11 accepted when only finite, compared with -0 == +0); direct-link had a pending-exception bug.
- Translator re-translation (gen5) abandons on gather-pipe stores and inline `bclr`; it is useless on draw functions
  until it supports them.

## Measurement
- Use CPU-thread instructions for A/B; cycles vary 11.8G-17G for identical work depending on P/E core.
- The CPU thread is the bottleneck (about 2x the GX thread on Sagas); renderer gains matter only once it drops below.
- An unBOLTed test core has ~2x the i-cache stalls of a BOLTed one: instruction cuts do not show as cycles until the
  release pipeline runs. Do not judge a fold by test-core cycles.
- perf needs `SAGAS_HUGETEXT=0` for symbols (hugetext relocates the core's text).
- Verify thread IDs before `perf record -t` (an empty TID silently records something else).

## Dead ends (measured, do not repeat blindly)
- GX HLE stage 1 (structured GX commands): -2.3% instructions, 0% cycles; stage 2 (captured draws) crashed the renderer
  in gameplay. inc-opt8 (no asm goto), pass-A call sync, FP clones, decode SIMD, adaptive loop budget, HY_DISABLE=all
  (15% slower).

## Process
- Fold everything, then run PGO/CSPGO/BOLT once (user rule). Training: the user's own varied play + scripted runs;
  record BOLT while the user plays.
- Tell the user before building or starting long jobs; report test-core results as instructions, not "% faster".
- Texture dumping during training play collects the texture set for free (renderer `SAGAS_TEX_DUMP`).

## Textures (Nimbus Texture Tools)
- Dump at decode time, keyed by the Dolphin custom-texture scheme (XXH64 of the base-level texels + XXH64 of the
  referenced palette range); dump, static extractor and pack loader share one key function (gc_texture_key) so they
  cannot drift. Validate the static extractor against the runtime dump: 345/346 names and every pixel matched on Sagas.
- Movies and per-frame buffers flood a dump (331 of 396 files were 640x480 FMV frames): treat an address that shows
  more than 3 distinct contents as dynamic and drop it.
- Sagas-specific quirks the extractor had to learn (expect similar ones per engine): paletted textures with an alpha
  palette are drawn twice (colour + IA8 alpha variant, each its own key); CMPR textures with a flag carry a separate I8
  alpha texture; .dbu files are many .dbl/.dbp streams merged.
- Static extraction gets everything at once (Sagas: 4,166 unique textures, 15 MB PNG, 7 s); runtime dumping only gets
  what was drawn. Dump during training play anyway: it costs nothing and validates the extractor.
- Drive: rclone with drive.file scope; rclone's shared client ID is being retired in 2026 (make our own).

## Profiling (Nimbus Profiler)
- One suite per game, then a report keyed on patterns: dispatcher reasons, slow-path memory, bottleneck thread, hot
  functions named from the symbol map, functions already folded (differ from the base tree) marked so the next
  round starts from fresh candidates. On Sagas the report, fed this morning's logs, ranked the fast-header gap,
  dispatcher round trips and budget exits exactly as we found them by hand, and surfaced one untouched hot function
  (Sphere__Render, matched C, 1.2%).
- Never profile while the user plays a training session: the suite waits for any "*-train" HUD session.

## Renderer correctness: per-frame caches
- The uniform dedup cache (push_uniform) lived in the frame packet, which is reused per frame slot, and was never
  cleared: it returned uniform-buffer offsets recorded in an EARLIER frame while the buffer is re-mapped empty every
  frame, and after 4,096 entries it stopped learning, so most "hits" were cross-frame. It looked correct only because
  the reused staging memory usually still held the same bytes in a static scene. Fixed: cleared when the frame's
  uniform buffer is mapped (Nimbus GX Renderer), plus a previous-block pre-check before hashing. Any cache that stores
  offsets into per-frame buffers must be reset with them; suspect such caches for intermittent "flashing" glitches.
- A GX parser that fails the whole stream on one unappliable register write turns a recoverable condition into a
  crash: "BP register handler rejected opcode=97" ended every long Sagas training session (and an earlier C12S one)
  after 6-20 minutes; it looked like the user closing the window. Make such writes non-fatal (log reg/value, keep the
  old binding) and find the root cause from the logged register. Grep every session log for "SAGAS GX failed".

## Lazy FPU switching vs hybrid / native C (Sagas C15, 2026-10-22)
Dolphin OS switches FPU contexts lazily: after a thread switch MSR.FP is clear and the thread's FPRs stay in its
saved OSContext until its first FP instruction traps (FP unavailable, 0x800). Generated code checks this before
every FP instruction (`ppc_fp_available_inline`). Hand-written / matched C that writes `ctx->fpr` directly (call
arguments, float returns) or reads it after a guest call that may have switched threads MUST take that trap first
(`hy_fp_claim`), or the OS reload overwrites the values. Symptom: rare, timing-dependent wrong floats - here a
zero-size allocation assert that froze the game in one cutscene ~1 run in 4. Any game ported with hybrid C needs it.
Debug kit that found it: rotating auto save states (SAGAS_AUTOSTATE), replay loop, SAGAS_RAM_DUMP + back-chain walk
of the frozen thread (Assert_Prompt frame), recompute the expected value from RAM constants.

## C15 architecture on a new game (Budokai 2 fixture, 2026-10-22)
Headless A/B, exactly 60 s of emulated time (uncapped, --emu-seconds; load-independent), 5 rounds: plain DOL-only core
215.3G instructions; + Sagas idioms (sc-hle, cp-run, fp-inline) ~0%; + C15 fast header (fastmem, direct gather pipe,
VMEM window, inline FP checks) -37.5% instructions / -23% cycles; + mmio-io -38.0% / -24.5%. Measure with a fixed guest
workload: a capped wall-time window also counts the host's pacing loop and is skewed by machine load. Lessons: (1) the architecture transfers, the Sagas *hotspot* idioms mostly do not - measure per game;
(2) fastmem on a new game can fault massively on hardware registers reached through pointers (Budokai 2: 715k faults
/70 s, Sagas ~100/session): profile once with GC_FM_DIAG=1 and apply the mmio-io idiom to the faulting functions
(64 functions -> 38 faults). Precondition of the fast header: no lwarx/stwcx. in the DOL (checked by nimbus core).

## Hand-tuned SIMD needs a portable twin (C15 base core, 2026-10-23)
Seven hand-tuned Sagas functions (801AB608, 80183228, 8026E840, 802D0320, 802D5780 reverb, 802E5CE8, 802E5DBC) use
AVX2 intrinsics with no fallback, so the x86-64-v2 base core could not compile them; it now takes their pre-optimization
versions from tree-cg13 (tree-cg15/unity-base). Rule for new hand/LLM-tuned code: keep the plain (generated) version
selectable - guard intrinsics with `#if defined(__AVX2__)` / `__ARM_NEON` and fall back to the exact scalar body - so
every target (x86-64-v2 base, x86-64-v3 release, aarch64 Android later) builds from one tree.

## Per-frame GPU allocations hide in the kernel (GX copy pool, 2026-10-23)
Uncapped at 5x, one renderer thread spent ~43% of a core in kernel_init_pages / drm_clflush_page: the kernel zeroing
and flushing pages of brand-new GPU objects. Cause: Sagas makes two display copies to the same address every frame
(a 64x64 radar copy and the full frame); the EFB-copy texture cache held one texture per address, so the sizes
evicted each other and a new 30 MB texture was created every frame. Fix: a pool keyed by (address, size, kind)
(gxcore_draw.cpp g_efbCopyPool; AURORA_COPY_POOL=0 turns it off). 5x uncapped 97 -> 126 fps, 1x +6%, image identical.
How to find this class of bug on any game: `perf stat -e i915:i915_gem_object_create -p PID -- sleep 5` while
running; anything above ~0 per second in steady gameplay is churn. Then uprobe wgpuDeviceCreateTexture /
wgpuDeviceCreateBuffer with --call-graph dwarf to name the caller. AURORA_TRACE_COPY_CREATE=1 logs copy cache misses.

## Core build experiments without touching pinned sources (2026-10-23)
- **clang `-ivfsoverlay`** maps a pinned source/header path to a patched copy (`--cflags=-ivfsoverlay X.yaml`, with
  `"use-external-names": false` so relative includes still resolve from the original directory). Used for
  always_inline helpers and the lean bridge (llvm-core-20261022/c16-inline-overlay).
- **Map every copy:** build.py prepends `sources/deps/<hash>/generated.h` to each unity batch, so overlaying only the
  store's generated.h silently changed nothing (include guard). Check with `clang -E` / `-H` on a real batch line.

## Frame digests need synchronous pipelines (2026-10-23)
- Pixel digests of identical replays differed in 1 of 5479 frames on the first run of a new renderer build: draws
  are skipped while a new pipeline compiles. AURORA_SYNC_PIPELINES=1 (replay_digest.sh sets it with
  SAGAS_FRAME_DIGEST=1) makes frames deterministic.
- **Never edit a bash script that a queued/running job is executing** (bash reads scripts incrementally; a changed
  file shifts the read offset). Copy it (core_ab_build2.sh) and edit the copy.

## PGO A/B pitfalls (2026-10-23, from RingOut's docs; verified on our tree)
- Static functions' profile keys include the TU path (ours: compile_sources/opus-<sha(unity path + cpu header)>/...):
  a test core built from another tree or header silently loses their profile. A code change also changes the
  touched functions' CFG hashes, which discards their counts. So **A/B code changes with plain (non-PGO) builds on
  both arms**; retrain PGO only for the winner. (c16x-nomem's "+4.4% instructions" was this artefact.)
- Code growth can turn a "less work" change into a cycles loss: always compare cycles and .text size.

## Cool down inside the benchmark lock, not before it (2026-10-23)
Benchmarks waited for the CPU to cool (cool.sh) and only then queued on the shared heavy-job lock. With a queue, the
job ahead heats the CPU while we wait, and we start the moment it ends: 5x A/B runs began at 95-97 C ("still hot")
and the same build measured 81 and 174 fps. Take the lock first, then cool, then run (ab_renderer.sh, uncapped.sh,
gx_ipe.sh). Also keep compiles off the benchmark machine entirely (nimbus-remote: builds on a second machine).
Edit scripts that queued jobs are executing by writing a new file and renaming it over the old one (a new inode);
a running bash keeps reading the old file. Never edit them in place.

## Unique log names per benchmark invocation (2026-10-23)
uncapped.sh / ab_renderer.sh named run logs by label only (unc-c16x-base-1-1.log) and parsed fps after releasing the
benchmark lock. With several queued evaluations sharing a baseline label, the next one started writing the same log
before the previous one parsed it: missing ("?") or wrong fps (a 139 vs the real ~190). Log names now carry the
invocation's PID. Any result that shared a baseline label before this fix is suspect for its fps column.

## Concurrent core builds of the same tree race (2026-10-23)
build.py's compile_sources directory is keyed by sha256(unity path + cpu header) only, not by flags or the output name.
Two builds of the same tree and header (e.g. a plain A/B variant with extra -ivfsoverlay/-D flags, and a PGO build) share
`compile_sources/opus-<hash>/` and can delete or regenerate each other's sources mid-build ("no such file
batch_NNNN.c"). Run builds of one tree one at a time, or give a variant its own tree copy (a cheap rsync / source pass).

## Never wrap a nimbus-bench script in flock on the heavy lock (2026-10-24)
replay_digest.sh, heavy_bench.sh, thread_prof.sh, uncapped.sh and cool-then-measure scripts take
~/.claude/jobs/<job>/tmp/heavy.lock themselves (flock on their own fd). Running `flock heavy.lock replay_digest.sh ...`
holds the lock in the outer flock while the inner flock waits for it forever. That is a silent self-deadlock: the
laptop sat idle for 40 minutes with every other measurement queued behind it. Wrap only commands that do NOT lock
(cpu_ev.sh, a bare play.py run); check with `grep -n flock SCRIPT` first. Diagnosis: `lsof -t heavy.lock` (holders
and waiters) plus near-zero CPU load.

## Nimbus Lab independent review (2026-10-24)
- **A table's domain belongs to its producer.** The bridge's replacement index starts at 0x80000000, but the
  dispatcher allow table starts at 0x80003000. Reusing the former base skews allow reads by 3072 entries and can
  read beyond the latter table. Merely correcting the index exposed a direct-call semantic issue: Opus reported
  a non-exact RAM gate. *Do:* keep base/count/stride/encoding explicit, and gate newly reachable fast paths;
  a BL-only graph leaves data-dependent callbacks unresolved. A correct index is not a no-yield proof.
- **Continuation consumers must not assume a smaller capacity.** The selected bridge supports 2048 parked-fiber
  tokens; host save drain enumerated 64. Thirteen actual-source UBSan cases expose the miss at slots64/2047 in
  registers, contexts and stacks. *Do:* query the producer's current predicate for candidate live tokens.
  The proposed fix still needs a real save/load gate and pending-save latency measurement; gameplay reachability
  and corrupt saves were not observed in this review.
- **A release name is not a profile-run identity.** Reusing profiles-NAME can mix earlier IR/CS raw files into a new
  tree/header/compiler run. *Do:* keep each invocation in a fresh directory, compare each recorded replay's END
  field and RAM hash, and propagate child/trainer failure before merge/use/A-B. A printed child exit is not the
  wrapper's exit status: our frozen renderer trial printed -6 while play.py returned0. Isolated workflow patches
  and inert composition checks are in nimbus-lab/sagas-review; none was installed into the live training scripts.
- **Legacy format defaults need explicit compatibility.** The frozen NIMREC1 gate omits the later modes header;
  Sagas starts that field at0. *Do:* keep strict new-format parsing by default and request the proven legacy-zero
  behavior explicitly when checking those archives. Preserve original bytes and hashes; do not replace a valid
  reference recording with a fabricated schema-complete one.
- **A cached object is not proof of the current source.** The supplied DrawPlan object predates its current source.
  *Do:* build an unmodified control from the same pinned inputs before attributing a single-object candidate's
  result. Inspect rejected variants first: the proposed NRVO mechanism already existed in r63-nrvo-rejected;
  its historical rejection reason remains unknown. No new performance result follows from that rediscovery.

## Budokai 2 renderer and input bring-up (2026-10-24)
- **Match the physical binding contract, not the logical texture mask.** The shader and draw binder remap a lone
  logical texmap to physical texture/sampler bindings0/1. The r75 pipeline layout still used the raw mask, so
  logical slot1 generated layout2/3 and Dawn aborted. Match the actual failing shader to its exact cached key
  before attributing state. The isolated normalization survives the B2 failure; shared real-GPU gates remain pending.
- **X server key state is not controller-poll evidence.** Fifty-millisecond synthetic taps and XQueryKeymap could
  not establish what Dolphin polled. A bounded held-button screenshot shows P1:A/START/analogUp and reaches
  the menu. Native SDL additionally requires the owned window to have focus. Release keys in finally and keep
  controller/config/card/capture state private to each run. Do not turn wall-time taps into guest-time scripts blindly.
- **XFB texture dimensions do not establish physical display aspect or game FPS.** B2 selects512x224 copies;
  treating those as square pixels gives the observed640x280 title. VI geometry and display aspect are separate.
  Copy submissions, VI presents and address flips each count different events. Count selected-copy presentation
  only with explicit duplicate semantics and scene calibration; no headline FPS follows from the old HUD.

## Generic DEV-SYNC gate lessons (2026-10-24)

- **Live DEV-SYNC and rendered catch-up are separate gates.** The new record/headless replay reached END field 1200 with both checkpoints and all 3,372 visibility rows, while rendered replay timed out waiting for renderer catch-up around field 755. A correct live visibility stream and headless RAM endpoint do not establish rendered exactness. Keep the strict rendered result as FAIL until its renderer progress gate passes.
- **Late callbacks after close are not a permanent count drift or a replay pass.** The count-only diagnostic observed 3018/3020 tokens at the field755 timeout, then 3020/3020 after renderer close; an earlier two-token lag also recovered. Record this as temporary lateness, retain the timeout as failure, and do not increase deadlines or synthesize acknowledgements from the final count.
- **Append a future observation to isolate END refusal.** Removing all visibility rows makes the guest GPU busy-wait before END, so it does not isolate the END completeness check. Derive a separate fixture by preserving the valid 3,372 rows and appending exactly one future row; run only that negative case and require rejection at END. Leave the positive fixture and other negative cases byte-identical.
- **Audit failed-run pins independently after the result is sealed.** A driver may initialize `inputs_unchanged:false` before it finishes its final audit; that field alone does not prove an input changed. Preserve the original failed RESULT and run a fresh read-only pin/bundle audit, reporting its result separately rather than editing the consumed RESULT.
