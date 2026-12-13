#!/usr/bin/env python3
"""Which POL model slots take shadows in a captured TA frame.

Retail marks a shadow receiver with PCW bit 7 of the polygon header.  Each TA
vertex keeps the POL record's exact u,v bits, which joins it to the model slot
that holds that record; u,v pairs found in more than one slot are skipped.
Only opaque polygons (PCW top byte 0x80) are counted.

    python tools/ta_shadow_receivers.py extract/gamedata/ST0C.POL \
        DIR/reference_draws.txt.ta=277
"""

import argparse
import collections
from pathlib import Path
import struct

from pol_model_inventory import tagged_spans


def slots_by_uv(data):
    _, ends, aliases = tagged_spans(data)
    result = collections.defaultdict(set)
    for start, end in ends.items():
        for offset in range(start, end - 31, 4):
            normal = struct.unpack_from("<3f", data, offset + 12)
            if 0.98 < sum(value * value for value in normal) < 1.02:
                result[data[offset + 24:offset + 32]].add(aliases[start][0])
    return result


def count_vertices(log, frame, known):
    """Return {(is receiver, slot): vertex count} for one frame."""
    hits, receiver, skip = collections.Counter(), None, 0
    with log.open() as stream:
        for line in stream:
            fields = line.split()
            if len(fields) < 11 or int(fields[0]) != frame:
                continue
            words = [int(word, 16) for word in fields[3:11]]
            if skip:
                skip -= 1
                continue
            kind = words[0] >> 29
            if kind == 4:  # polygon header; some occupy two 32-byte blocks
                colour = words[0] >> 4 & 3
                skip = int(bool(words[0] & 8) and colour == 2 and bool(words[0] & 4))
                receiver = bool(words[0] & 0x80) if words[0] >> 24 == 0x80 else None
            elif kind == 7 and receiver is not None:
                slots = known.get(struct.pack("<2I", words[4], words[5]))
                if slots and len(slots) == 1:
                    hits[receiver, next(iter(slots))] += 1
            else:
                receiver = None
    return hits


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("model", type=Path)
    parser.add_argument("logs", nargs="+", metavar="LOG=TA")
    args = parser.parse_args()
    known = slots_by_uv(args.model.read_bytes())
    for spec in args.logs:
        log, _, frame = spec.rpartition("=")
        hits = count_vertices(Path(log), int(frame), known)
        for receiver, name in ((True, "receives"), (False, "does not")):
            print(f"TA {frame} {name}: " + " ".join(
                f"slot {slot}={count}" for (r, slot), count in sorted(hits.items()) if r == receiver))


if __name__ == "__main__":
    main()
