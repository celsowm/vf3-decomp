#!/usr/bin/env python3
"""Replay a captured front-end TA frame against a later Flycast scanout."""
import argparse
import os
from pathlib import Path
import subprocess
import sys

from intro_video_replay import verify_sdl
from pvr2_frame_diff import read_ppm
from pvr2_scanout import scanout
from ta_split import split


def classify_ties(command, out, reference):
    """Count differing pixels a neighbouring point-sampled texel reproduces."""
    probe = out / 'tie.ppm'
    images = {}
    for du in (0.0, 0.001, -0.001):
        for dv in (0.0, 0.001, -0.001):
            run = [command[0], command[1], command[2], probe, '--scanout']
            subprocess.run(run, check=True, stdout=subprocess.DEVNULL,
                           env=dict(os.environ, VF3_PVR_TEXEL_BIAS=f'{du},{dv}'))
            images[du, dv] = read_ppm(probe)[2]
    probe.unlink()
    base = images[0.0, 0.0]
    differ = [i for i in range(0, len(reference), 3) if base[i:i + 3] != reference[i:i + 3]]
    rest = [i for i in differ
            if all(image[i:i + 3] != reference[i:i + 3] for image in images.values())]
    worst = max((abs(base[i + k] - reference[i + k]) for i in rest for k in range(3)), default=0)
    print(f'texel-boundary ties: {len(differ) - len(rest)} of {len(differ)} differing pixels; '
          f'{len(rest)} others, largest channel error {worst}')


def main():
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('capture', type=Path)
    parser.add_argument('--ta', type=int, required=True)
    parser.add_argument('--scanout', type=int, required=True)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--rasterizer', type=Path, default=root / 'build/vf3pvr.exe')
    parser.add_argument('--sdl', type=Path)
    parser.add_argument('--ties', action='store_true',
                        help='classify differences caused by point-sampling texel boundaries')
    args = parser.parse_args()
    try:
        if args.ta < 0 or args.scanout <= args.ta:
            parser.error('scanout must be after a nonnegative TA index')
        state = args.capture / f'reference_pvr.bin.{args.scanout}'
        (ta_file,) = split(args.capture / 'reference_ta.bin', [args.ta], args.out)
        width, height, pixels = scanout(state)
        reference = args.out / 'reference.ppm'
        reference.write_bytes(f'P6\n{width} {height}\n255\n'.encode('ascii') + pixels)
        rendered, rendered_state = args.out / 'rendered.ppm', args.out / 'rendered.pvr'
        command = [args.rasterizer, ta_file, state, rendered, '--scanout']
        if args.sdl:
            command += ['--dump-pvr', rendered_state]
        subprocess.run(command, check=True)
        result = subprocess.run([sys.executable, root / 'tools/pvr2_frame_diff.py', rendered, reference])
        if result.returncode > 1:
            return result.returncode
        if args.ties:
            classify_ties(command, args.out, read_ppm(reference)[2])
        if args.sdl:
            w, h, rgb = read_ppm(rendered)
            verify_sdl(args.sdl, rendered_state, args.out / 'sdl.ppm', w, h, rgb)
        return result.returncode
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        print(f'frontend_video_replay: {exc}', file=sys.stderr)
        return 2


if __name__ == '__main__':
    raise SystemExit(main())
