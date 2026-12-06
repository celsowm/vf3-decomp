#!/usr/bin/env python3
"""Compare ordered ARM7 bus writes in a Flycast trace and a native trace.

The reference trace contains every ARM bus event. The native trace contains
only writes and timestamps them in AICA samples, so this comparison checks
the ordered write stream and reports the first semantic divergence.
Register-file addresses are normalized across the two trace formats.
"""
from __future__ import annotations

import argparse
from pathlib import Path

from arm_trace import native_writes, records


def reference_writes(paths: list[Path], start: int | None, end: int | None):
    last_cycle = -1
    for path_index, path in enumerate(paths):
        skip_through = last_cycle
        for row in records(path):
            cycle = row["callback_cycle"]
            if path_index and cycle <= skip_through:
                continue
            if start is not None and cycle < start:
                continue
            if end is not None and cycle >= end:
                continue
            last_cycle = cycle
            if not row["store"]:
                continue
            address = row["address"]
            if 0x00800000 <= address < 0x00802000:
                address = 0x80000000 | (address & 0x7FFF)
            yield (row["pc"], address, row["value"], row["size"], cycle)


def native_write_stream(path: Path):
    for sample, address, value, size, pc in native_writes(path):
        yield (pc, address, value, size, sample)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path, nargs="+",
                        help="ordered VF3ARM1 reference traces; overlapping cycles are discarded")
    parser.add_argument("native", type=Path, help="five-word native ARM write trace")
    parser.add_argument("--cycle-range", nargs=2, type=lambda value: int(value, 0),
                        metavar=("START", "END"),
                        help="select a half-open range from the reference trace")
    parser.add_argument("--show", type=int, default=12,
                        help="number of events around the first mismatch to print")
    args = parser.parse_args()
    if args.show < 1:
        parser.error("--show must be positive")
    start = end = None
    if args.cycle_range:
        start, end = args.cycle_range
        if end <= start:
            parser.error("cycle range end must be greater than start")
    try:
        reference = list(reference_writes(args.reference, start, end))
        native = list(native_write_stream(args.native))
    except (OSError, ValueError) as error:
        parser.error(str(error))

    common = min(len(reference), len(native))
    first = next((i for i in range(common) if reference[i][:4] != native[i][:4]), common)
    print(f"reference writes={len(reference)}, native writes={len(native)}, "
          f"matching prefix={first}")
    if first == common and len(reference) == len(native):
        print("all ARM writes match in order")
        return 0
    lo = max(0, first - args.show // 2)
    hi = min(max(len(reference), len(native)), lo + args.show)
    for i in range(lo, hi):
        ref = reference[i] if i < len(reference) else None
        nat = native[i] if i < len(native) else None
        def fmt(event):
            return "<end>" if event is None else (
                f"pc={event[0]:04x} addr={event[1]:06x} value={event[2]:08x} "
                f"size={event[3]} time={event[4]}")
        print(f"[{i:6}] ref {fmt(ref)} | native {fmt(nat)}")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
