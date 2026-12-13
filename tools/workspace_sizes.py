#!/usr/bin/env python3
"""List immediate workspace children by file size; never deletes files.

    python tools/workspace_sizes.py extract/analysis --top 30

Sizes are logical file sizes, not allocated disk space. Symlinks and Windows
junctions are not followed, and inaccessible paths are reported separately.
"""
import argparse
import os
from pathlib import Path


def measure(path):
    total = files = errors = 0
    stack = [path]
    while stack:
        current = stack.pop()
        try:
            with os.scandir(current) as entries:
                for entry in entries:
                    try:
                        if entry.is_symlink() or entry.is_junction():
                            continue
                        if entry.is_dir(follow_symlinks=False):
                            stack.append(entry.path)
                        elif entry.is_file(follow_symlinks=False):
                            total += entry.stat(follow_symlinks=False).st_size
                            files += 1
                    except OSError:
                        errors += 1
        except OSError:
            errors += 1
    return total, files, errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('path', type=Path, nargs='?', default=Path('.'))
    parser.add_argument('--top', type=int, default=30)
    args = parser.parse_args()
    rows = []
    for path in args.path.iterdir():
        if path.is_symlink() or path.is_junction():
            continue
        if path.is_dir():
            size, files, errors = measure(path)
        else:
            size, files, errors = path.stat().st_size, 1, 0
        rows.append((size, files, errors, path))
    for size, files, errors, path in sorted(rows, reverse=True)[:args.top]:
        print(f'{size / 2**30:9.3f} GiB  {files:7d} files  {errors:3d} errors  {path}')


if __name__ == '__main__':
    main()
