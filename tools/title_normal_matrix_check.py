#!/usr/bin/env python3
"""Compare a title actor's model-view normal basis with a Flycast checkpoint.

Capture the port with VF3_TITLE_POSE_TRACE=1 and --camera-trace, then pass
the register capture at 0x0c057062, the pose log and the camera CSV. The
actor and attachment must correspond to the captured normal-UV call.
"""
import argparse
import csv
import math
from pathlib import Path

from flycast_fighter_links import reference_xf
from state_ram import entry_registers


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('state', type=Path)
    parser.add_argument('pose_log', type=Path)
    parser.add_argument('camera_csv', type=Path)
    parser.add_argument('--actor', type=int, required=True)
    parser.add_argument('--attachment', type=int, required=True)
    parser.add_argument('--tolerance', type=float, default=1e-5)
    args = parser.parse_args()
    pc, _ = entry_registers(args.state)
    reference = reference_xf(args.state, pc)
    prefix = f'title matrices actor={args.actor} '
    line = next(line for line in args.pose_log.read_text().splitlines() if line.startswith(prefix))
    values = list(map(float, line[len(prefix):].split()))
    world = values[args.attachment * 16:(args.attachment + 1) * 16]
    if len(world) != 16:
        raise ValueError('missing attachment matrix')
    with args.camera_csv.open(newline='') as f:
        camera = list(csv.DictReader(f))[-1]
    yaw, pitch = (int(camera[key]) * 2 * math.pi / 65536 for key in ('yaw', 'pitch'))
    sy, cy, sp, cp = math.sin(yaw), math.cos(yaw), math.sin(-pitch), math.cos(-pitch)
    view = (cy, -sy * sp, sy * cp, 0, 0, cp, sp, 0,
            -sy, -cy * sp, cy * cp, 0, 0, 0, 0, 1)
    result = [sum(view[k * 4 + row] * world[col * 4 + k] for k in range(4))
              for col in range(4) for row in range(4)]
    for name, matrix in (('world', world), ('view * world', result)):
        errors = [abs(matrix[col * 4 + row] - reference[col * 4 + row])
                  for col in range(3) for row in range(2)]
        print(f'{name}: max normal XY basis error {max(errors):.9g}')
        print('  basis:', ' '.join(f'{matrix[col * 4 + row]:.6f}'
                                   for col in range(3) for row in range(2)))
    print('reference:', ' '.join(f'{reference[col * 4 + row]:.6f}'
                                 for col in range(3) for row in range(2)))
    if max(abs(result[col * 4 + row] - reference[col * 4 + row])
           for col in range(3) for row in range(2)) > args.tolerance:
        raise SystemExit('model-view basis differs from the reference checkpoint')


if __name__ == '__main__':
    main()
