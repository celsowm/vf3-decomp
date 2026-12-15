#!/usr/bin/env python3
"""Check the two front standing counter rows against a Flycast damage checkpoint."""

import argparse
import itertools
import struct
from pathlib import Path

from state_ram import RAM_BASE, entry_ram, entry_registers


def front_row(read, attacker, defender, group):
    hit_flags = read(attacker + 0x1a24)
    side = ((hit_flags >> 31) ^ ((read(attacker) ^ read(defender)) >> 25) ^
            (read(defender + 0x48) >> 10)) & 1
    table_id = hit_flags & 0xff
    table = read(0x0c10675c + 4 * table_id)
    index = 8 * group + side
    return table_id, index, read(table + 4 * index)


def fall_reaction(read, attacker, defender, motion):
    clearance = (read(defender + 0x434, 'f') - read(attacker + 0x15dc, 'f'))
    clearance, = struct.unpack('<f', struct.pack('<f', clearance))
    cut = read(0x0c074ad8, 'f')
    if motion == 0x60f and not clearance > cut:
        motion = 0x1a3
    return motion, clearance


def audit_height_cases(path: Path) -> None:
    count = 0
    for case, line in enumerate(path.read_text(encoding='ascii').splitlines()):
        fields = line.split()
        if not fields or int(fields[6], 16) != 4:
            continue
        attacker, defender = (int(value, 16) for value in fields[4:6])
        blob = path.with_name(fields[74]).read_bytes()
        windows = [(int(fields[start], 16), int(fields[start + 1], 16))
                   for start in range(76, 76 + 2 * int(fields[75]), 2)]
        offsets = list(itertools.accumulate((size for _, size in windows), initial=0))

        def read(address, fmt='I'):
            for (base, size), offset in zip(windows, offsets):
                if base <= address and address + struct.calcsize('<' + fmt) <= base + size:
                    return struct.unpack_from('<' + fmt, blob, offset + address - base)[0]
            raise ValueError(f'case {case} has no RAM at {address:#010x}')

        flags = read(defender + 0x48)
        if flags & 0x10000060 or read(defender + 0x4c) & 0x100 or read(defender + 0x61, 'B') == 12:
            continue
        if read(defender + 0x50) & 0x80000000:
            continue
        table, row, motion = front_row(read, attacker, defender, 4)
        if motion != 0x60f:
            continue
        result, clearance = fall_reaction(read, attacker, defender, motion)
        expected = int(fields[37], 16)
        if result != expected:
            raise ValueError(f'case {case}: predicted {result:#06x}, retail returned {expected:#06x}')
        print(f'{path.name} case {case}: table={table} row={row} clearance={clearance:.7f} '
              f'motion={motion:#06x} returned={result:#06x}')
        count += 1
    if not count:
        raise ValueError('no front group 4 rows with motion 0x60f')


def audit(path: Path) -> None:
    pc, regs = entry_registers(path)
    if pc != 0x0c076934:
        raise ValueError('expected the checkpoint at the life routine call (0x0c076932)')
    ram = entry_ram(path)

    def read(address: int, fmt: str = 'I') -> int:
        return struct.unpack_from('<' + fmt, ram, (address & 0x1fffffff) - RAM_BASE)[0]

    stack = regs[15]
    defender, attacker = read(stack + 0xac), read(stack + 0xb0)
    damage = read(stack + 0x54)
    life = read(defender + 0x46, 'H')
    hit_flags = read(attacker + 0x1a24)
    active_flags = read(defender + 0x48)
    secondary_flags = read(defender + 0x4c)
    stance = read(defender + 0x50)
    if damage != regs[6] or not (0 < damage < life) or read(defender + 0x61, 'B') == 12:
        raise ValueError('expected a nonlethal hit on the standard reaction table')
    if active_flags & 0x1a12_8060 or secondary_flags & 0x2000_0100 or stance & 0x8000_0000:
        raise ValueError('defender takes a different reaction path')

    # The light path at 0x0c0761ce queues with 0x0e000000. The authored
    # knockdown bit sends the other hit to 0x0c0763cc with group 4.
    if hit_flags == 0x8000_0000 and damage < 30 and read(stack + 0x50) == 3:
        group, prefix = 3, 0x0e00_0000
    elif hit_flags == 0x4400_0001:
        group, prefix = 4, 0x0a00_0000
    else:
        raise ValueError(f'unsupported standing counter flags {hit_flags:#010x}')

    # 0x0c074bf8..0x0c074c88 uses only these bits for the two front cases.
    table_id, index, motion = front_row(read, attacker, defender, group)
    height_detail = ''
    if motion == 0x60f:
        motion, clearance = fall_reaction(read, attacker, defender, motion)
        height_detail = f' clearance={clearance:.7f}'
    queued = read(defender + 0x34)
    print(f'{path.parent.name}: damage={damage} life={life} table={table_id} row={index} '
          f'motion={motion:#06x} queued={queued:#010x}{height_detail}')
    if prefix + motion != queued:
        raise ValueError(f'queued reaction differs from table result {prefix + motion:#010x}')


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('checkpoints', type=Path, nargs='*')
    parser.add_argument('--height-cases', type=Path, action='append', default=[])
    args = parser.parse_args()
    if not (args.checkpoints or args.height_cases):
        parser.error('supply a damage checkpoint or --height-cases')
    for path, check in [(p, audit) for p in args.checkpoints] + [(p, audit_height_cases) for p in args.height_cases]:
        try:
            check(path)
        except (OSError, ValueError, struct.error) as error:
            parser.exit(1, f'{path}: {error}\n')


if __name__ == '__main__':
    main()
