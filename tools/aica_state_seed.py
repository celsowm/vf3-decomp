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


def extract(source: Path, command_state: bool = False) -> bytes:
    block = source.read_bytes()
    if command_state:
        if len(block) < 16:
            raise ValueError("command-state capture is shorter than its 16-byte header")
        offset, value, sample = struct.unpack_from("<IIQ", block)
        print(f"command store: ARAM[0x{offset:04x}] = 0x{value:08x}, sample {sample}")
        block = block[16:]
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
    parser.add_argument("--out", type=Path, help="write the native-tick seed")
    parser.add_argument("--command-state", action="store_true",
                        help="source has the 16-byte header written by --reference-aica-command")
    parser.add_argument("--inspect-ram", type=lambda value: int(value, 0), action="append",
                        default=[], metavar="OFFSET",
                        help="print a 32-bit ARAM word from the captured state; repeatable")
    args = parser.parse_args()
    if args.out is None and not args.inspect_ram:
        parser.error("provide --out, --inspect-ram, or both")
    try:
        data = extract(args.source, args.command_state)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    if args.inspect_ram:
        reg_bytes, ram_bytes, _, _ = struct.unpack_from("<4I", data, 8)
        ram_start = 24 + reg_bytes
        for offset in args.inspect_ram:
            if offset < 0 or offset > ram_bytes - 4 or offset & 3:
                parser.error(f"invalid aligned ARAM word offset: 0x{offset:x}")
            value, = struct.unpack_from("<I", data, ram_start + offset)
            print(f"ARAM[0x{offset:04x}] = 0x{value:08x}")
    if args.out is not None:
        args.out.write_bytes(data)
        print(f"wrote {args.out} ({len(data)} bytes): registers, ARAM, mixer channels, ARM7 seed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
