#!/usr/bin/env python3
"""List the code that writes one fighter's record but never the other's.

Input is the run.log of a capture made with
  tools/flycast_capture.py ... --reference-write-range 0x0c1fef8c 0x4800
(covers both actor records). With a Normal Mode fight and an idle
player 1, the writers unique to actor 1 are the CPU opponent's code.
"""
import argparse
import collections
import re

LINE = re.compile(r"\[vf3write\] TA (\d+) PC (\w+) PR (\w+) (\w+)/\d+ = (\w+)")
# Actor 0 is at 0x0C1FEFE4 and actor 1 at 0x0C20138C (stride 0x23A8).
BASES, SIZE = (0x0C1FEFE4, 0x0C20138C), 0x23A8


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log")
    parser.add_argument("--from-ta", type=int, default=880, help="skip match setup")
    parser.add_argument("--field", type=lambda v: int(v, 0), action="append", default=[],
                        help="also print the values written at this actor offset")
    args = parser.parse_args()
    writes = [collections.defaultdict(list), collections.defaultdict(list)]
    with open(args.log, errors="replace") as log:
        for line in log:
            match = LINE.match(line)
            if not match or int(match[1]) < args.from_ta:
                continue
            address = int(match[4], 16)
            actor = next((i for i, base in enumerate(BASES) if 0 <= address - base < SIZE), None)
            if actor is None:
                continue
            offset = address - BASES[actor]
            writes[actor][offset, match[2], match[3]].append((int(match[1]), int(match[5], 16)))
    player = {pc for _, pc, _ in writes[0]}
    for pc in sorted({pc for _, pc, _ in writes[1]} - player):
        keys = [key for key in writes[1] if key[1] == pc]
        print(pc, sum(len(writes[1][k]) for k in keys), "pr", sorted({k[2] for k in keys})[:4],
              "offsets", [hex(o) for o in sorted({k[0] for k in keys})[:12]])
    for field in args.field:
        for actor in (0, 1):
            for (offset, pc, pr), values in sorted(writes[actor].items()):
                if offset == field:
                    print(f"actor {actor} +{field:#x} pc {pc} pr {pr} n={len(values)}",
                          [(ta, hex(v)) for ta, v in values[:8]])


if __name__ == "__main__":
    main()
