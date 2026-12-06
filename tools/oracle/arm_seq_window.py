#!/usr/bin/env python3
"""Print indexed ARM7 PCs from a VF3_ARMSEQ uint32 stream."""
from __future__ import annotations

import argparse
from pathlib import Path
import struct


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    parser.add_argument("--first-index", type=int, default=0,
                        help="instruction index represented by the first uint32")
    parser.add_argument("--start", type=int, default=0,
                        help="first absolute instruction index to print")
    parser.add_argument("--count", type=int, default=80)
    args = parser.parse_args()
    data = args.trace.read_bytes()
    if len(data) % 4:
        parser.error(f"{args.trace} has a partial uint32 ({len(data)} bytes)")
    if args.count < 1:
        parser.error("--count must be positive")
    pcs = struct.unpack(f"<{len(data) // 4}I", data)
    first = max(0, args.start - args.first_index)
    last = min(len(pcs), first + args.count)
    for offset in range(first, last):
        print(f"{args.first_index + offset:9d}  {pcs[offset]:08x}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
