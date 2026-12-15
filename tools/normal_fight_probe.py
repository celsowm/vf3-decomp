#!/usr/bin/env python3
"""Capture a single controller input in a cold Dreamcast Normal Mode match."""

import argparse
import csv
from pathlib import Path
import subprocess
import sys

from flycast_capture import ROOT


BASE = Path(__file__).with_name("vf3_normal_fight_polls.txt")
REFERENCE = ROOT / "tools" / "emu" / "flycast-ref-build" / "flycast.exe"
ROUTES = {
    "akira": (0, 1900, 825, "985 995 4\n"),
    "wolf": (7, 2020, 875, "920 925 80\n976 981 80\n1032 1037 80\n1100 1105 4\n"),
}
MASKS = {"neutral": 0, "punch": 0x400, "kick": 0x200, "throw": 0x404, "guard": 4}
STATE = ("game_frame", "identity", "motion", "motion_frame", "health", "x_bits", "y_bits", "z_bits")


def samples(path, first, last):
    with (path / "arcade_polls.csv").open(newline="") as source:
        return {
            (int(row["poll"]), int(row["actor"])): row
            for row in csv.DictReader(source)
            if row["scene"] == "7" and row["substate"] == "9"
            and first <= int(row["poll"]) < last
        }


def compare(path, neutral, kind, press):
    rows, baseline = (samples(p, press - 12, press + 150) for p in (path, neutral))
    before = [(poll, actor) for poll, actor in rows if poll < press]
    if not before or any(
        key not in baseline or any(rows[key][k] != baseline[key][k] for k in STATE)
        for key in before
    ):
        raise ValueError("the input and neutral runs diverged before the pulse")
    if int(rows[press, 0]["identity"]) != kind:
        raise ValueError("the capture selected a different fighter")
    previous = {}
    for (poll, actor), row in rows.items():
        motion, health = int(row["motion"]), int(row["health"])
        if (motion, health) == previous.get(actor):
            continue
        previous[actor] = motion, health
        print(f"poll {poll}, game frame {row['game_frame']}, actor {actor}, "
              f"motion 0x{motion:03x} frame {row['motion_frame']}, life {health}")
    changed = next((poll for (poll, actor), row in rows.items() if poll >= press
                    and (poll, actor) in baseline
                    and row["motion"] != baseline[poll, actor]["motion"]), None)
    print(f"First motion different from neutral: {changed}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fighter", choices=ROUTES)
    parser.add_argument("button", choices=MASKS)
    parser.add_argument("out", type=Path, help="capture directory")
    parser.add_argument("--emulator", type=Path, default=REFERENCE)
    parser.add_argument("--poll", type=int, help="override the first poll of the pulse")
    parser.add_argument("--hold", type=int, default=5, help="pulse length in port A polls")
    parser.add_argument("--timeout", type=int, default=40)
    parser.add_argument("--compare", type=Path, help="neutral capture for the same fighter")
    parser.add_argument("--reuse", action="store_true", help="read the existing capture")
    args = parser.parse_args()
    if args.hold < 1:
        parser.error("--hold must be positive")
    kind, press, frame, route = ROUTES[args.fighter]
    if args.poll is not None:
        press = args.poll
    if not args.reuse:
        pad = args.out.with_suffix(".pad")
        pad.parent.mkdir(parents=True, exist_ok=True)
        pad.write_text(BASE.read_text(encoding="ascii") + route +
                       f"{press} {press + args.hold} {MASKS[args.button]:x}\n", encoding="ascii")
        subprocess.run([
            sys.executable, str(BASE.with_name("flycast_capture.py")),
            "--emulator", str(args.emulator), "--hle-bios", "--arcade-trace",
            "--arcade-pad", str(pad), "--reference-title", "--reference-ta-word", "0xdeadbeef",
            "--reference-frame", str(frame), "--timeout", str(args.timeout), "--out", str(args.out),
        ], check=True)
    if args.compare:
        compare(args.out, args.compare, kind, press)


if __name__ == "__main__":
    main()
