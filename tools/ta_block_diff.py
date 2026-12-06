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
    parser.add_argument("--reference-span", nargs=2, type=int, metavar=("START", "END"),
                        help="compare only this half-open reference block range")
    parser.add_argument("--limit", type=int, default=20, help="maximum alignment rows to display")
    parser.add_argument("--words", action="store_true", help="show words for up to four blocks per side of each span")
    args = parser.parse_args()
    try:
        reference, sdl = blocks(args.reference), blocks(args.sdl)
    except (OSError, ValueError) as error:
        parser.exit(2, f"ta_block_diff: {error}\n")
    if args.reference_span:
        start, end = args.reference_span
        if not 0 <= start < end <= len(reference):
            parser.error("--reference-span must be a nonempty range inside the reference stream")
        print(f"Reference block span [{start},{end})")
        reference = reference[start:end]

    print(f"TA block counts: reference {len(reference)}, SDL {len(sdl)}")
    midpoint = len(sdl) // 2
    if midpoint and sdl[:midpoint] == sdl[midpoint:]:
        print(f"The SDL capture contains two identical {midpoint}-block halves")
    matcher = SequenceMatcher(a=reference, b=sdl)
    matched = sum(block.size for block in matcher.get_matching_blocks())
    print(f"Identical blocks in order: {matched}")
    for kind, ref_start, ref_end, sdl_start, sdl_end in matcher.get_opcodes()[:args.limit]:
        print(f"  {kind:7} reference [{ref_start},{ref_end}) SDL [{sdl_start},{sdl_end})")
        if not args.words or kind == "equal":
            continue
        if kind == "replace" and ref_end - ref_start == sdl_end - sdl_start:
            for r, s in zip(range(ref_start, min(ref_end, ref_start + 4)), range(sdl_start, sdl_end)):
                for word, (expected, actual) in enumerate(zip(struct.unpack("<8I", reference[r]),
                                                               struct.unpack("<8I", sdl[s]))):
                    if expected != actual:
                        print(f"    block {r}/{s} word {word}: {expected:08x} -> {actual:08x}")
        else:
            for label, stream, start, end in (("reference", reference, ref_start, ref_end),
                                               ("SDL", sdl, sdl_start, sdl_end)):
                for index in range(start, min(end, start + 4)):
                    words = " ".join(f"{word:08x}" for word in struct.unpack("<8I", stream[index]))
                    print(f"    {label} block {index}: {words}")
    return int(reference != sdl)


if __name__ == "__main__":
    raise SystemExit(main())
