#!/usr/bin/env python3
"""Prepare directed Flycast RAM fixtures for ST0C's fall resolver."""

import argparse
import struct
from pathlib import Path

from aica_state import load_state
from flycast_ram import DEFAULT_IMAGE_ADDRESS, locate_ram, read_ram


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("state", type=Path)
    parser.add_argument("--image", type=Path, default=Path("extract/exe/1ST_READ.unsc.bin"))
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    image = args.image.read_bytes()
    _, ram, _ = locate_ram(load_state(str(args.state)), image, DEFAULT_IMAGE_ADDRESS, None)

    def word(address):
        return struct.unpack("<I", read_ram(ram, address, 4))[0]

    scene = 0x0c29b864
    if word(scene + 0x1c) & 15 != 12:
        parser.error("expected a state from ST0C")
    actor = word(0x0c29bb94) & 0x1fffffff
    if not word(actor) & 0x01000000:
        parser.error("the first actor is inactive")
    band_address = 0x0c10fcd4 + 12 * 4
    band, = struct.unpack_from("<I", image, band_address - DEFAULT_IMAGE_ADDRESS)
    args.out.mkdir(parents=True, exist_ok=True)
    for name, height, support in (("below", band - 1, 1), ("at", band, 1),
                                  ("above", band + 1, 1), ("supported", band - 1, 4)):
        words = {
            scene: word(scene) | 0x01000000,
            scene + 4: word(scene + 4) | 0x00400000,
            actor: word(actor) | 0x20000000,
            actor + 0x28: 0,
            actor + 0x434: height,
            actor + 0x13d0: word(actor + 0x13d0) | 1,
            actor + 0x1890: support,
        }
        (args.out / f"{name}.patch").write_text(
            "# Directed fall resolver input, applied at original 0x8C0BF50A.\n" +
            "".join(f"8c0bf50a {address:08x} {value:08x}\n" for address, value in words.items()),
            encoding="ascii")


if __name__ == "__main__":
    main()
