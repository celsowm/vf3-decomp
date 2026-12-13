#!/usr/bin/env python3
"""Compare projected-normal strip vertices from a TA log and an SDL trace.

The UV16 generated from the normal is the key. The SDL 960x540 aperture is
720x540 centered at x=120; reference TA coordinates use 640x480. A UV can
occur on several vertices, so matching chooses the closest projected point.
"""
import argparse
from collections import defaultdict
import math
from pathlib import Path
import re
import struct

TRACE = re.compile(r'normal vertex attachment=(\d+) source=(\d+) (?:texture=\d+ )?uv=([0-9a-f]+) '
                   r'x=([^ ]+) y=([^ ]+) invw=([^ ]+) light=([^ ]+)')


def floating(word):
    return struct.unpack('<f', struct.pack('<I', int(word, 16)))[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('ta_log', type=Path)
    parser.add_argument('port_log', type=Path)
    args = parser.parse_args()
    reference = defaultdict(list)
    for line in args.ta_log.open():
        fields = line.split()
        if len(fields) < 11 or fields[1] not in ('0c056f24', '0c056f64'):
            continue
        reference[int(fields[7], 16)].append((floating(fields[4]), floating(fields[5]),
                                              floating(fields[6])))
    errors, depth_errors = [], []
    for line in args.port_log.open():
        match = TRACE.fullmatch(line.strip())
        if not match:
            continue
        uv = int(match[3], 16)
        x, y, invw = map(float, (match[4], match[5], match[6]))
        x, y = (x - 120.0) / 1.125, y / 1.125
        if uv not in reference:
            continue
        rx, ry, rz = min(reference[uv], key=lambda p: (p[0] - x)**2 + (p[1] - y)**2)
        errors.append(math.hypot(rx - x, ry - y))
        depth_errors.append(abs(rz - invw))
    if not errors:
        raise SystemExit('no matched UV16 vertices')
    errors.sort()
    print(f'{len(errors)} UV16 matches; screen error in 640x480 pixels: '
          f'median {errors[len(errors)//2]:.4f}, max {errors[-1]:.4f}; '
          f'within 1 pixel {sum(e < 1 for e in errors)}; '
          f'max reciprocal-depth error {max(depth_errors):.6g}')


if __name__ == '__main__':
    main()
