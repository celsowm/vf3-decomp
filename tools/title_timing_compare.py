#!/usr/bin/env python3
"""Compare SDL and Flycast clocks at common transitions in the retail title scene."""

import argparse
from dataclasses import dataclass
from pathlib import Path
import re


REFERENCE = re.compile(r"\[vf3title\] TA (\d+) cycle (\d+)")
SDL = re.compile(r"vf3sdl: TA init (\d+) field \d+ model cycle (\d+)")
SCENE = re.compile(r"state (\d+) next (\d+) sub (\d+) countdown (-?\d+)")


@dataclass(frozen=True)
class Marker:
    index: int
    cycle: int
    countdown: int


def transitions(path: Path, prefix: re.Pattern, scene_id: int) -> dict[int, Marker]:
    found = {}
    with path.open(encoding="utf-8", errors="replace") as log:
        for line in log:
            prefix_match, scene_match = prefix.search(line), SCENE.search(line)
            if prefix_match and scene_match:
                state, next_state, substate, countdown = map(int, scene_match.groups())
                if state == next_state == scene_id:
                    index, cycle = map(int, prefix_match.groups())
                    found.setdefault(substate, Marker(index, cycle, countdown))
    return found


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("sdl", type=Path)
    parser.add_argument("--scene", type=int, default=3)
    args = parser.parse_args()

    reference = transitions(args.reference, REFERENCE, args.scene)
    sdl = transitions(args.sdl, SDL, args.scene)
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
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
