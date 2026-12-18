# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Run a Sagas replay and write its RAM parity receipt (headless by default).

This records guest state and replay completion. It does not validate rendered
frames, draw plans, or visual output; those require the renderer gate.
"""

import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import re
import selectors
import signal
import shutil
import subprocess
import sys
import time


DEFAULT_HOST = Path.home() / "nimbus" / "package"
_REPLAY_END = re.compile(r"\[replay\] [^\n]+: from boot, ends at field ([0-9]+)")
_RAM = re.compile(r"\[replay\] field ([0-9]+) RAM hash ([0-9a-fA-F]{16})")
_STOPPED = re.compile(r"\[host\] stopped: emulated ([0-9.]+)s in ([0-9.]+)s")
_HEX = re.compile(r"[0-9a-fA-F]{16}\Z")
DEFAULT_MAX_LOG_BYTES = 64 * 1024 * 1024


def file_sha256(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def inspect_log(log_text):
    """Extract the advertised end field, its RAM hash, and stop evidence."""
    advertised = None
    for match in _REPLAY_END.finditer(log_text):
        advertised = int(match.group(1))
    ram_match = None
    for match in _RAM.finditer(log_text):
        ram_match = match
    stopped = None
    for match in _STOPPED.finditer(log_text):
        stopped = match
    field_text, ram_hash = (ram_match.group(1), ram_match.group(2)) if ram_match else (None, None)
    ram_field = int(field_text) if field_text is not None else None
    completed = bool(stopped and advertised is not None and ram_field == advertised and ram_hash)
    elapsed = None
    if stopped:
        elapsed = {"emulated_seconds": float(stopped.group(1)),
                   "host_seconds": float(stopped.group(2))}
    return {
        "advertised_end_field": advertised,
        "final_ram_field": ram_field,
        "final_ram_hash": ram_hash.lower() if completed else None,
        "stopped": stopped is not None,
        "completed": completed,
        "elapsed": elapsed,
    }


def assess_result(*, log_text, process_exit, timed_out, expected_ram_hash,
                  hashes, wall_seconds, reference_requested=False, hash_stable=True,
                  output_limited=False, capture_error=None, log_bytes=None,
                  max_log_bytes=DEFAULT_MAX_LOG_BYTES):
    """Build a receipt and qualification decision from replay evidence."""
    evidence = inspect_log(log_text)
    errors = []
    if timed_out:
        errors.append("replay timed out")
    if output_limited:
        errors.append(f"replay log exceeded the {max_log_bytes}-byte capture limit")
    if capture_error:
        errors.append("replay log capture failed: " + str(capture_error))
    if process_exit != 0:
        errors.append(f"replay process exit was {process_exit}")
    if evidence["advertised_end_field"] is None:
        errors.append("replay advertised ending field is missing")
    if evidence["final_ram_field"] is None:
        errors.append("final RAM hash is missing")
    elif (evidence["advertised_end_field"] is not None and
          evidence["final_ram_field"] != evidence["advertised_end_field"]):
        errors.append("final RAM hash field does not match advertised ending field")
    if not evidence["stopped"]:
        errors.append("host stopped marker is missing")
    if not evidence["completed"]:
        errors.append("replay did not complete at its advertised ending field")
    if reference_requested and expected_ram_hash is not None:
        errors.append("reference recording cannot be combined with an expected RAM hash")
    if not reference_requested and expected_ram_hash is None:
        errors.append("no expected RAM hash was supplied")
    if (expected_ram_hash is not None and evidence["final_ram_hash"] is not None and
            evidence["final_ram_hash"] != expected_ram_hash.lower()):
        errors.append("final RAM hash does not match expected RAM hash")
    if not hash_stable:
        errors.append("pinned input bytes changed during replay: " + ", ".join(hashes))

    capture_aborted = bool(timed_out or output_limited or capture_error)
    completed = (not capture_aborted and process_exit == 0 and evidence["completed"] and
                 hash_stable and not (reference_requested and expected_ram_hash is not None))
    reference_recorded = bool(reference_requested and completed)
    qualified = bool(not reference_requested and completed and expected_ram_hash is not None and
                     evidence["final_ram_hash"] == expected_ram_hash.lower())
    return {
        "schema": 1,
        "gate": "headless-game-ram",
        "scope": "headless guest RAM and replay completion only; no renderer, draw-plan, or visual verification",
        "process_exit": process_exit,
        "timed_out": timed_out,
        "output_limited": output_limited,
        "capture_error": capture_error,
        "capture_aborted": capture_aborted,
        "log_bytes": log_bytes,
        "max_log_bytes": max_log_bytes,
        "wall_seconds": wall_seconds,
        "hashes": hashes,
        **evidence,
        "expected_ram_hash": expected_ram_hash,
        "reference_recorded": reference_recorded,
        "completed": completed,
        "qualified": qualified,
        "errors": errors,
        "pass": qualified,
    }


def _signal_process_group(process, sig):
    """Signal only the session/process group created for this child."""
    if os.name == "posix":
        try:
            os.killpg(process.pid, sig)
        except ProcessLookupError:
            pass
    elif sig == signal.SIGTERM:
        process.terminate()
    else:
        process.kill()


def _stop_process_group(process):
    _signal_process_group(process, signal.SIGTERM)
    # Leave the direct child unreaped during the grace interval so its private
    # process-group ID cannot be recycled before the group-wide hard kill.
    time.sleep(0.5)
    _signal_process_group(process, signal.SIGKILL)
    process.wait()


def _child_exited_without_reaping(process):
    """Observe exit while retaining the child PID until group cleanup is done."""
    if os.name == "posix" and hasattr(os, "waitid") and hasattr(os, "WNOWAIT"):
        status = os.waitid(os.P_PID, process.pid, os.WEXITED | os.WNOHANG | os.WNOWAIT)
        return bool(status and status.si_pid)
    return process.poll() is not None


def capture_process(command, *, cwd, env, log_file, timeout,
                    max_log_bytes=DEFAULT_MAX_LOG_BYTES):
    """Stream combined stdout/stderr to a hard byte limit and deadline.

    The child starts in its own session so aborts can stop its subprocess tree
    without affecting unrelated processes. The log always stays bounded.
    """
    if type(max_log_bytes) is not int or max_log_bytes <= 0:
        raise ValueError("max log bytes must be a positive integer")
    if not math.isfinite(timeout) or timeout <= 0:
        raise ValueError("timeout must be a finite positive number")
    started = time.monotonic()
    try:
        process = subprocess.Popen(command, cwd=cwd, env=env, stdout=subprocess.PIPE,
                                   stderr=subprocess.STDOUT, start_new_session=True,
                                   bufsize=0)
    except OSError as error:
        return {"process_exit": None, "timed_out": False, "output_limited": False,
                "capture_error": f"could not start replay: {error}", "log_bytes": 0}

    selector = selectors.DefaultSelector()
    assert process.stdout is not None
    eof = False
    written = 0
    timed_out = False
    output_limited = False
    capture_error = None
    deadline = started + timeout
    try:
        selector.register(process.stdout, selectors.EVENT_READ)
        while not (eof and _child_exited_without_reaping(process)):
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                timed_out = True
                capture_error = f"timeout after {timeout:g} seconds"
                break
            events = selector.select(min(remaining, 0.1))
            for key, _ in events:
                allowance = max_log_bytes - written
                # Read one extra byte at the boundary to distinguish an exact
                # limit-sized successful log from a truncated one.
                chunk = os.read(key.fd, min(65536, allowance + 1))
                if not chunk:
                    selector.unregister(key.fileobj)
                    eof = True
                    continue
                keep = min(len(chunk), allowance)
                if keep:
                    log_file.write(chunk[:keep])
                    written += keep
                if len(chunk) > keep:
                    output_limited = True
                    capture_error = f"output exceeded {max_log_bytes} bytes"
                    break
            if output_limited:
                break
    except OSError as error:
        capture_error = f"stdout capture failed: {error}"
    finally:
        selector.close()
        if timed_out or output_limited or capture_error:
            _stop_process_group(process)
        else:
            process.wait()
        process.stdout.close()
    return {"process_exit": process.returncode, "timed_out": timed_out,
            "output_limited": output_limited, "capture_error": capture_error,
            "log_bytes": written}


def _hash_file(path):
    resolved = Path(path).expanduser().resolve(strict=True)
    if not resolved.is_file():
        raise ValueError(f"expected a file: {resolved}")
    return resolved, file_sha256(resolved)


def recording_card_input(recording):
    """Read only a bounded genuine NIMREC header, matching owned rp_open paths.

    The host concatenates recording-dir + '/' + card text; it does not treat
    'none' or absolute paths specially. Reject those ambiguous spellings.
    Non-NIMREC synthetic fixtures are left to the actual replay host to reject.
    """
    recording = Path(recording)
    with recording.open('rb') as source:
        first = source.readline(1400)
        if first != b'NIMREC 1\n':
            if first.startswith(b'NIMREC'):
                raise ValueError('malformed or unsupported NIMREC header')
            return None
        total = len(first)
        card = None
        while total < 65536:
            line = source.readline(min(1400, 65536 - total))
            total += len(line)
            if not line or len(line) >= 1400 or not line.endswith(b'\n') or b'\x00' in line or b'\r' in line:
                raise ValueError('malformed, oversized, or unterminated NIMREC header')
            if line.startswith(b'---'):
                if line != b'---\n' or card is None:
                    raise ValueError('NIMREC header needs one card and an exact delimiter')
                path_text = str(recording.parent) + '/' + card
                if len(os.fsencode(recording)) >= 1200 or len(os.fsencode(path_text)) >= 1400:
                    raise ValueError('NIMREC path exceeds owned host parser bounds')
                return Path(path_text)
            if line.startswith(b'NIMREC'):
                raise ValueError('duplicate NIMREC header signature')
            if line.startswith(b'card') and (line[4:5] in (b'', b'\n', b'\t', b' ')):
                if not line.startswith(b'card ') or card is not None:
                    raise ValueError('malformed or duplicate NIMREC card entry')
                try:
                    card = line[5:-1].decode('utf-8')
                except UnicodeDecodeError as error:
                    raise ValueError('NIMREC card path is not UTF-8') from error
                if not card or card != card.strip() or card == 'none' or card.startswith('/'):
                    raise ValueError('NIMREC card must name a relative sidecar file')
        raise ValueError('NIMREC header exceeds 64 KiB')


def resolve_host_runner(host_root, env):
    """Match owned run.sh: Nimbus override, old override, new binary, old binary."""
    host_root = Path(host_root)
    selected = env.get('NIMBUS_HOST_BIN') or env.get('SAGAS_HOST_BIN')
    if selected:
        if '/' not in selected:
            # run.sh has already changed to host_root when exec searches PATH.
            search = []
            for directory in env.get('PATH', os.defpath).split(os.pathsep):
                directory = Path(directory or '.')
                search.append(str(directory if directory.is_absolute() else host_root / directory))
            found = shutil.which(selected, path=os.pathsep.join(search))
            if found is None:
                raise FileNotFoundError('selected host command is not on PATH: ' + selected)
            runner = Path(found)
        else:
            runner = Path(selected).expanduser()
            if not runner.is_absolute():
                runner = host_root / runner
    else:
        nimbus = host_root / 'nimbus-host'
        runner = nimbus if os.access(nimbus, os.X_OK) else host_root / 'sagas-host'
    return runner.resolve(strict=True)


def run(args):
    host_root = Path(args.host_root).expanduser().resolve(strict=True)
    core, core_hash = _hash_file(args.core)
    recording, recording_hash = _hash_file(args.recording)
    card_input = recording_card_input(recording)
    card = None
    if card_input is not None:
        card, card_hash = _hash_file(card_input)
    run_script, run_script_hash = _hash_file(host_root / "run.sh")
    env = os.environ.copy()
    host_runner, runner_hash = _hash_file(resolve_host_runner(host_root, env))
    # Pin the resolved, hashed executable through run.sh's highest-priority
    # override. Retargeting a compatibility symlink cannot change the runner.
    env['NIMBUS_HOST_BIN'] = str(host_runner)
    profile = None
    if getattr(args, 'profile', None) is not None:
        profile, profile_hash = _hash_file(args.profile)
        env['NIMBUS_PROFILE'] = str(profile)
    renderer = None
    if getattr(args, 'graphics', None) is not None:
        renderer, renderer_hash = _hash_file(args.graphics)
    iso = None
    if getattr(args, 'iso', None) is not None:
        iso, iso_hash = _hash_file(args.iso)

    if args.record_reference and args.hybrid != "off":
        raise ValueError("--record-reference requires --hybrid off to capture a HY_DISABLE=all baseline")
    expected_ram_hash = args.expected_ram.lower() if args.expected_ram else None
    env["SAGAS_MODULE"] = str(core)
    if args.record_reference or args.hybrid == "off":
        env["HY_DISABLE"] = "all"
    else:
        env.pop("HY_DISABLE", None)

    output = Path(args.out).expanduser().resolve()
    output.mkdir(parents=True, exist_ok=True)
    log_path = output / "run.log"
    receipt_path = output / "receipt.json"
    command = [str(run_script), "--uncapped", "--replay", str(recording)]
    if renderer is not None:
        command.extend(['--graphics', str(renderer)])
    if iso is not None:
        # Owned run.sh supplies a default --iso before forwarding arguments;
        # owned host parsing uses the last --iso value.
        command.extend(['--iso', str(iso)])
    started = time.monotonic()
    max_log_bytes = getattr(args, "max_log_bytes", DEFAULT_MAX_LOG_BYTES)
    with log_path.open("wb") as log_file:
        capture = capture_process(command, cwd=host_root, env=env, log_file=log_file,
                                  timeout=args.timeout, max_log_bytes=max_log_bytes)
    wall_seconds = time.monotonic() - started
    # The required protocol markers are ASCII. Ignoring non-ASCII bytes avoids
    # expanding a bounded binary-corrupt log into a much larger Unicode string.
    log_text = log_path.read_text(encoding="ascii", errors="ignore")

    hashes = {
        "core": {"path": str(core), "sha256": core_hash},
        "recording": {"path": str(recording), "sha256": recording_hash},
        "host_runner": {"path": str(host_runner), "sha256": runner_hash},
        "run_script": {"path": str(run_script), "sha256": run_script_hash},
    }
    if profile is not None:
        hashes['profile'] = {'path': str(profile), 'sha256': profile_hash}
    if renderer is not None:
        hashes['renderer'] = {'path': str(renderer), 'sha256': renderer_hash}
    if iso is not None:
        hashes['iso'] = {'path': str(iso), 'sha256': iso_hash}
    if card is not None:
        hashes['recording_card'] = {'path': str(card), 'sha256': card_hash}
    try:
        hash_stable = (file_sha256(core) == core_hash and
                       file_sha256(recording) == recording_hash and
                       file_sha256(host_runner) == runner_hash and
                       file_sha256(run_script) == run_script_hash and
                       (profile is None or file_sha256(profile) == profile_hash) and
                       (renderer is None or file_sha256(renderer) == renderer_hash) and
                       (iso is None or file_sha256(iso) == iso_hash) and
                       (card is None or (card_input.resolve(strict=True) == card and file_sha256(card) == card_hash)))
    except OSError:
        hash_stable = False
    receipt = assess_result(
        log_text=log_text, process_exit=capture["process_exit"], timed_out=capture["timed_out"],
        expected_ram_hash=expected_ram_hash, hashes=hashes, wall_seconds=wall_seconds,
        reference_requested=args.record_reference, hash_stable=hash_stable,
        output_limited=capture["output_limited"], capture_error=capture["capture_error"],
        log_bytes=capture["log_bytes"], max_log_bytes=max_log_bytes)
    if renderer is not None:
        receipt['gate'] = 'game-ram'
        receipt['scope'] = ('guest RAM and replay completion only; graphics backend requested; '
                            'no renderer-loading, draw-plan, pixel, or visual verification')
        receipt['graphics_requested'] = True
    receipt["command"] = command
    receipt["hybrid"] = "off" if args.record_reference else args.hybrid
    receipt["log_path"] = str(log_path)
    receipt_path.write_text(json.dumps(receipt, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({"pass": receipt["pass"], "reference_recorded": receipt["reference_recorded"],
                      "receipt": str(receipt_path), "log": str(log_path)}))
    if args.record_reference:
        return 0 if receipt["reference_recorded"] else 1
    return 0 if receipt["pass"] else 1


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core", required=True, help="core shared object to run")
    parser.add_argument("--recording", required=True, help="recording to replay")
    parser.add_argument("--out", required=True, help="output directory for receipt.json and full run.log")
    parser.add_argument("--hybrid", required=True, choices=("on", "off"))
    expected = parser.add_mutually_exclusive_group(required=False)
    expected.add_argument("--expected-ram", help="expected 16-digit host RAM hash")
    expected.add_argument("--record-reference", action="store_true",
                          help="record a new HY_DISABLE=all baseline without qualifying a pass")
    parser.add_argument("--timeout", type=float, default=600.0)
    parser.add_argument("--max-log-bytes", type=int, default=DEFAULT_MAX_LOG_BYTES,
                        help="maximum combined stdout/stderr bytes retained (default: 64 MiB)")
    parser.add_argument("--host-root", default=str(DEFAULT_HOST), help="standalone host directory")
    parser.add_argument("--profile", help="pin this resolved host profile and record its before/after SHA-256")
    parser.add_argument("--graphics", help="request this pinned graphics backend; qualify only guest RAM and replay completion")
    parser.add_argument("--iso", help="pin this disc image and override run.sh's default with a final --iso argument")
    args = parser.parse_args(argv)
    if args.expected_ram and not _HEX.fullmatch(args.expected_ram):
        parser.error("--expected-ram must be a 16-digit hexadecimal host RAM hash")
    if not args.record_reference and not args.expected_ram:
        parser.error("provide --expected-ram or --record-reference")
    if not math.isfinite(args.timeout) or args.timeout <= 0:
        parser.error("--timeout must be finite and positive")
    if args.max_log_bytes <= 0:
        parser.error("--max-log-bytes must be positive")
    try:
        return run(args)
    except (OSError, ValueError, json.JSONDecodeError) as exc:
        print(f"game_gate: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
