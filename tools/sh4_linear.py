#!/usr/bin/env python3
"""Disassemble an address range with the repository's dependency-free decoder."""
import argparse
from pathlib import Path

import sh4


def integer(value):
    return int(value, 0)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("start", type=integer, help="first guest address")
    parser.add_argument("end", type=integer, help="exclusive guest address")
    parser.add_argument("--image", type=Path, default=Path("extract/exe/1ST_READ.unsc.bin"))
    parser.add_argument("--base", type=integer, default=0x0C010000, help="image load address")
    args = parser.parse_args()
    if args.start & 1 or args.end & 1 or args.end <= args.start:
        parser.error("start and end must be aligned, with end greater than start")
    data = args.image.read_bytes()
    # The image is the same RAM through the 0x0c, 0x8c and 0xac mirrors.
    # Keep the requested alias in the decoder so PC-relative targets print in
    # the same address space as the input.
    base = (args.start & 0xE0000000) | (args.base & 0x1FFFFFFF)
    if args.start < base or args.end > base + len(data):
        parser.error("range lies outside the image")
    for row in sh4.disasm(data, base, args.start, (args.end - args.start) // 2):
        literal = (f" ; [0x{row['lit_addr']:08x}] = 0x{row['lit_val']:x}"
                   if 'lit_val' in row else '')
        print(f"{row['addr']:08x}  {row['word']:04x}  {row['text']}{literal}")


if __name__ == "__main__":
    main()
