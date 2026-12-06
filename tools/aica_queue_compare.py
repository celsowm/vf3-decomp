#!/usr/bin/env python3
"""Compare SH-4 command words sent to the AICA ring during a cold boot."""
from __future__ import annotations

import argparse
from dataclasses import dataclass
from pathlib import Path
import re


REFERENCE = re.compile(
    r"\[vf3aica\] queue sample (\d+) sh4 ([0-9a-f]+) offset ([0-9a-f]+) "
    r"value ([0-9a-f]+) bytes (\d+)"
)
PORT = re.compile(r"aica sh4 ram ([0-9a-f]+) = ([0-9a-f]+) / (\d+) pc ([0-9a-f]+)")
KEY_ON = re.compile(r"\[vf3aica\] key-on sample (\d+)")


@dataclass(frozen=True)
class Command:
    offset: int
    value: int
    size: int
    pc: int
    sample: int | None = None

    def payload(self) -> tuple[int, int, int]:
        return self.offset, self.value, self.size


def commands(path: Path, reference: bool = False, before_key_on: bool = False) -> list[Command]:
    result = []
    with path.open(errors="replace") as log:
        for line in log:
            if before_key_on and KEY_ON.search(line):
                return result
            match = (REFERENCE if reference else PORT).search(line)
            if match is None:
                continue
            if reference:
                sample, pc, offset, value, size = match.groups()
            else:
                offset, value, size, pc = match.groups()
                sample = None
            command = Command(int(offset, 16), int(value, 16), int(size),
                              int(pc, 16), int(sample) if sample is not None else None)
            if 0x400 <= command.offset < 0x500 and command.value:
                result.append(command)
    if before_key_on:
        raise ValueError("reference log contains no AICA key-on")
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("sdl", type=Path)
    parser.add_argument("--before-key-on", action="store_true",
                        help="compare through the reference's first key-on only")
    args = parser.parse_args()
    try:
        reference = commands(args.reference, reference=True, before_key_on=args.before_key_on)
        sdl = commands(args.sdl)
    except (OSError, ValueError) as error:
        parser.exit(2, f"aica_queue_compare: {error}\n")
    if not reference or not sdl:
        parser.exit(2, "aica_queue_compare: expected nonzero command writes in both logs\n")

    matching = 0
    for expected, actual in zip(reference, sdl):
        if expected.payload() != actual.payload():
            print(f"Command {matching + 1} differs: reference {expected}, SDL {actual}")
            break
        matching += 1
    print(f"{matching} matching initial command writes; reference {len(reference)}, SDL {len(sdl)}")
    if matching:
        last = reference[matching - 1]
        print(f"Last match: offset 0x{last.offset:04x}, value 0x{last.value:08x}, "
              f"reference sample {last.sample}")
    return int(matching != len(reference) or (not args.before_key_on and matching != len(sdl)))


if __name__ == "__main__":
    raise SystemExit(main())
