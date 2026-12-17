#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Lift driver: discover main (+ overlays) -> emit C -> qualification sidecar -> optional split into TUs.

  lift.py --main EBOOT.decrypted.bin --imports-tsv IMPORTS.tsv [--iso ISO --overlays-tsv OVERLAYS.tsv] --out DIR
          [--trap-candidates] [--tus N]
  lift.py --test-elf prog.elf --entry 0x... --out DIR          (synthetic test programs)

Outputs in DIR: lifted.c (combined), discovery-<image>.json, lift-report.json, lifted.c.qualification.json,
unsupported.json (always written; non-empty => exit 1 and no lifted.c), split/ (with --tus).
Deterministic: sorted everything, no timestamps.
"""
import argparse
import hashlib
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import discover  # noqa: E402
import emit  # noqa: E402
import image as imagemod  # noqa: E402



HEX8 = set("0123456789abcdefABCDEF")


def _region_key(img):
    keys = {img.name}
    if img.module_id == 0:
        keys |= {"main", "F"}
    else:
        off = img.meta.get("packfile_offset", 0)
        keys |= {"ov_%08x" % off, "ov%d" % (img.module_id - 1), "overlay:%d" % (img.module_id - 1)}
    return keys


def load_seeds(path, images):
    """Seeds TSV -> {image name: [(addr, kind)]}.  Columns: address, region, kind, note (header/comments start with
    '#').  The host's relift format (region, address, note) is accepted too (detected by which column is hex).
    Region: main | <image name, e.g. ov53b000> | ov_<packfile offset 8 hex> | ov<id> | overlay:<id>.
    Unknown regions are an error (a typo must not silently drop a seed)."""
    out = {}
    keymap = {}
    for img in images:
        for k in _region_key(img):
            keymap[k] = img.name
    for n, line in enumerate(open(path), 1):
        if not line.strip() or line.startswith("#"):
            continue
        f = line.rstrip("\n").split("\t")
        if len(f[0]) == 8 and set(f[0]) <= HEX8:
            addr, region = int(f[0], 16), f[1]
            kind = f[2] if len(f) > 2 and f[2] else "seed"
        else:
            region, addr = f[0], int(f[1], 16)
            kind = "host-missing-entry"
        if region not in keymap:
            raise SystemExit("%s:%d: unknown region %r" % (path, n, region))
        out.setdefault(keymap[region], []).append((addr, "seed-" + kind))
    return out


def lift(main_img, overlay_imgs, log, weak=True, gaps=True, seeds=None):
    seeds = seeds or {}
    md = discover.Discovery(main_img, weak=weak, gaps=gaps, log=log).run(
        discover.strong_seeds(main_img) + sorted(seeds.get(main_img.name, [])))
    ods = []
    for oi in overlay_imgs:
        oi.stubs = main_img.stubs
        ods.append(discover.Discovery(oi, weak=weak, gaps=False, log=log))
    # main -> overlay-region static calls/jumps seed every overlay where the target validates as code
    changed = True
    rounds = 0
    seeded = set()
    while changed and rounds < 20:
        changed = False
        rounds += 1
        targets = sorted(set(t for f in md.functions.values() for (_a, t, k) in f.ext_jumps
                             if k in ("call-overlay-region", "overlay-region")))
        for od in ods:
            for t in targets:
                if (od.img.module_id, t) in seeded:
                    continue
                seeded.add((od.img.module_id, t))
                od._try_weak(t, "main-call")
        for od in ods:
            if not getattr(od, "_ran", False):
                od.run(sorted(seeds.get(od.img.name, [])))
                od._ran = True
            else:
                od.finish()
        # overlay -> main text: those targets must be main entries
        for od in ods:
            for f in list(od.functions.values()):
                for (_a, t, k) in f.ext_jumps:
                    if main_img.in_code(t) and t not in md.functions:
                        if md.add_external_seed(t, "overlay-call"):
                            changed = True
        md.finish()
    for od in ods:
        od.finish()
    return md, ods


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--main")
    ap.add_argument("--imports-tsv")
    ap.add_argument("--iso")
    ap.add_argument("--overlays-tsv")
    ap.add_argument("--overlay-archive", help="external MWo3 AFS (with --overlays-tsv intake manifest)")
    ap.add_argument("--test-elf")
    ap.add_argument("--entry", type=lambda v: int(v, 0))
    ap.add_argument("--out", required=True)
    ap.add_argument("--trap-candidates", action="store_true")
    ap.add_argument("--no-weak", action="store_true")
    ap.add_argument("--no-vfpu-inline", action="store_true", help="call runtime helpers for lv/sv/mfvc/mtvc (tests)")
    ap.add_argument("--no-reg-cache", action="store_true", help="GPRs live only in the ctx (A/B measurements)")
    ap.add_argument("--stream-emit", action="store_true", help="write identical C through a disk spool (many-bank cores)")
    ap.add_argument("--seeds", action="append", default=[],
                    help="strong seeds TSV (address, region, kind, note); repeatable. Game file: seeds/<GAME_ID>.tsv (games.py)")
    ap.add_argument("--seeds-only", action="store_true",
                    help="dry run: load the images and the --seeds files, validate every region, print the resolved seed list and its count, exit before discovery (no output written)")
    ap.add_argument("--tus", type=int, default=0)
    choice = ap.add_mutually_exclusive_group()
    choice.add_argument("--game-id", help="legacy built-in game profile")
    choice.add_argument("--profile", help="standalone data-only PSP JSON profile")
    a = ap.parse_args()
    if a.profile and a.test_elf:
        ap.error("--profile requires a real --main executable")
    if not a.test_elf and not a.main:
        ap.error("missing --main")
    if a.tus < 0:
        ap.error("--tus must be nonnegative")
    if not a.seeds_only:
        os.makedirs(a.out, exist_ok=True)
    t0 = time.time()
    logf = open(os.path.join(a.out, "lift.log"), "w") if not a.seeds_only else open(os.devnull, "w")

    def log(m):
        logf.write(m + "\n")
        logf.flush()
        print(m, file=sys.stderr)

    if a.test_elf:
        mi = imagemod.load_test_elf(a.test_elf, a.entry)
        mi.overlay_region = None
        ovs = []
        region = (0, 0)
        gid = "TEST"
    else:
        if a.profile:
            from psp_profile import load
            gc = load(a.profile)
            gid = gc['id']
        else:
            import games
            gid = a.game_id or games.DEFAULT_ID
            gc = games.get(gid)
        region = gc["overlay_region"] or (0, 0)
        mi = imagemod.load_main(a.main, overlay_region=gc["overlay_region"], imports_tsv=a.imports_tsv)
        if mi.meta.get("elf_type") != 2:
            raise SystemExit("%s: ELF type %#x: give a fixed-address image (relocate a PRX with prx_reloc.py --base %#x)"
                             % (a.main, mi.meta.get("elf_type"), gc["prx_base"] or 0x08804000))
        if a.profile and bool(a.overlays_tsv) != bool(gc["overlay_region"]):
            raise SystemExit("an overlay region and its overlay table must be supplied together")
        if a.profile and gc.get("overlay_format") == "pack" and a.overlays_tsv and not a.iso:
            raise SystemExit("packed overlays require --iso")
        if a.overlays_tsv and gc.get("overlay_format") != "mwo3" and gc.get("pack_extent") is None:
            raise SystemExit("%s has no overlay container (games.py); drop --overlays-tsv" % gid)
        if gc.get("overlay_format") == "mwo3":
            if not a.overlay_archive or not a.overlays_tsv:
                raise SystemExit("%s requires --overlay-archive and --overlays-tsv (all fixed banks)" % gid)
            ovs = imagemod.load_mwo_overlays(a.overlay_archive, a.overlays_tsv,
                                           gc["overlay_bank_bytes"], gc["overlay_members"])
            for oi in ovs:
                oi.overlay_region = gc["overlay_region"]
        else:
            ovs = imagemod.load_overlays(a.iso, a.overlays_tsv, pack_extent=gc["pack_extent"]) if a.iso and a.overlays_tsv else []
    seeds = {}
    for sp in a.seeds:
        for k, v in load_seeds(sp, [mi] + ovs).items():
            seeds.setdefault(k, []).extend(v)
    for k in sorted(seeds):
        log("seeds %s: %s" % (k, " ".join("%08x(%s)" % x for x in sorted(seeds[k]))))
    if a.seeds_only:
        n = sum(len(v) for v in seeds.values())
        for k in sorted(seeds):
            for ad, kd in sorted(seeds[k]):
                print("seed %-10s %08x %s" % (k, ad, kd))
        print("seeds-only: %d seed(s) in %d image(s) from %d file(s): %s" % (n, len(seeds), len(a.seeds), " ".join(a.seeds)))
        return
    md, ods = lift(mi, ovs, log, weak=not a.no_weak, gaps=not a.test_elf, seeds=seeds)
    for d in [md] + ods:
        with open(os.path.join(a.out, "discovery-%s.json" % d.img.name), "w") as fh:
            json.dump(d.to_json(), fh, indent=1, sort_keys=True)
            fh.write("\n")
        log("discovery %s: %s" % (d.img.name, json.dumps(d.summary(), sort_keys=True)))
    t1 = time.time()
    emit.REG_CACHE[0] = not a.no_reg_cache
    em = emit.Emitter([(mi, md)] + [(o, d) for o, d in zip(ovs, ods)], trap_candidates=a.trap_candidates,
                      game_id=gid, overlay_region=region, inline_vfpu=not a.no_vfpu_inline,
                      fpu_policy="native" if a.test_elf else gc.get("fpu_policy", "native"))
    outc = os.path.join(a.out, "lifted.c")
    text, report = em.build(mi.sha256, output_path=outc + '.tmp' if a.stream_emit else None)
    with open(os.path.join(a.out, "unsupported.json"), "w") as fh:
        json.dump(em.errors, fh, indent=1, sort_keys=True)
        fh.write("\n")
    if text is None:
        for p in (outc, outc + ".qualification.json"):
            if os.path.exists(p):
                os.unlink(p)
        log("FATAL: %d unsupported instructions in reached code; first: %s" % (
            len(em.errors), json.dumps(em.errors[:5])))
        sys.exit(1)
    if not a.stream_emit:
        with open(outc + ".tmp", "w") as fh:
            fh.write(text)
    os.replace(outc + ".tmp", outc)
    with open(outc, 'rb') as fh:
        c_sha256 = hashlib.file_digest(fh, 'sha256').hexdigest()
    inputs = {"image_sha256": mi.sha256, "overlays": {o.name: o.sha256 for o in ovs},
              "lifted_c_sha256": c_sha256}
    with open(outc + ".qualification.json", "w") as fh:
        json.dump(emit.qualification(em, report, inputs), fh, indent=2, sort_keys=True)
        fh.write("\n")
    report["discover_seconds"] = round(t1 - t0, 2)
    report["emit_seconds"] = round(time.time() - t1, 2)
    report["lifted_c_bytes"] = os.path.getsize(outc)
    report["discovery"] = {d.img.name: d.summary() for d in [md] + ods}
    with open(os.path.join(a.out, "lift-report.json"), "w") as fh:
        json.dump(report, fh, indent=1, sort_keys=True)
        fh.write("\n")
    log("emitted %s: %d bytes, %d functions, %d instructions, %d trap candidates" % (
        outc, report['lifted_c_bytes'], report["counts"]["functions"], report["counts"]["instructions"], report["trap_candidates"]))
    if a.tus:
        # Discovery and generated bodies must not coexist with the splitter's
        # combined-source view on an 8-GiB build machine.
        del em, md, ods, mi, ovs, text
        import gc
        gc.collect()
        import split_tu
        split_tu.split(outc, os.path.join(a.out, "split"), a.tus)


if __name__ == "__main__":
    main()
