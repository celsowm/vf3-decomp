#!/usr/bin/env python3
"""Disassemble SH-4 code from a captured guest RAM state.

Use this when a runtime-loaded code page is absent from the identity image.
The decoder is shared with tools/sh4.py so opcode meanings stay consistent.
"""
from __future__ import annotations

import argparse
from pathlib import Path

from sh4 import disasm
from state_ram import RAM_BASE, entry_ram


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("state", type=Path, help="Flycast state with a full SH-4 RAM window")
    parser.add_argument("address", type=lambda value: int(value, 0), help="guest address to disassemble")
    parser.add_argument("--count", type=int, default=64, help="number of 16-bit words (default: 64)")
    parser.add_argument("--pair", type=int, default=0, help="entry RAM pair in a repeated-PC capture")
    args = parser.parse_args()
    if args.count < 1:
        parser.error("--count must be positive")
    address = args.address & 0x1FFFFFFF
    if not RAM_BASE <= address < RAM_BASE + 0x01000000:
        parser.error("address is outside Dreamcast main RAM")
    try:
        ram = entry_ram(args.state, args.pair)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    for row in disasm(ram, RAM_BASE, address, args.count):
        slot = "_" if row.get("delay") else " "
        text = row["text"]
        if "lit_val" in row:
            text += f"  # {row['lit_addr']:08x} = {row['lit_val']:08x}"
        print(f"{row['addr']:08x}  {row['word']:04x}   {slot}{text}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
