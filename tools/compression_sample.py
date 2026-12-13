#!/usr/bin/env python3
"""Estimate lossless compression from evenly spaced file samples.

This reads without modifying files. The zlib ratio is a coarse estimate, not
a guarantee of the size or runtime of NTFS compression or another codec.
"""
import argparse
from pathlib import Path
import zlib


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('files', type=Path, nargs='+')
    parser.add_argument('--sample-mib', type=int, default=4)
    parser.add_argument('--samples', type=int, default=8)
    args = parser.parse_args()
    size = args.sample_mib * 1024 * 1024
    for path in args.files:
        length = path.stat().st_size
        input_size = output_size = 0
        with path.open('rb') as stream:
            for index in range(args.samples):
                offset = max(0, length - size) * index // max(1, args.samples - 1)
                stream.seek(offset)
                block = stream.read(min(size, length))
                input_size += len(block)
                output_size += len(zlib.compress(block, 1))
        print(f'{path}: {length / 2**30:.2f} GiB, sampled {input_size / 2**20:.0f} MiB, '
              f'zlib-1 {100 * output_size / max(1, input_size):.1f}%')


if __name__ == '__main__':
    main()
