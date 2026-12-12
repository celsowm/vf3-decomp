#!/usr/bin/env python3
"""Compare SDL's submitted Jacky hair matrices with an independent Flycast replay."""

import argparse
import math
from pathlib import Path
import re
import struct

from state_ram import entry_registers


SLOTS = (17, 19, 0, 22, 23, 24, 25, 26, 27, 28, 29, 30, 18,
         31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 20, 41, 21)
SOURCE_SLOTS = set(SLOTS) - {0}
TRACE = re.compile(r"^title (?:head costume=1|hair) slot=(\d+) (.+)$", re.MULTILINE)


def reference_frames(directory):
    frame = {}
    for path in sorted(directory.glob("reference_state.bin.*")):
        if path.stat().st_size == 0:
            continue
        pc, registers = entry_registers(path)
        selector = registers[4] - 0x401
        if ((pc & 0x1fffffff, registers[16] & 0x1fffffff) != (0x0c0a7664, 0x0c0941aa)
                or not 0 <= selector < len(SLOTS)):
            continue
        slot = SLOTS[selector]
        words = [word for word, in struct.iter_unpack("<Q", path.read_bytes())]
        at = next(i for i, word in enumerate(words) if word & 0xffff == 0xfa70)
        matrix = struct.unpack("<16f", struct.pack("<16I", *(w >> 16 for w in words[at+1:at+17])))
        if slot == 17:
            frame = {}
        if slot:
            frame[slot] = matrix
        if set(frame) == SOURCE_SLOTS:
            yield frame
            frame = {}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference_series", type=Path)
    parser.add_argument("sdl_trace", type=Path, nargs="+")
    parser.add_argument("--epsilon", type=float, default=1e-5)
    args = parser.parse_args()
    try:
        references = list(reference_frames(args.reference_series))
        if not references:
            raise ValueError("no complete retail hair draws found")
        for path in args.sdl_trace:
            rows = TRACE.findall(path.read_text(encoding="utf-8"))
            sdl = {int(slot): tuple(map(float, matrix.split())) for slot, matrix in rows}
            if (len(rows) != len(SOURCE_SLOTS) or set(sdl) != SOURCE_SLOTS or
                    any(len(matrix) != 16 or not all(map(math.isfinite, matrix))
                        for matrix in sdl.values())):
                raise ValueError(f"{path}: expected all 25 opening hair matrices")
            error = min(max(abs(a - b) for slot in SOURCE_SLOTS
                            for a, b in zip(sdl[slot], reference[slot]))
                        for reference in references)
            if error > args.epsilon:
                raise ValueError(f"{path}: max matrix error {error:.9g} exceeds {args.epsilon:.9g}")
            print(f"{path}: 25 matrices, max error {error:.9g}")
    except (OSError, ValueError, StopIteration, struct.error) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
