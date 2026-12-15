#!/usr/bin/env python3
"""Compare SDL pad/scene observations with the Flycast arcade poll trace.

Flycast emits one row per actor at each poll; the common fields must agree
between those rows. The SDL trace has one row per poll. Equal poll numbers do
not imply equal game state, so report the first differing field explicitly.
"""
import argparse
import csv
from pathlib import Path

FIELDS = ("game_frame", "scene", "substate", "next_scene", "dc_pressed")


def read(path: Path):
    rows = {}
    with path.open(newline="", encoding="utf-8") as stream:
        for row in csv.DictReader(stream):
            poll = int(row["poll"])
            values = tuple(int(row[name]) for name in FIELDS)
            if poll in rows and rows[poll] != values:
                raise ValueError(f"{path}: inconsistent rows for poll {poll}")
            rows[poll] = values
    if not rows:
        raise ValueError(f"{path}: no polls")
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("sdl", type=Path)
    args = parser.parse_args()
    try:
        ref, sdl = read(args.reference), read(args.sdl)
        common = sorted(ref.keys() & sdl.keys())
        if not common:
            raise ValueError("no common poll numbers")
        for poll in common:
            for name, expected, actual in zip(FIELDS, ref[poll], sdl[poll]):
                if expected != actual:
                    print(f"poll {poll}: {name}: reference={expected}, SDL={actual}; "
                          f"{len(common)} polls overlap")
                    return 1
        print(f"{len(common)} common polls match ({common[0]}..{common[-1]}); "
              f"reference={len(ref)}, SDL={len(sdl)}")
        return 0
    except (OSError, ValueError, KeyError) as exc:
        parser.exit(2, f"menu_poll_compare: {exc}\n")


if __name__ == "__main__":
    raise SystemExit(main())
