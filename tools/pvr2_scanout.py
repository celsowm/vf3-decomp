#!/usr/bin/env python3
"""Export the 16-bit PVR2 scanout from a captured register/VRAM snapshot.

Use a Flycast capture with rend.EmulateFramebuffer enabled. The read registers
choose the displayed buffer independently of the Tile Accelerator stream.
"""
from __future__ import annotations

import argparse
from pathlib import Path
import struct

from pvr2_render_frame import to_png


def load_state(path: Path) -> tuple[memoryview, memoryview]:
    state = path.read_bytes()
    if len(state) < 8:
        raise ValueError("truncated PVR2 header")
    reg_bytes, vram_bytes = struct.unpack_from("<II", state)
    if reg_bytes < 0x110 or vram_bytes != 0x800000 or len(state) != 8 + reg_bytes + vram_bytes:
        raise ValueError("invalid PVR2 register/VRAM snapshot")
    return memoryview(state)[8:8 + reg_bytes], memoryview(state)[8 + reg_bytes:]


def vram32_offset(address: int) -> int:
    return ((address & 0x3FFFFC) << 1) | ((address >> 20) & 4) | (address & 3)


def show_background(path: Path) -> None:
    regs, vram = load_state(path)
    param = struct.unpack_from("<I", regs, 0x20)[0]
    shadow = struct.unpack_from("<I", regs, 0x74)[0]
    depth, tag = struct.unpack_from("<fI", regs, 0x88)
    base = ((param & 0xF00000) + ((tag >> 3) & 0x1FFFFF) * 4) & 0x7FFFFF
    skip = (tag >> 24) & 7
    stride = 3 + skip * (2 if shadow & 0x100 and tag & 0x08000000 else 1)

    def words(start: int, count: int) -> str:
        return " ".join(f"{struct.unpack_from('<I', vram, vram32_offset(start + 4 * i))[0]:08x}"
                        for i in range(count))

    print(f"background tag {tag:08x}, depth {depth:g}, parameter base {base:06x}")
    print(f"  ISP/TSP/TCW: {words(base, 3)}")
    for i in range(3):
        vertex = base + 12 + ((tag & 7) + i) * stride * 4
        print(f"  vertex {i} at {vertex & 0x7FFFFF:06x}: {words(vertex, stride)}")


def scanout(path: Path) -> tuple[int, int, bytearray]:
    regs, vram = load_state(path)

    def reg(offset: int) -> int:
        return struct.unpack_from("<I", regs, offset)[0]

    control, size = reg(0x44), reg(0x5C)
    field1, field2 = reg(0x50), reg(0x54)
    depth, concat = (control >> 2) & 3, (control >> 4) & 7
    if depth not in (0, 1):
        raise ValueError("capture uses a scanout format other than 0555 or 565")
    width = ((size & 0x3FF) + 1) * 2
    height = ((size >> 10) & 0x3FF) + 1
    modulus = (((size >> 20) & 0x3FF) - 1) * 2
    address = field1
    if reg(0xD0) & 0x10:
        if width == modulus and field2 == field1 + width * 2:
            height *= 2
            modulus = 0
        elif reg(0x10C) & 0x400:
            address = field2
    elif not control & 0x800000:
        height = min(height, 240)

    if not control & 1 or reg(0xE8) & 8:
        border = reg(0x40)
        # Match the reference renderer's special case for a pure blue border.
        color = b"\x00\x00\x00" if border == 0xFF else (border & 0xFFFFFF).to_bytes(3, "big")
        return width, height, bytearray(color * (width * height))

    rgb = bytearray(width * height * 3)
    red_shift, green_mask, green_shift = (11, 63, 2) if depth else (10, 31, 3)
    green_concat = concat & 3 if depth else concat
    for y in range(height):
        for x in range(width):
            # pvr_map32 maps the scanout's 32-bit aperture to the recorded
            # interleaved VRAM64 view. The 16-bit read aligns after mapping.
            offset = vram32_offset(address & ~1)
            pixel = vram[offset] | (vram[offset + 1] << 8)
            target = (y * width + x) * 3
            rgb[target] = (((pixel >> red_shift) & 31) << 3) | concat
            rgb[target + 1] = (((pixel >> 5) & green_mask) << green_shift) | green_concat
            rgb[target + 2] = ((pixel & 31) << 3) | concat
            address += 2
        address += modulus * 2
    return width, height, rgb


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("out", type=Path, help="destination PPM")
    parser.add_argument("--png", action="store_true", help="also write a PNG with Pillow")
    parser.add_argument("--background", action="store_true", help="report PVR2 background-plane parameters")
    args = parser.parse_args()
    try:
        width, height, rgb = scanout(args.capture)
        args.out.write_bytes(f"P6\n{width} {height}\n255\n".encode("ascii") + rgb)
        if args.background:
            show_background(args.capture)
        if args.png and to_png(args.out) is None:
            raise ValueError("PNG export requires Pillow")
    except (OSError, ValueError) as error:
        parser.exit(2, f"pvr2_scanout: {error}\n")
    print(f"{width}x{height} scanout written to {args.out}")


if __name__ == "__main__":
    main()
