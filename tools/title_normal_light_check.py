#!/usr/bin/env python3
"""Compare a captured projected-normal mesh's vertex intensity with the port.

The captured 0x0c057060 call provides the source normals and packed UVs.
The TA retains those packed UVs, allowing unique matches to the intensity
sent by the retail strip writer. The port pose log supplies the world matrix.
"""
import argparse
from collections import defaultdict
from pathlib import Path
import struct

from state_ram import entry_ram, entry_registers


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('entry', type=Path)
    parser.add_argument('exit', type=Path)
    parser.add_argument('ta_log', type=Path)
    parser.add_argument('pose_log', type=Path)
    parser.add_argument('--actor', type=int, required=True)
    parser.add_argument('--attachment', type=int, required=True)
    parser.add_argument('--light', type=float, nargs=3, required=True)
    args = parser.parse_args()
    _, regs = entry_registers(args.entry)
    before, after = entry_ram(args.entry), entry_ram(args.exit)
    source, count = regs[4] & 0xffffff, regs[6]
    target, = struct.unpack_from('<I', before, 0x16b8b8)
    target &= 0xffffff
    prefix = f'title matrices actor={args.actor} '
    line = next(line for line in args.pose_log.read_text().splitlines() if line.startswith(prefix))
    matrices = list(map(float, line[len(prefix):].split()))
    matrix = matrices[16 * args.attachment:16 * (args.attachment + 1)]
    known = defaultdict(list)
    for i in range(count):
        nx, ny, nz = struct.unpack_from('<3f', before, source + i * 24 + 12)
        world = [matrix[axis] * nx + matrix[4 + axis] * ny + matrix[8 + axis] * nz
                 for axis in range(3)]
        expected = 0.5 + max(0.0, sum(a * b for a, b in zip(world, args.light)))
        uv, = struct.unpack_from('<I', after, target + 8 * i)
        known[uv].append(expected)
    errors = []
    for line in args.ta_log.open():
        fields = line.split()
        if len(fields) < 11 or fields[1] not in ('0c056f24', '0c056f64'):
            continue
        uv = int(fields[7], 16)
        if len(known[uv]) != 1:
            continue
        intensity, = struct.unpack('<f', struct.pack('<I', int(fields[9], 16)))
        if not 0 <= intensity < 3:
            continue
        errors.append(abs(intensity - known[uv][0]))
    if not errors:
        raise SystemExit('no unique matching projected-normal vertices')
    errors.sort()
    print(f'{len(errors)} matches; mean absolute intensity error {sum(errors)/len(errors):.6g}; '
          f'median {errors[len(errors)//2]:.6g}; max {errors[-1]:.6g}; '
          f'within 0.002: {sum(e <= .002 for e in errors)}')


if __name__ == '__main__':
    main()
