#!/usr/bin/env python3
"""Compare VRAM64 byte ranges across PVR snapshots and raw SDL VRAM dumps."""

import argparse
from pathlib import Path
import struct

from pvr2_scanout import load_state


VRAM_BYTES = 0x800000


def load_vram(path: Path) -> memoryview:
    if path.stat().st_size == VRAM_BYTES:
        return memoryview(path.read_bytes())
    _, vram = load_state(path)
    return vram


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("actual", type=Path)
    parser.add_argument("--range", nargs=2, action="append", type=lambda value: int(value, 0),
                        metavar=("START", "LENGTH"), help="compare a texture or other VRAM64 region")
    parser.add_argument("--register", action="append", type=lambda value: int(value, 0), metavar="OFFSET",
                        help="also compare a 32-bit PVR register from two full snapshots")
    args = parser.parse_args()
    ranges = args.range or ([] if args.register else [(0, VRAM_BYTES)])
    for start, length in ranges:
        if start < 0 or length < 1 or start + length > VRAM_BYTES:
            parser.error(f"range {start:#x} + {length:#x} exceeds VRAM")

    try:
        if args.register:
            ref_regs, reference = load_state(args.reference)
            actual_regs, actual = load_state(args.actual)
            for offset in args.register:
                if offset < 0 or offset % 4 or offset + 4 > min(len(ref_regs), len(actual_regs)):
                    parser.error(f"invalid PVR register offset {offset:#x}")
        else:
            reference = load_vram(args.reference)
            actual = load_vram(args.actual)
    except (OSError, ValueError) as error:
        parser.exit(2, f"pvr2_vram_diff: {error}\n")

    all_equal = True
    for offset in args.register or []:
        expected, = struct.unpack_from("<I", ref_regs, offset)
        value, = struct.unpack_from("<I", actual_regs, offset)
        print(f"PVR {offset:#05x}: {expected:08x} {'==' if expected == value else '!='} {value:08x}")
        all_equal &= expected == value
    for start, length in ranges:
        first = None
        count = 0
        for address, (expected, value) in enumerate(zip(reference[start:start + length],
                                                         actual[start:start + length]), start):
            if expected != value:
                count += 1
                if first is None:
                    first = address
        print(f"VRAM64 [{start:#08x}, {start + length:#08x}): {count:,} of {length:,} bytes differ")
        if first is not None:
            all_equal = False
            print(f"  first difference {first:#08x}: {reference[first]:02x} -> {actual[first]:02x}")
    return int(not all_equal)


if __name__ == "__main__":
    raise SystemExit(main())
