#!/usr/bin/env python3
"""Check the recovered vertex light against a captured TA frame.

Retail (0x0C0487A0) sends textured strips in intensity mode; the base
intensity of each vertex should be AMBIENT + max(0, dot(normal, light)).
The TA vertex keeps the POL record's exact u,v bits, which joins it to the
normals in the given POL files.  Reports, per header writer, how many
vertices with a known u,v match one of those normals.

    python tools/ta_light_check.py DIR/reference_draws.txt.ta 277 \
        extract/gamedata/ST0C.POL extract/gamedata/ST0C_E.POL
"""

import argparse
import collections
import math
from pathlib import Path
import struct

LIGHT = (-0.3369, 0.9415, 0.0)  # world x, y, z
AMBIENT = 0.5


def normals_by_uv(paths):
    """Index every 32-byte position/normal/uv record with a unit normal."""
    result = collections.defaultdict(set)
    for path in paths:
        data = path.read_bytes()
        for offset in range(0, len(data) - 31, 4):
            normal = struct.unpack_from("<3f", data, offset + 12)
            length = sum(value * value for value in normal)
            if 0.98 < length < 1.02:
                result[data[offset + 24:offset + 32]].add(normal)
    return result


def vertices(path, frame):
    """Yield (writer, uv bytes, base intensity) of intensity-mode vertices."""
    writer, skip = None, 0
    with path.open() as stream:
        for line in stream:
            fields = line.split()
            if int(fields[0]) != frame or len(fields) < 11:
                continue
            words = [int(word, 16) for word in fields[3:11]]
            if skip:
                skip -= 1
                continue
            kind = words[0] >> 29
            if kind == 4:
                colour = words[0] >> 4 & 3
                skip = int(bool(words[0] & 8) and colour == 2 and bool(words[0] & 4))
                textured_intensity = colour >= 2 and words[0] & 8 and not words[0] & 1
                writer = f"{fields[1]}/{fields[2]}" if textured_intensity else None
            elif kind == 7 and writer:
                yield (f"{fields[1]}/{fields[2]} after {writer}",
                       struct.pack("<2I", words[4], words[5]),
                       struct.unpack("<f", struct.pack("<I", words[6]))[0])
            else:
                writer = None


def predicted(normal):
    return AMBIENT + max(0.0, sum(a * b for a, b in zip(LIGHT, normal)))


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("log", type=Path)
    parser.add_argument("frame", type=int)
    parser.add_argument("models", type=Path, nargs="+")
    parser.add_argument("--tolerance", type=float, default=0.002)
    args = parser.parse_args()
    known = normals_by_uv(args.models)
    totals = collections.defaultdict(lambda: [0, 0, 0.0])
    for writer, uv, intensity in vertices(args.log, args.frame):
        if uv not in known:
            continue
        error = min(abs(predicted(normal) - intensity) for normal in known[uv])
        row = totals[writer]
        row[0] += 1
        row[1] += error <= args.tolerance
        row[2] = max(row[2], intensity)
    for writer, (count, matched, high) in sorted(totals.items(), key=lambda item: -item[1][0]):
        print(f"{writer}: {matched}/{count} within {args.tolerance}, max intensity {high:.3f}")
    count = sum(row[0] for row in totals.values())
    matched = sum(row[1] for row in totals.values())
    print(f"total {matched}/{count}")


if __name__ == "__main__":
    main()
