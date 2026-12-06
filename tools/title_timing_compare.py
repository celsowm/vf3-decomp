#!/usr/bin/env python3
"""Compare SDL and Flycast clocks at common transitions in the retail title scene."""

import argparse
from dataclasses import dataclass
from pathlib import Path
import re
from statistics import median


REFERENCE = re.compile(r"\[vf3title\] TA (\d+) cycle (\d+)")
SDL = re.compile(r"vf3sdl: TA init (\d+) field \d+ model cycle (\d+)")
SCENE = re.compile(r"state (\d+) next (\d+) sub (\d+) countdown (-?\d+)")


@dataclass(frozen=True)
class Marker:
    index: int
    cycle: int
    countdown: int


def scene_markers(path: Path, prefix: re.Pattern, scene_id: int) -> dict[int, list[Marker]]:
    found: dict[int, list[Marker]] = {}
    with path.open(encoding="utf-8", errors="replace") as log:
        for line in log:
            prefix_match, scene_match = prefix.search(line), SCENE.search(line)
            if prefix_match and scene_match:
                state, next_state, substate, countdown = map(int, scene_match.groups())
                if state == next_state == scene_id:
                    index, cycle = map(int, prefix_match.groups())
                    found.setdefault(substate, []).append(Marker(index, cycle, countdown))
    return found


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("sdl", type=Path)
    parser.add_argument("--scene", type=int, default=3)
    parser.add_argument("--cadence", type=int, metavar="SUBSTATE", help="also compare the first 16 consecutive TA intervals")
    args = parser.parse_args()

    reference_markers = scene_markers(args.reference, REFERENCE, args.scene)
    sdl_markers = scene_markers(args.sdl, SDL, args.scene)
    reference = {substate: markers[0] for substate, markers in reference_markers.items()}
    sdl = {substate: markers[0] for substate, markers in sdl_markers.items()}
    common = sorted(reference.keys() & sdl.keys(), key=lambda substate: reference[substate].index)
    if not common:
        parser.error("no common title sub-states in the supplied logs")

    print("sub-state   countdown     Flycast TA       SDL TA      Flycast cycles         SDL cycles        SDL - Flycast")
    previous = None
    for substate in common:
        expected, actual = reference[substate], sdl[substate]
        countdown = f"{expected.countdown}/{actual.countdown}"
        start = f"{substate:9} {countdown:>11} {expected.index:14} {actual.index:12}"
        if expected.countdown != actual.countdown:
            print(f"{start}      different entry countdowns")
        elif previous is None:
            print(f"{start}      first common transition")
            previous = substate
        else:
            elapsed_reference = expected.cycle - reference[previous].cycle
            elapsed_sdl = actual.cycle - sdl[previous].cycle
            print(f"{start} {elapsed_reference:19,} {elapsed_sdl:18,} {elapsed_sdl - elapsed_reference:+20,}")
            previous = substate
    if args.cadence is not None:
        for name, groups in (("Flycast", reference_markers), ("SDL", sdl_markers)):
            start = groups.get(args.cadence, [])[:17]
            intervals = [after.cycle - before.cycle for before, after in zip(start, start[1:])
                         if after.index == before.index + 1]
            if not intervals:
                parser.error(f"{name} has no consecutive markers for sub-state {args.cadence}")
            print(f"{name} sub-state {args.cadence}, {len(intervals)} intervals: "
                  f"median {median(intervals):,.0f} cycles, range {min(intervals):,}..{max(intervals):,}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
