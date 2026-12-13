#!/usr/bin/env python3
"""Export opponent-gaze inputs and the displayed turns from Flycast captures."""

import argparse
from pathlib import Path
import struct

from flycast_ram import read_ram
from state_ram import entry_ram, entry_registers

GAZE_PC = 0x0C08DECC
DRAW_PC = 0x0C08DFEE
TRACKING_RETURN = 0x0C08DB68


def samples(directory, limit):
    for before in sorted(directory.glob(f"reference_state.bin.{GAZE_PC:08x}.*"))[:limit]:
        after = directory / before.name.replace(f".{GAZE_PC:08x}.", f".{DRAW_PC:08x}.")
        _, before_regs = entry_registers(before)
        _, after_regs = entry_registers(after)
        actor = before_regs[14]
        if after_regs[14] != actor or after_regs[16] & 0x1fffffff != TRACKING_RETURN:
            raise ValueError(f"{before.name} is not paired with the opponent-tracking call")
        ram = entry_ram(before)
        other = [a for a in struct.unpack("<2I", read_ram(ram, 0x0C29BB94, 8)) if a != actor]
        if len(other) != 1:
            raise ValueError(f"{before.name}: invalid actor pair")
        costume = read_ram(ram, actor + 0x60, 1)[0]
        head = struct.unpack("<16f", read_ram(ram, actor + 0x1C0, 64))
        target = struct.unpack("<3f", read_ram(ram, other[0] + 0x1F0, 12))
        previous = struct.unpack("<4h", read_ram(ram, actor + 0x2048, 8))
        displayed = struct.unpack("<4h", read_ram(entry_ram(after), actor + 0x2048, 8))
        yield costume, *head, *target, *previous, *displayed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--limit", type=int, default=24)
    args = parser.parse_args()
    rows = list(samples(args.directory, args.limit))
    if {row[0] for row in rows} != {0, 20}:
        parser.error("expected a capture covering both Akira and Wolf")
    args.output.write_text("".join(" ".join(map(str, row)) + "\n" for row in rows))
    print(f"Exported {len(rows)} opponent-tracking updates")


if __name__ == "__main__":
    main()
