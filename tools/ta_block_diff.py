#!/usr/bin/env python3
"""Compare raw 32-byte TA blocks cut from two captures by ta_split.py."""
from __future__ import annotations

import argparse
from difflib import SequenceMatcher
from pathlib import Path
import struct

from ta_split import BLOCK


def blocks(path: Path) -> list[bytes]:
    data = path.read_bytes()
    if len(data) % BLOCK:
        raise ValueError(f"{path}: incomplete 32-byte TA block")
    return [data[offset:offset + BLOCK] for offset in range(0, len(data), BLOCK)]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("sdl", type=Path)
    parser.add_argument("--limit", type=int, default=20, help="maximum alignment rows to display")
    parser.add_argument("--words", action="store_true", help="show differing words in equal-length spans")
    args = parser.parse_args()
    try:
        reference, sdl = blocks(args.reference), blocks(args.sdl)
    except (OSError, ValueError) as error:
        parser.exit(2, f"ta_block_diff: {error}\n")

    print(f"TA block counts: reference {len(reference)}, SDL {len(sdl)}")
    midpoint = len(sdl) // 2
    if midpoint and sdl[:midpoint] == sdl[midpoint:]:
        print(f"The SDL capture contains two identical {midpoint}-block halves")
    matcher = SequenceMatcher(a=reference, b=sdl)
    matched = sum(block.size for block in matcher.get_matching_blocks())
    print(f"Identical blocks in order: {matched}")
    for kind, ref_start, ref_end, sdl_start, sdl_end in matcher.get_opcodes()[:args.limit]:
        print(f"  {kind:7} reference [{ref_start},{ref_end}) SDL [{sdl_start},{sdl_end})")
        if args.words and kind == "replace" and ref_end - ref_start == sdl_end - sdl_start:
            for r, s in zip(range(ref_start, ref_end), range(sdl_start, sdl_end)):
                for word, (expected, actual) in enumerate(zip(struct.unpack("<8I", reference[r]),
                                                               struct.unpack("<8I", sdl[s]))):
                    if expected != actual:
                        print(f"    block {r}/{s} word {word}: {expected:08x} -> {actual:08x}")
    return int(reference != sdl)


if __name__ == "__main__":
    raise SystemExit(main())
