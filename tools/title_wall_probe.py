#!/usr/bin/env python3
"""Report the wall selector and alpha updates from paired Flycast state PCs.

Capture 0x0c08b24e and 0x0c08b2b6 with --reference-state-pc-series, then
pass their directory to this tool. Each pair is one wall draw. The recorder
stores the PC after the watched instruction, hence the 0c08b250/2b8 names.
"""
import argparse
from pathlib import Path
import struct

from state_ram import entry_ram, entry_registers


def word(ram, address):
    return struct.unpack_from('<I', ram, address & 0xffffff)[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    args = parser.parse_args()
    entries = sorted(args.directory.glob('reference_state.bin.0c08b250.*'))
    for entry in entries:
        exit_state = entry.with_name(entry.name.replace('0c08b250', '0c08b2b8'))
        if not exit_state.exists():
            continue
        _, regs = entry_registers(entry)
        try:
            before = entry_ram(entry)
            after = entry_ram(exit_state)
        except SystemExit:
            print(f'{entry.name[-6:]}: incomplete state pair')
            continue
        camera = word(before, 0x0c29bba4)
        eye = struct.unpack_from('<3f', before, (camera & 0xffffff) + 0x10)
        old = struct.unpack_from('<2f', before, 0x0f71c8)
        new = struct.unpack_from('<2f', after, 0x0f71c8)
        print(f'{entry.name[-6:]} wall={regs[14]} selector={regs[0]} '
              f'eye=({eye[0]:.6f},{eye[1]:.6f},{eye[2]:.6f}) '
              f'alpha={old} -> {new}')


if __name__ == '__main__':
    main()
