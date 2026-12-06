#!/usr/bin/env python3
"""Inspect the fighter's first display pass (retail 0x8c0b1550)."""

import argparse
from pathlib import Path
import struct

from aica_state import load_state
from flycast_pol_node_match import address, read_u32
from flycast_ram import DEFAULT_IMAGE_ADDRESS, locate_ram, read_ram

# 0x8c0b1828–0x8c0b1880. These rows use separate model selectors.
DIRECT_ROWS = frozenset((1, 5, 9, 14, 17))
POP_ROWS = frozenset((2, 6, 10, 15))
PUSH_BEFORE = frozenset((2, 6))
PUSH_AFTER = frozenset((0, 11))


def fighter_links(ram, actor):
    mode = read_ram(ram, actor + 0x60, 1)[0]
    model = read_u32(ram, 0x0c10f6d0 + 4 * mode)
    node = read_u32(ram, 0x0c2a1c3c + 4 * model)
    cursor = node
    for row in range(18):
        words = struct.unpack("<13I", read_ram(ram, node, 52)) if node else (0,) * 13
        yield row, node, 0 if row in DIRECT_ROWS else words[1]
        if row in (1, 5, 9):
            if row in (5, 9):
                node = cursor
                words = struct.unpack("<13I", read_ram(ram, node, 52))
            cursor = words[12]
        elif row == 11 and node:
            node = words[11]
            cursor = read_u32(ram, node + 48)
        elif row == 13:
            node = cursor
        elif row not in (14, 16, 17) and node:
            node = words[11]


def indexed_strips(data, start, report=None):
    """Read the first-pass fighter's signed indexed strips."""
    cursor = start
    while True:
        opcode, parameter = struct.unpack_from("<Hh", data, cursor)
        if report:
            report(cursor, opcode, parameter)
        if opcode & 0x8000:
            return
        if opcode == 0:
            cursor += 2
        elif opcode == 0x02:
            cursor += 20
        elif opcode == 0x0e:
            cursor += 16
        elif opcode in (0x08, 0x09, 0x0b):
            cursor += 4
        elif opcode in (0x11, 0x15):
            cursor += 4
            count, = struct.unpack_from("<H", data, cursor)
            cursor += 2
            stride = 6 if opcode == 0x11 else 2
            for _ in range(count):
                length, = struct.unpack_from("<h", data, cursor)
                cursor += 2
                corners = list(struct.iter_unpack("<3h" if stride == 6 else "<h",
                                                   data[cursor:cursor + abs(length) * stride]))
                if len(corners) != abs(length):
                    raise ValueError("truncated indexed strip")
                cursor += abs(length) * stride
                yield opcode, length, corners
        else:
            raise ValueError(f"command {opcode:04x} at {cursor:#x}, parameter {parameter:#x}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("state", type=Path)
    parser.add_argument("--actor", type=address, required=True)
    parser.add_argument("--image", type=Path, default=Path("extract/exe/1ST_READ.unsc.bin"))
    parser.add_argument("--pol", type=Path, help="compare live vertex records with this POL")
    parser.add_argument("--commands", type=int, default=0, help="dump this many command halfwords")
    parser.add_argument("--strips", action="store_true", help="decode raw POL indexed strips")
    parser.add_argument("--opcodes", action="store_true", help="show indexed stream command offsets")
    parser.add_argument("--queue", action="store_true",
                        help="show the source attachment rows of signed references")
    parser.add_argument("--rows", type=int, nargs="+", help="select attachment rows")
    parser.add_argument("--basis", action="store_true", help="show the attachment matrix")
    args = parser.parse_args()
    if args.strips and not args.pol:
        parser.error("--strips requires --pol")
    if args.queue and (not args.strips or args.rows):
        parser.error("--queue requires --strips and the full attachment traversal")
    _, ram, _ = locate_ram(load_state(str(args.state)), args.image.read_bytes(),
                           DEFAULT_IMAGE_ADDRESS, None)
    pol = args.pol.read_bytes() if args.pol else None
    links = list(fighter_links(ram, args.actor))
    if pol:
        slots = struct.unpack_from("<I", pol, 0x10)[0]
        first_slot = struct.unpack_from("<I", pol, slots)[0]
        first_node = struct.unpack_from("<I", pol, first_slot)[0]
        base = links[0][1] - first_node
    table = read_u32(ram, 0x0c16b88c)
    print(f"GBR callbacks +16 {read_u32(ram, 0x0c16b890):08x}, "
          f"+20 {read_u32(ram, 0x0c16b894):08x}, command table {table:08x}")
    if table:
        print("dispatch " + " ".join(f"{i:02x}:{read_u32(ram, table + 4*i):08x}"
                                     for i in range(32)))
    source_rows = []
    queue_stack = []
    for row, node, record in links:
        if args.rows and row not in args.rows:
            continue
        print(f"{row:2}: node {node:08x} record {record:08x}", end="")
        if record & 0x0f000000 and not record & 1:
            fields = struct.unpack("<8I", read_ram(ram, record, 32))
            print("  " + " ".join(f"{word:08x}" for word in fields), end="")
            vertices, count, commands = fields[1:4]
            if pol:
                at = vertices - base
                live = read_ram(ram, vertices, 24 * count)
                equal = sum(live[i:i + 24] == pol[at+i:at+i + 24]
                            for i in range(0, len(live), 24))
                print(f"  POL vertices {equal}/{count}", end="")
                if args.strips:
                    def report(cursor, opcode, parameter):
                        print(f"\n    {cursor:05x}: {opcode:04x} {parameter & 0xffff:04x}",
                              end="")
                        if opcode == 2:
                            print(f" TSP={read_u32(ram, base + cursor + 12):08x}"
                                  f" TCW={read_u32(ram, base + cursor + 16):08x}", end="")
                    strips = list(indexed_strips(pol, commands - base,
                                                 report if args.opcodes else None))
                    live_commands = read_ram(ram, commands, vertices - commands)
                    if list(indexed_strips(live_commands, 0)) != strips:
                        raise ValueError(f"live and file strips differ for row {row}")
                    if args.queue:
                        if row in POP_ROWS:
                            del source_rows[queue_stack.pop():]
                        base_index = len(source_rows)
                        if row in PUSH_BEFORE:
                            queue_stack.append(base_index)
                        source_rows.extend([row] * count)
                        if row in PUSH_AFTER:
                            queue_stack.append(len(source_rows))
                        used_rows = set()
                        for _, _, corners in strips:
                            for index, *_ in corners:
                                index += base_index
                                if not 0 <= index < len(source_rows):
                                    raise ValueError(f"queue index out of bounds for row {row}")
                                used_rows.add(source_rows[index])
                        print(f"\n    queue base {base_index}, source rows {sorted(used_rows)}", end="")
                    for opcode in sorted({opcode for opcode, _, _ in strips}):
                        group = [(length, corners) for op, length, corners in strips
                                 if op == opcode]
                        indices = [corner[0] for _, strip in group for corner in strip]
                        triangles = sum(max(0, abs(length) - 2) for length, _ in group)
                        print(f"\n    {opcode:02x}: {len(group)} strips, {triangles} triangles, "
                              f"indices {min(indices)}..{max(indices)}, "
                              "indices and UV words match live", end="")
            if args.commands:
                words = struct.unpack(f"<{args.commands}H",
                                       read_ram(ram, commands, 2 * args.commands))
                print("\n    " + " ".join(f"{word:04x}" for word in words), end="")
        print()
        if args.basis:
            matrix = struct.unpack("<16f", read_ram(ram, args.actor + 0x180 + 64 * row, 64))
            print("    " + " ".join(f"{value:.5f}" for value in matrix))


if __name__ == "__main__":
    main()
