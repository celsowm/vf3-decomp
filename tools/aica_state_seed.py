#!/usr/bin/env python3
"""Extract the live native-tick seed from a Flycast AICA serialization."""
from __future__ import annotations

import argparse
import struct
from pathlib import Path

ARAM_BYTES = 0x200000
REG_BYTES = 0x8000
CHANNEL_BYTES = 72
CHANNEL_COUNT = 64
ARAM_OFFSET = 969
REG_OFFSET = ARAM_OFFSET + ARAM_BYTES + 16
CHANNEL_OFFSET = REG_OFFSET + REG_BYTES


def extract(source: Path) -> bytes:
    block = source.read_bytes()
    if len(block) not in (2_137_886, 2_137_930):
        raise ValueError(f"unsupported Flycast AICA state length {len(block)}")
    version, ram_size = struct.unpack_from("<II", block)
    if (version, ram_size) != (854, 0x01000000):
        raise ValueError(f"unsupported Flycast state header {(version, ram_size)}")

    arm = struct.unpack_from("<49I", block, 22)
    timers = struct.unpack_from("<6I", block, ARAM_OFFSET - 24)
    pending, level, latched, latched_level, _ = struct.unpack_from("<BIBII", block, 8)
    irq, fiq, mode, enabled, ticks = struct.unpack_from("<BBIBI", block, 218)
    seed = struct.pack("<64I", *arm, *timers, level, latched_level, pending,
                       latched, irq, fiq, mode, enabled, ticks)
    registers = block[REG_OFFSET:REG_OFFSET + REG_BYTES]
    ram = block[ARAM_OFFSET:ARAM_OFFSET + ARAM_BYTES]
    channels = block[CHANNEL_OFFSET:CHANNEL_OFFSET + CHANNEL_COUNT * CHANNEL_BYTES]
    if len(seed) != 256 or len(registers) != REG_BYTES or len(ram) != ARAM_BYTES or len(channels) != CHANNEL_COUNT * CHANNEL_BYTES:
        raise ValueError("Flycast AICA state fields are truncated")
    header = struct.pack("<8s4I", b"VF3ASD1\0", len(registers), len(ram), len(channels), len(seed))
    return header + registers + ram + channels + seed


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="raw state written by Flycast's AICA serializer")
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    data = extract(args.source)
    args.out.write_bytes(data)
    print(f"wrote {args.out} ({len(data)} bytes): registers, ARAM, mixer channels, ARM7 seed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
