#!/usr/bin/env python3
"""Inspect candidate float-vector blocks in VF3 stage collision (.CLI) files.

This is a structural aid, not a format decoder: it reports contiguous xyz-like
float runs with their bounds so candidate collision arrays can be compared
across stages. A candidate is not labeled as a floor, wall, or collision mesh.
"""
from __future__ import annotations

import argparse
import csv
import math
import struct
import sys
from pathlib import Path

from aica_state import load_state
from flycast_ram import DEFAULT_IMAGE_ADDRESS, locate_ram, read_ram
from flycast_trace_events import ADDRESS_MASK, events

def scan_float_blocks(data: bytes, min_triples: int, max_abs: float):
    """Yield (offset, points) for long runs of finite, bounded float triples."""
    blocks = []
    offset = 0
    limit = len(data) - 11
    while offset <= limit:
        point = struct.unpack_from("<fff", data, offset)
        if (max(abs(value) for value in point) >= 1e-12 and
                all(math.isfinite(value) and abs(value) <= max_abs
                    for value in point)):
            start = offset
            points = []
            cursor = offset
            while cursor <= limit:
                point = struct.unpack_from("<fff", data, cursor)
                if not all(math.isfinite(value) and abs(value) <= max_abs
                           for value in point):
                    break
                points.append(point)
                cursor += 12
            if len(points) >= min_triples:
                blocks.append((start, points))
                offset = cursor
                continue
        offset += 4
    return blocks


def bounds(points):
    return tuple((min(point[axis] for point in points),
                  max(point[axis] for point in points)) for axis in range(3))


def compare_height_map(data, offset, ram):
    pointer = struct.unpack("<I", read_ram(ram, 0x0c1b9610, 4))[0]
    if not pointer:
        raise ValueError("the captured stage has no height map")
    table = read_ram(ram, pointer, 128 * 128 * 4)
    source = data[offset:offset + len(table)]
    if len(source) != len(table):
        raise ValueError("CLI header grid exceeds the file")
    differences = [i for i in range(0, len(table), 4) if table[i:i+4] != source[i:i+4]]
    return pointer, differences, source, table


def loaded_height_map_image(data, offset, stage, image):
    if stage != 0x0c:
        return data
    # ST0C CLI loader writes these words from its literal pool at 0x8c068c3c.
    result = bytearray(data)
    for position, literal in ((0x288c, 0x0c068d34), (0xd08c, 0x0c068d2c)):
        source = literal - DEFAULT_IMAGE_ADDRESS
        result[offset + position:offset + position + 4] = image[source:source + 4]
    return result


def terrain_height(data, offset, x, z):
    gx, gz = (64 + 5 * max(-12.0, min(12.0, axis)) for axis in (x, z))
    ix, iz = int(gx), int(gz)
    sx, sz = gx - ix, gz - iz
    cell = offset + 4 * (128 * iz + ix)
    a, b = struct.unpack_from("<2f", data, cell)
    c, d = struct.unpack_from("<2f", data, cell + 128 * 4)
    return (a * (1 - sx) + b * sx) * (1 - sz) + (c * (1 - sx) + d * sx) * sz


def compare_height_trace(data, offset, trace):
    pending = []
    errors = []
    for tag, pc, registers in events(trace):
        if pc & ADDRESS_MASK != 0x0c068e0e:
            continue
        if tag == 0xfa30:
            pending.append(struct.unpack("<2f", struct.pack("<2I", *registers[25:27])))
        elif tag == 0xfa32 and pending:
            x, z = pending.pop()
            reference, = struct.unpack("<f", struct.pack("<I", registers[21]))
            errors.append(abs(terrain_height(data, offset, x, z) - reference))
    if not errors:
        raise ValueError("trace has no complete terrain height calls")
    return len(errors), max(errors)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cli", nargs="+", type=Path,
                        help="one or more extracted .CLI files")
    parser.add_argument("--min-triples", type=int, default=24,
                        help="minimum consecutive xyz triples (default: 24)")
    parser.add_argument("--max-abs", type=float, default=4096.0,
                        help="maximum absolute component to consider (default: 4096)")
    parser.add_argument("--csv", type=Path,
                        help="write block offsets, counts and bounds to CSV")
    parser.add_argument("--height-map-state", type=Path,
                        help="compare the complete retail height map with a Flycast state")
    parser.add_argument("--height-at", type=float, nargs=2, action="append", default=[],
                        metavar=("X", "Z"), help="probe unwrapped world coordinates")
    parser.add_argument("--height-trace", type=Path,
                        help="compare an unwrapped stage's grid lookup with its trace returns")
    parser.add_argument("--image", type=Path, default=Path("extract/exe/1ST_READ.unsc.bin"))
    args = parser.parse_args(argv)
    if (args.height_at or args.height_trace) and not args.height_map_state:
        parser.error("--height-at and --height-trace require --height-map-state")
    if args.min_triples < 1:
        parser.error("--min-triples must be positive")
    if not math.isfinite(args.max_abs) or args.max_abs <= 0:
        parser.error("--max-abs must be a positive finite number")

    rows = []
    ram = None
    if args.height_map_state:
        try:
            image = args.image.read_bytes()
            _, ram, _ = locate_ram(load_state(str(args.height_map_state)), image,
                                   DEFAULT_IMAGE_ADDRESS, None)
        except (OSError, ValueError) as exc:
            parser.error(str(exc))
    for path in args.cli:
        try:
            data = path.read_bytes()
        except OSError as exc:
            print(f"cli_scan: {path}: {exc}", file=sys.stderr)
            return 1
        if len(data) < 16 or struct.unpack_from("<I", data)[0] != 0x18:
            print(f"cli_scan: {path}: missing expected 0x18 header marker",
                  file=sys.stderr)
            return 1
        header = struct.unpack_from("<4I", data)
        if ram is not None:
            try:
                offset = header[1]
                pointer, differences, source, table = compare_height_map(data, offset, ram)
                print(f"{path.name}: 128x128 height map at file {offset:#x}, captured RAM {pointer:#x}")
                print(f"  {len(differences)} of 16384 words differ")
                for i in differences[:8]:
                    before, = struct.unpack_from("<f", source, i)
                    after, = struct.unpack_from("<f", table, i)
                    print(f"  grid ({i//4%128}, {i//512}): CLI {before:g}, RAM {after:g}")
                stage = ram[0x29b880] & 15
                if path.stem.upper() != f"ST{stage:02X}":
                    raise ValueError(f"Flycast state is using ST{stage:02X}")
                data = loaded_height_map_image(data, offset, stage, image)
                if data[offset:offset + len(table)] != table:
                    raise ValueError("grid still differs after the retail loader fixups")
                print("  loaded grid equals Flycast RAM byte for byte")
                if args.height_trace:
                    count, error = compare_height_trace(data, offset, args.height_trace)
                    print(f"  {count} terrain calls, maximum absolute error {error:.9g}")
                    if error > 3e-6:
                        raise ValueError("the lookup exceeds the comparison tolerance")
            except ValueError as exc:
                parser.error(f"{path}: {exc}")
            for x, z in args.height_at:
                print(f"  ({x:g}, {z:g}): {terrain_height(data, offset, x, z):.9g}")
            continue
        blocks = scan_float_blocks(data, args.min_triples, args.max_abs)
        print(f"{path.name}: {len(data)} bytes, header="
              f"{header[0]:#x} {header[1]:#x} {header[2]:#x} {header[3]:#x}, "
              f"{len(blocks)} candidate blocks")
        for index, (offset, points) in enumerate(blocks):
            box = bounds(points)
            print(f"  {index:03d} @0x{offset:06X} {len(points):5d} xyz  "
                  f"x=[{box[0][0]:.3f},{box[0][1]:.3f}] "
                  f"y=[{box[1][0]:.3f},{box[1][1]:.3f}] "
                  f"z=[{box[2][0]:.3f},{box[2][1]:.3f}]")
            rows.append((str(path), len(data), *header, index, offset,
                         len(points), *(value for axis in box for value in axis)))

    if args.csv:
        args.csv.parent.mkdir(parents=True, exist_ok=True)
        columns = ("file", "file_size", "header0", "header1", "header2",
                   "header3", "block", "offset", "triples", "x_min",
                   "x_max", "y_min", "y_max", "z_min", "z_max")
        with args.csv.open("w", newline="", encoding="utf-8") as output:
            writer = csv.writer(output)
            writer.writerow(columns)
            writer.writerows(rows)
        print(f"wrote {args.csv}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
