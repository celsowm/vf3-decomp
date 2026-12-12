#!/usr/bin/env python3
"""Render a Dreamcast twiddled HUD atlas or canvas for offline inspection."""

import argparse
from pathlib import Path
import struct

from PIL import Image

CELL_TABLE_OFFSET = 0x0c11abb0 - 0x0c010000


def cells(image, texture_id, count):
    for index in range(count):
        texture, x, y, width, height = struct.unpack_from(
            "<H4B", image, CELL_TABLE_OFFSET + 6 * index)
        if (texture_id is None or texture == texture_id) and width and height:
            yield 0x4000 + index, texture, (x * 8, y * 8, width * 8, height * 8)


def expand5(value):
    return (value << 3) | (value >> 2)


def morton_axis(side):
    bits = side.bit_length() - 1
    return [sum((value >> bit & 1) << (2 * bit) for bit in range(bits))
            for value in range(side)]


def untwiddle(data, side):
    interleave = morton_axis(side)
    packed = struct.unpack(f"<{side * side}H", data)
    pixels = bytearray()
    for y in range(side):
        for x in range(side):
            word = packed[interleave[y] | (interleave[x] << 1)]
            pixels.extend((expand5(word >> 10 & 31), expand5(word >> 5 & 31),
                           expand5(word & 31), 255 if word & 0x8000 else 0))
    return Image.frombytes("RGBA", (side, side), bytes(pixels))


def untwiddle_yuv422(data, side):
    interleave = morton_axis(side)
    pixels = bytearray()
    for y in interleave:
        for x in range(0, side, 2):
            left = (y | (interleave[x] << 1)) * 2
            right = (y | (interleave[x + 1] << 1)) * 2
            u, v = data[left] - 128, data[right] - 128
            # Dreamcast YUV422 stores U and V on adjacent horizontal texels.
            # Match the reference converter's division toward zero.
            rgb_offsets = (int(v * 11 / 8), -int((u * 11 + v * 22) / 32), int(u * 110 / 64))
            for luma in (data[left + 1], data[right + 1]):
                pixels.extend(max(0, min(255, luma + offset)) for offset in rgb_offsets)
    return Image.frombytes("RGB", (side, side), bytes(pixels))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("atlas", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--offset", type=lambda value: int(value, 0), default=0)
    parser.add_argument("--side", type=int, default=512)
    parser.add_argument("--format", choices=("argb1555", "yuv422"), default="argb1555")
    parser.add_argument("--flip-y", action="store_true", help="orient increasing V upwards")
    parser.add_argument("--grid", type=int, help="overlay coordinate marks every N texels")
    parser.add_argument("--cells", type=lambda value: -1 if value == "all" else int(value, 0),
                        help="list retail cell IDs for this texture table index")
    parser.add_argument("--image", type=Path, default=Path("extract/exe/1ST_READ.unsc.bin"))
    parser.add_argument("--refs", type=lambda value: int(value, 0), nargs="+",
                        help="list aligned occurrences of these cell IDs in the retail image")
    parser.add_argument("--pvr", type=Path, help="locate the atlas page in a PVR dump")
    args = parser.parse_args()
    if args.offset < 0 or args.side < 1 or args.side & (args.side - 1):
        parser.error("require a nonnegative offset and power-of-two side")
    blob = args.atlas.read_bytes()
    data = blob[args.offset:args.offset + 2 * args.side ** 2]
    if len(data) != 2 * args.side ** 2:
        parser.error("atlas range exceeds the file")
    if args.format == "yuv422":
        if args.side < 2:
            parser.error("YUV422 requires at least two texels per row")
        image = untwiddle_yuv422(data, args.side)
    else:
        image = untwiddle(data, args.side)
    if args.flip_y:
        image = image.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
    if args.grid:
        from PIL import ImageDraw
        draw = ImageDraw.Draw(image)
        for line in range(0, args.side, args.grid):
            draw.line((line, 0, line, args.side), fill="cyan")
            draw.line((0, line, args.side, line), fill="cyan")
            draw.text((line + 2, 0), str(line), fill="cyan")
            draw.text((0, line + 2), str(line), fill="cyan")
    image.save(args.output)
    if args.cells is not None:
        requested = None if args.cells < 0 else args.cells
        for cell_id, texture, (x, y, width, height) in cells(args.image.read_bytes(), requested, 541):
            print(f"{cell_id:04x} {texture:04x} {x:3} {y:3} {width:3} {height:3}")
    if args.refs:
        binary = args.image.read_bytes()
        for cell_id in args.refs:
            word = struct.pack("<H", cell_id)
            offsets = (offset for offset in range(0, len(binary) - 1, 2)
                       if binary[offset:offset + 2] == word)
            print(f"{cell_id:04x}: " + " ".join(f"{0x8c010000 + off:08x}" for off in offsets))
    if args.pvr:
        dump = args.pvr.read_bytes()
        registers, vram_size = struct.unpack_from("<II", dump)
        vram = dump[8 + registers:8 + registers + vram_size]
        address = vram.find(data)
        if address < 0:
            raise SystemExit("atlas page not found in VRAM")
        print(f"file +0x{args.offset:06x} -> VRAM 0x{address:06x}, {len(data)} identical bytes")


if __name__ == "__main__":
    main()
