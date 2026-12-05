#!/usr/bin/env python3
"""Capture and compare native/readable display ticks from retained states."""
import argparse
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_STATES = ROOT / "extract/analysis/front_to_fight_capture_20261107_v1/data"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("states", nargs="*", type=Path,
                        default=[DEFAULT_STATES / f"vf3_{n}.state" for n in (5, 6, 8, 12, 13)])
    parser.add_argument("--frames", type=int, default=300)
    parser.add_argument("--name", default="display_tick_campaign")
    parser.add_argument("--kind", choices=("tick", "display", "m2", "m3"), default="tick")
    parser.add_argument("--timeout", type=int, default=600)
    parser.add_argument("--replay-only", action="store_true")
    args = parser.parse_args()
    failed = False
    entry, exitpc, exitsp, replay, pairs, replay_flag = {
        "tick": ("0x8c09616a", "0x8c0961a0", "-4", "vf3nativetickdisplayab.exe", "1", ""),
        "display": ("0x8c048260", "0x8c048596", "0", "vf3nativedisplayreal.exe", "3", ""),
        "m2": ("0x8c049080", "0x8c04910a", "-4", "vf3nativepolyclipreal.exe", "3", "--m2"),
        "m3": ("0x8c0499e0", "0x8c049a36", "-4", "vf3nativepolyclipreal.exe", "3", "--m3"),
    }[args.kind]
    for state in args.states:
        trace = ROOT / "extract/analysis" / f"golden_{args.name}_{state.stem}.bin"
        if not args.replay_only:
            before = trace.stat().st_mtime_ns if trace.exists() else None
            cmd = [sys.executable, str(ROOT / "tools/tick_capture.py"), entry,
                   "--state", str(state), "--frames", str(args.frames), "--pairs", pairs,
                   "--name", args.name, "--exitpc", exitpc, "--exitsp", exitsp,
                   "--timeout", str(args.timeout)]
            if subprocess.run(cmd, cwd=ROOT).returncode:
                print(f"{state}: capture failed", flush=True)
                failed = True
                continue
            if not trace.is_file() or trace.stat().st_mtime_ns == before:
                print(f"{state}: capture was not refreshed", flush=True)
                failed = True
                continue
        if not trace.is_file():
            print(f"{state}: no capture at {trace}", flush=True)
            failed = True
            continue
        size = trace.stat().st_size
        if size < 32 * 1024 * 1024:
            print(f"{state}: no full-RAM entry snapshot ({size} bytes)", flush=True)
            failed = True
            continue
        if size < 64 * 1024 * 1024:
            print(f"{state}: entry only; the recorded exit is missing", flush=True)
        print(f"{state}: comparing {trace}", flush=True)
        replay_cmd = [str(ROOT / "build" / replay), str(trace)]
        if replay_flag:
            replay_cmd.append(replay_flag)
        if subprocess.run(replay_cmd, cwd=ROOT).returncode:
            failed = True
    return int(failed)


if __name__ == "__main__":
    raise SystemExit(main())
