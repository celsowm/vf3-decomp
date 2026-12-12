#!/usr/bin/env python3
"""Measure changes in the view matrix written by a MK-51001 V1.002 title trace."""

import argparse
from itertools import pairwise
import math
from pathlib import Path
import re
import struct


MATRIX_ADDRESS = 0x0C2A5F60
VIEW_COPY_RETURN = 0x0C0A71C6
WRITE = re.compile(r"\[vf3write\] TA (\d+) PC [0-9a-f]+ PR ([0-9a-f]+) ([0-9a-f]+)/4 = ([0-9a-f]+)")
BASIS = (0, 1, 2, 4, 5, 6, 8, 9, 10)


def load_views(path):
    """Read the second matrix copy at the stage draw call site for each TA index."""
    copies = {}
    words = {}
    active_index = None
    with path.open(encoding="utf-8", errors="replace") as stream:
        for line in stream:
            match = WRITE.search(line)
            if not match:
                continue
            index = int(match[1])
            caller, address, value = (int(v, 16) for v in match.groups()[1:])
            if caller != VIEW_COPY_RETURN or not MATRIX_ADDRESS <= address < MATRIX_ADDRESS + 64:
                continue
            offset = address - MATRIX_ADDRESS
            if offset % 4 or offset in words or (words and index != active_index):
                raise ValueError(f"incomplete or misaligned view copy at TA {index}")
            active_index = index
            words[offset] = value
            if len(words) == 16:
                matrix = struct.pack("<16I", *(words[offset] for offset in range(0, 64, 4)))
                copies.setdefault(index, []).append(struct.unpack("<16f", matrix))
                words.clear()
    if words:
        copies.pop(active_index, None)
    return {index: matrices[1] for index, matrices in copies.items() if len(matrices) == 2}


def rotation_delta(before, after):
    # The trace of R_before^T R_after equals 1 + 2 cos(angle).
    trace = sum(before[index] * after[index] for index in BASIS)
    return math.degrees(math.acos(max(-1.0, min(1.0, (trace - 1.0) / 2.0))))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--first-ta", type=int, default=149)
    parser.add_argument("--last-ta", type=int)
    parser.add_argument("--min-angle", type=float, default=15.0)
    parser.add_argument("--min-translation", type=float, default=3.0)
    args = parser.parse_args()
    if min(args.min_angle, args.min_translation) < 0:
        parser.error("thresholds must be nonnegative")
    try:
        matrices = load_views(args.log)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    indices = [index for index in sorted(matrices) if index >= args.first_ta and
               (args.last_ta is None or index <= args.last_ta)]
    adjacent = [(a, b) for a, b in pairwise(indices) if b == a + 1]
    if not adjacent:
        parser.error("no adjacent TA views in the selected range")
    print(f"{len(indices)} views at TA {indices[0]}..{indices[-1]} ({len(adjacent)} adjacent comparisons)")
    print(f"{'from':>5} {'to':>5} {'angle (deg)':>11} {'matrix translation delta':>24}")
    for a, b in adjacent:
        before, after = matrices[a], matrices[b]
        angle = rotation_delta(before, after)
        translation = math.dist(before[12:15], after[12:15])
        if angle >= args.min_angle or translation >= args.min_translation:
            print(f"{a:5d} {b:5d} {angle:11.3f} {translation:24.3f}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
