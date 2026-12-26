#!/usr/bin/env python3
"""Capture the fight-start snapshot of each fighter for vf3port.

vf3port runs the retail fight engine from a snapshot of main RAM that already
holds the two fighters.  This boots the retail game in the reference emulator
once per matchup, walks the character select with the d-pad, pokes the first
entry of the arcade ladder so the game itself loads the wanted opponent, keeps
the RAM at the 786th scheduler tick and checks which two fighters it holds.

    python tools/engine_snapshots.py               # all 12 x 13 matchups
    python tools/engine_snapshots.py Jacky Lion    # some fighters
    python tools/engine_snapshots.py --opponent Dural

Needs the reference emulator (tools/emu, with
docs/re/patches/arcade_poke.patch) and the disc.  Writes
extract/analysis/enginesnap/kindPP_vsOO.bin (player, opponent), about 32 MB
each.  The files hold game content: they stay local.
"""
import argparse
import os
import struct
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from snapshot_info import ACTOR_POINTERS, RAM_BASE, load_ram

ROOT = Path(__file__).resolve().parent.parent
EMULATOR = ROOT / "tools/emu/flycast-ref-build/flycast.exe"
PAD = ROOT / "tools/vf3_engine_start.pad"
ANALYSIS = ROOT / "extract/analysis"
OUT = ANALYSIS / "enginesnap"
CONFIRM = "985 995 4"  # the A press that confirms the fighter
RIGHT, DOWN = "80", "20"
# The arcade ladder is 12 kind bytes at 0x0C29BCC4 + 0x41F; fight number one
# takes the first.  Keeping that byte at the wanted kind makes the game itself
# load the opponent, its moves and its arena.
LADDER_FIRST = 0x0C29C0E3
POKE_FROM = 600
DURAL = 9
# name: (kind, the presses before the confirm).  From where the cursor starts,
# the select's top row is Akira, Pai, Lau, Wolf, Jeffry, Kage; under it are
# Sarah, Jacky, Shun, Lion, Aoi and Taka-Arashi.
TOP = ("Akira", "Pai", "Lau", "Wolf", "Jeffry", "Kage")
BOTTOM = ("Sarah", "Jacky", "Shun", "Lion", "Aoi", "Taka")
KINDS = {"Akira": 0, "Jacky": 1, "Sarah": 2, "Kage": 3, "Lau": 4, "Jeffry": 5,
         "Pai": 6, "Wolf": 7, "Shun": 8, "Lion": 10, "Aoi": 11, "Taka": 12}


def presses(name):
    if name in TOP:
        return [RIGHT] * TOP.index(name)
    return [DOWN] + [RIGHT] * BOTTOM.index(name)


def fighter_kinds(ram):
    kinds = []
    for side in range(2):
        actor = struct.unpack_from("<I", ram, ACTOR_POINTERS + 4 * side - RAM_BASE)[0]
        offset = (actor & 0x1FFFFFFF) - RAM_BASE + 0x61
        kinds.append(ram[offset] if 0 <= offset < len(ram) else None)
    return kinds


def target(kind, opponent):
    return OUT / ("kind%02d_vs%02d.bin" % (kind, opponent))


def capture(pair):
    """One boot; returns an error message, or None once the snapshot is in place."""
    name, opponent = pair
    kind = KINDS[name]
    lines = [line for line in PAD.read_text().splitlines() if line.strip()]
    at = lines.index(CONFIRM)
    lines[at:at] = ["%d %d %s" % (900 + 14 * i, 904 + 14 * i, mask)
                    for i, mask in enumerate(presses(name))]
    with tempfile.TemporaryDirectory(prefix="enginesnap-run-", dir=ANALYSIS,
                                     ignore_cleanup_errors=True) as work:
        pad = Path(work) / "pad.txt"
        pad.write_text("\n".join(lines) + "\n", newline="\n")
        run = Path(work) / "run"
        done = subprocess.run(
            [sys.executable, str(ROOT / "tools/flycast_capture.py"),
             "--emulator", str(EMULATOR), "--hle-bios", "--arcade-trace",
             "--arcade-pad", str(pad), "--reference-frame", "2600",
             "--arcade-poke", "%d:%#x:%d" % (POKE_FROM, LADDER_FIRST, opponent),
             "--reference-state-pc-series", "0x8c09616a:1:785",
             "--reference-state-limit", "1", "--out", str(run), "--timeout", "380"],
            cwd=ROOT, capture_output=True, text=True)
        state = run / "reference_state.bin.000785"
        if not state.is_file():
            return "no snapshot (exit %d): %s" % (done.returncode, done.stderr.strip()[-300:])
        ram = load_ram(str(state))
        found = fighter_kinds(ram) if ram else None
        if found != [kind, opponent]:
            return "holds kinds %s, wanted [%d, %d]" % (found, kind, opponent)
        os.replace(state, target(kind, opponent))
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("fighter", nargs="*", help="default: all twelve")
    parser.add_argument("--opponent", action="append", metavar="NAME",
                        help="repeatable; default: all twelve and Dural")
    parser.add_argument("--force", action="store_true", help="recapture existing snapshots")
    parser.add_argument("--jobs", type=int, default=4, help="emulators at once (default 4)")
    args = parser.parse_args()
    names = args.fighter or list(TOP + BOTTOM)
    unknown = [n for n in names if n not in KINDS]
    if unknown:
        parser.error("unknown fighter %s; one of %s" % (", ".join(unknown), ", ".join(KINDS)))
    if not EMULATOR.is_file():
        parser.error("no reference emulator at %s" % EMULATOR)
    opponents = dict(KINDS, Dural=DURAL)
    wanted = args.opponent or list(opponents)
    unknown = [n for n in wanted if n not in opponents]
    if unknown:
        parser.error("unknown opponent %s; one of %s" % (", ".join(unknown), ", ".join(opponents)))
    OUT.mkdir(parents=True, exist_ok=True)
    pairs = [(name, opponents[other]) for other in wanted for name in names]
    pairs = [p for p in pairs if args.force or not target(KINDS[p[0]], p[1]).is_file()]
    print("%d snapshots to capture" % len(pairs), flush=True)
    failed = 0
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for (name, opponent), error in zip(pairs, pool.map(capture, pairs)):
            print("%-6s vs kind %2d  %s" % (name, opponent, error or "ok"), flush=True)
            failed += error is not None
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
