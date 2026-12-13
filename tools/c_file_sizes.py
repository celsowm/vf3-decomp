#!/usr/bin/env python3
"""Inventory C source line counts without including third-party tools."""
import argparse
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('roots', nargs='*', type=Path, default=[Path('src'), Path('tests')])
    parser.add_argument('--minimum', type=int, default=1001)
    parser.add_argument('--top', type=int, default=40)
    args = parser.parse_args()
    rows = []
    for root in args.roots:
        for path in root.rglob('*.c'):
            with path.open(encoding='utf8', errors='replace') as stream:
                lines = sum(1 for _ in stream)
            if lines >= args.minimum:
                rows.append((lines, path.as_posix()))
    rows.sort(reverse=True)
    print(f'{len(rows)} C files with at least {args.minimum} lines')
    for lines, path in rows[:args.top]:
        print(f'{lines:8d} {path}')


if __name__ == '__main__':
    main()
