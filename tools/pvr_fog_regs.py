#!/usr/bin/env python3
"""Fog and shadow registers of PVR checkpoints (reference_pvr.bin.N).

One line per checkpoint with a short hash of the 128-entry fog table, so a
change across scenes is visible at a glance.  --table prints the first
checkpoint's table as the 129 C interpolation points the port uses.

    python tools/pvr_fog_regs.py "extract/analysis/intro*/reference_pvr.bin.*"
"""

import argparse
import glob
import hashlib
from pathlib import Path
import struct

from pvr2_scanout import load_state


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("checkpoints", nargs="+", help="files or glob patterns")
    parser.add_argument("--table", action="store_true")
    args = parser.parse_args()
    paths = [Path(path) for pattern in args.checkpoints
             for path in sorted(glob.glob(pattern)) or [pattern]]
    for number, path in enumerate(paths):
        registers, _ = load_state(path)
        word = lambda offset: struct.unpack_from("<I", registers, offset)[0]
        entries = [word(0x200 + 4 * i) & 0xffff for i in range(128)]
        digest = hashlib.md5(struct.pack("<128H", *entries)).hexdigest()[:8]
        print(f"{path} colour {word(0xb0):08x} vertex {word(0xb4):08x} "
              f"density {word(0xb8):04x} clamp {word(0xbc):08x}/{word(0xc0):08x} "
              f"shadow {word(0x74):x} table {digest}")
        if args.table and not number:
            # Entry i holds point i in its high byte and point i + 1 in the low.
            points = [entry >> 8 for entry in entries] + [entries[-1] & 0xff]
            for row in range(0, len(points), 12):
                print("    " + ", ".join(f"0x{p:02x}" for p in points[row:row + 12]) + ",")


if __name__ == "__main__":
    main()
