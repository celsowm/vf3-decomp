#!/usr/bin/env python3
"""Compare the ARM7's cold boot between INIT and the first mailbox acknowledgment."""

import argparse
from collections import Counter
from pathlib import Path
from arm_trace import native_writes, records


SAMPLE_CYCLES = 4535


def reference_writes(path):
    for row in records(path):
        if row['store']:
            yield (row['callback_cycle'], row['address'], row['value'], row['size'], row['pc'])


def boot_window(writes):
    start = None
    window = []
    for clock, address, value, size, pc in writes:
        if address == 0x5c and value == 0x54494e49:
            start = clock
        if start is not None:
            window.append((clock - start, address, value, size, pc))
            if address == 0xb4 and value == 1:
                return window
    raise ValueError('missing INIT or mailbox acknowledgment')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reference', type=Path)
    parser.add_argument('native', type=Path)
    parser.add_argument('--limit', type=int, default=15)
    parser.add_argument('--pc', type=lambda value: int(value, 0), action='append', default=[])
    parser.add_argument('--skip-pc-range', nargs=2, type=lambda value: int(value, 0),
                        metavar=('FIRST', 'LAST'), action='append', default=[])
    args = parser.parse_args()
    try:
        windows = (('Flycast', boot_window(reference_writes(args.reference)), SAMPLE_CYCLES),
                   ('native', boot_window(native_writes(args.native)), 1))
    except (OSError, ValueError) as error:
        parser.exit(2, f'arm_boot_mailbox: {error}\n')
    for name, window, divisor in windows:
        window = [row for row in window if not any(lo <= row[-1] <= hi for lo, hi in args.skip_pc_range)]
        counts = Counter(pc for _, _, _, _, pc in window)
        print(f'{name}: {window[-1][0] / divisor:.2f} samples; {len(window)} stores')
        print('  ' + ', '.join(f'{pc:04x}: {count}' for pc, count in counts.most_common(args.limit)))
        for pc in args.pc:
            matches = [row for row in window if row[-1] == pc]
            for clock, address, value, size, _ in matches[:args.limit]:
                print(f'  +{clock / divisor:10.2f} {pc:04x} {address:06x}/{size} = {value:08x}')
        if args.skip_pc_range:
            for clock, address, value, size, pc in window[:args.limit]:
                print(f'  +{clock / divisor:10.2f} {pc:04x} {address:06x}/{size} = {value:08x}')


if __name__ == '__main__':
    main()
