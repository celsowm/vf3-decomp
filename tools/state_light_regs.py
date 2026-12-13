#!/usr/bin/env python3
"""Lighting registers of the retail vertex routine (0x0C0487A0).

Input is a register-only state series:

    python tools/flycast_capture.py ... --reference-state-ta 276 \
        --reference-state-pc-series 0x0c0487a0:1:0:1 --out DIR
    python tools/state_light_regs.py DIR

The routine computes intensity = FR15 + max(0, dot(n, FR12..14)) and takes a
second dot product with FR8..10 for the offset colour when R8 is set.  Lists
the distinct values with their counts; the XF rotation tells which model
space each light vector is in.
"""

import argparse
import collections
from pathlib import Path
import struct


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--top", type=int, default=40)
    args = parser.parse_args()
    seen = collections.Counter()
    for path in args.directory.glob("reference_state.bin.*"):
        data = path.read_bytes()
        registers = struct.unpack_from("<16Q", data, 8)
        bank = struct.unpack_from("<16Q", data, 8 + 21 * 8)
        matrix = struct.unpack_from("<16Q", data, 8 + 37 * 8 + 8)
        number = lambda word: round(struct.unpack("<f", struct.pack("<I", word & 0xffffffff))[0], 4)
        rotation = tuple(number(matrix[i] >> 16) for i in (0, 1, 2, 4, 5, 6, 8, 9, 10))
        seen[tuple(map(number, bank[12:16])), tuple(map(number, bank[8:11])),
             registers[8] & 0xffffffff, rotation] += 1
    print(f"{sum(seen.values())} samples, {len(seen)} distinct")
    lights = collections.Counter()
    for (light, *_), count in seen.items():
        lights[light] += count
    print("FR12..FR15 (light, ambient):")
    for light, count in lights.most_common(args.top):
        print(f"  {count:7d} {light}")
    print("full combinations:")
    for (light, half, r8, rotation), count in seen.most_common(args.top):
        print(f"  {count:7d} light {light} half {half} r8 {r8:08x} rot {rotation}")


if __name__ == "__main__":
    main()
