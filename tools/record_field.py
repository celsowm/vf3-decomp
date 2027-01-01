#!/usr/bin/env python3
"""Follow data through the fighter record: which code uses a field.

The game reaches a field by loading its offset from a literal pool, so looking
for those loads finds the code that reads or writes it.

    python tools/record_field.py 0x2232 --show 8
        every load of that offset, with the 8 instructions after it
    python tools/record_field.py --from 0x8c0ad9d8 0x8c0ada66
        the offsets one handler loads, then the other code that uses several of
        them.  This range is MOTHEAD's attack command; the code listed is where
        its data is used.

Offsets are only numbers: a load may belong to another structure.  Check each
place with the disassembly before relying on it.
"""
import argparse
import collections
import struct
import sys
from pathlib import Path

import sh4

ROOT = Path(__file__).resolve().parent.parent
IMAGE = ROOT / "extract" / "gamedata" / "1ST_READ.BIN"
BASE = 0x8C010000
RECORD = range(0x80, 0x23A8)     # smaller offsets fit in the instruction


def loads(data, start=BASE, end=None):
    """(address, value) of each literal load in a range."""
    end = min(end or BASE + len(data), BASE + len(data) - 1)
    for address in range(start, end, 2):
        at = address - BASE
        word = struct.unpack_from("<H", data, at)[0]
        if word >> 12 == 0x9:                    # mov.w @(disp,pc),rn
            pool, form = at + 4 + (word & 0xFF) * 2, "<H"
        elif word >> 12 == 0xD:                  # mov.l @(disp,pc),rn
            pool, form = (at & ~3) + 4 + (word & 0xFF) * 4, "<I"
        else:
            continue
        if pool + struct.calcsize(form) <= len(data):
            yield address, struct.unpack_from(form, data, pool)[0]


def show(data, address, count):
    for row in sh4.disasm(data, BASE, address, count):
        value = row.get("lit_val")
        print("    %08x %s%s" % (row["addr"], row.get("text", "?"),
                                 "" if value is None else " ; =%x" % value))


def main():
    number = lambda text: int(text, 0)
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("offset", nargs="*", type=number)
    ap.add_argument("--from", dest="handler", nargs=2, type=number,
                    metavar=("START", "END"),
                    help="take the offsets this code loads")
    ap.add_argument("--show", type=int, default=0, metavar="N",
                    help="disassemble N instructions at each load")
    ap.add_argument("--block", type=number, default=0x200,
                    help="bytes of code grouped together (default 0x200)")
    ap.add_argument("--image", type=Path, default=IMAGE)
    args = ap.parse_args()
    data = args.image.read_bytes()
    fields = set(args.offset)
    if args.handler:
        fields |= {v for _, v in loads(data, *args.handler) if v in RECORD}
    if not fields:
        ap.error("give an offset or --from START END")
    print("fields", " ".join("+%x" % f for f in sorted(fields)))
    found = [(a, v) for a, v in loads(data) if v in fields]
    if args.show or len(fields) == 1:
        for address, value in found:
            print("%08x +%x" % (address, value))
            show(data, address, args.show)
        return 0
    blocks = collections.defaultdict(set)
    for address, value in found:
        blocks[address // args.block * args.block].add(value)
    for block, used in sorted(blocks.items(), key=lambda b: (-len(b[1]), b)):
        print("%08x %2d  %s" % (block, len(used),
                                " ".join("+%x" % f for f in sorted(used))))
    return 0


if __name__ == "__main__":
    sys.exit(main())
