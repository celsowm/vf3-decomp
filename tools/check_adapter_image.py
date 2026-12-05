#!/usr/bin/env python3
"""Check the opcodes recorded in generated adapter blocks against the image."""
import argparse
from pathlib import Path
import struct

from gap_fidelity import BLOCK


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("adapters", nargs="+", type=Path)
    parser.add_argument("--image", type=Path, default=Path("extract/exe/1ST_READ.unsc.bin"))
    args = parser.parse_args()
    image = args.image.read_bytes()
    failures = 0
    for path in args.adapters:
        count = 0
        for line in path.read_text(encoding="utf-8").splitlines():
            match = BLOCK.match(line.strip())
            if not match:
                continue
            count += 1
            pc, word, guest = (int(value, 16) for value in match.groups())
            off = pc - 0x0C010000
            if pc != guest or off < 0 or off + 2 > len(image) or struct.unpack_from("<H", image, off)[0] != word:
                print(f"{path}: opcode mismatch at {pc:08x}")
                failures += 1
        if not count:
            print(f"{path}: no adapter blocks found")
            failures += 1
        else:
            print(f"{path}: checked {count} image opcodes")
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
