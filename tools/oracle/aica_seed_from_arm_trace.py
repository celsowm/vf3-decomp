#!/usr/bin/env python3
"""Reconcile a captured AICA RAM word against bracketed ARM bus reads.

Flycast's AICA serializer and ARM bus observer can capture different sides of
an ARM callback at an SH-4 PC boundary. This tool only overlays a 32-bit ARAM
word when the trace has matching reads on both sides of the requested SH-4
cycle and no write to that word between them. It does not infer values from
unbracketed reads or modify ARM registers.

Example:
    python tools/oracle/aica_seed_from_arm_trace.py seed.bin reference_arm.bin \
        --cycle 1955801792 --offset 0x44 --out seed_aligned.bin
"""
from __future__ import annotations

import argparse
from pathlib import Path
import struct

from arm_trace import records


MAGIC = b"VF3ASD1\0"


def overlay(seed: bytes, trace_path: Path, cycle: int, offsets: list[int]) -> tuple[bytes, list[str]]:
    if len(seed) < 24 or seed[:8] != MAGIC:
        raise ValueError("unsupported AICA seed (expected VF3ASD1)")
    reg_bytes, ram_bytes, channel_bytes, seed_bytes = struct.unpack_from("<4I", seed, 8)
    ram_start = 24 + reg_bytes
    if ram_bytes != 0x200000 or ram_start + ram_bytes + channel_bytes + seed_bytes != len(seed):
        raise ValueError("invalid AICA seed section lengths")
    if not offsets:
        raise ValueError("at least one --offset is required")

    trace_events = list(records(trace_path))
    out = bytearray(seed)
    report: list[str] = []
    for offset in offsets:
        if offset < 0 or offset > ram_bytes - 4 or offset & 3:
            raise ValueError(f"ARAM offset must be an aligned word: 0x{offset:x}")
        matching = [row for row in trace_events
                    if row["address"] < 0x800000
                    and (row["address"] & 0x1fffff) == offset
                    and row["size"] == 4]
        before = [row for row in matching if row["callback_cycle"] <= cycle]
        after = [row for row in matching if row["callback_cycle"] >= cycle]
        if not before or not after:
            raise ValueError(f"0x{offset:x}: trace does not bracket cycle {cycle}")
        left = max(before, key=lambda row: (row["callback_cycle"], row["sequence"]))
        right = min(after, key=lambda row: (row["callback_cycle"], row["sequence"]))
        between = [row for row in matching
                   if (left["callback_cycle"], left["sequence"]) <
                      (row["callback_cycle"], row["sequence"]) <
                      (right["callback_cycle"], right["sequence"])]
        if left["store"] or right["store"] or any(row["store"] for row in between):
            raise ValueError(f"0x{offset:x}: a store prevents stable-value proof")
        if left["value"] != right["value"]:
            raise ValueError(f"0x{offset:x}: bracketing reads disagree: "
                             f"0x{left['value']:08x} vs 0x{right['value']:08x}")
        struct.pack_into("<I", out, ram_start + offset, left["value"])
        report.append(f"ARAM[0x{offset:04x}] = 0x{left['value']:08x}; reads at "
                      f"{left['callback_cycle']} and {right['callback_cycle']}, "
                      f"target {cycle}")
    return bytes(out), report


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("seed", type=Path)
    parser.add_argument("trace", type=Path)
    parser.add_argument("--cycle", type=lambda value: int(value, 0), required=True,
                        help="SH-4 scheduler cycle associated with the seed")
    parser.add_argument("--offset", type=lambda value: int(value, 0), action="append",
                        default=[], help="32-bit ARAM word to reconcile; repeatable")
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    try:
        result, report = overlay(args.seed.read_bytes(), args.trace, args.cycle, args.offset)
        args.out.write_bytes(result)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(f"wrote {args.out}")
    for line in report:
        print(line)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
