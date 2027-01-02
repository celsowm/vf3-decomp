#!/usr/bin/env python3
"""Write the disc's pictures as PNG files, to enlarge or repaint them.

    python tools/export_art.py extract/gamedata --out ~/Downloads/vf3-art

Folders: letters, screens, skies, fighters, heads and stages.  A file is
<DISC FILE>-<number>-<width>x<height>.png; keep the name (the size in it is
the original's) and the whole picture, since the game cuts its pieces out of
it by position.  Transparency is kept.  Needs numpy and Pillow.  The pictures
are game art: keep them out of the repository.
"""
import argparse
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

RGB1555, RGB565, ARGB4444, YUV422 = range(4)
TWIDDLED, VQ, RECTANGLE, TWIDDLED_RECTANGLE = 1, 3, 9, 13
LETTERS = {"CP_ASC", "CP_GM_E", "CP_GM_J", "CP_LIFE", "CP_PRC", "CP_PRCS", "CP_OPT"}


def twiddled(width, height):
    """Index of each texel, [row, column]."""
    side = min(width, height)
    x, y = np.arange(width), np.arange(height)
    bits = side.bit_length() - 1
    spread = lambda n: sum(((n >> i) & 1) << (2 * i) for i in range(bits))
    order = spread(y)[:, None] | spread(x)[None, :] << 1
    along = x[None, :] if width > height else y[:, None]
    return order + along // side * side * side


def colours(w, pixel):
    w = w.astype(np.uint32)
    five = lambda v: v << 3 | v >> 2
    if pixel == RGB1555:
        parts = (five(w >> 10 & 31), five(w >> 5 & 31), five(w & 31), (w >> 15) * 255)
    elif pixel == RGB565:
        g = w >> 5 & 63
        parts = (five(w >> 11), g << 2 | g >> 4, five(w & 31), np.full_like(w, 255))
    elif pixel == ARGB4444:
        parts = tuple((w >> s & 15) * 17 for s in (8, 4, 0, 12))
    else:
        w = w.astype(np.int64)
        luma, chroma = w >> 8, (w & 255) - 128
        u, v = np.repeat(chroma[:, ::2], 2, 1), np.repeat(chroma[:, 1::2], 2, 1)
        parts = (luma + v * 11 // 8, luma - (u * 11 + v * 22) // 32, luma + u * 110 // 64,
                 np.full_like(w, 255))
    return np.stack([np.clip(p, 0, 255) for p in parts], -1).astype(np.uint8)


def size_of(width, height, layout):
    return 2048 + width * height // 4 if layout == VQ else width * height * 2


def decode(data, offset, width, height, pixel, layout):
    if layout == VQ:
        book = np.frombuffer(data, "<u2", 1024, offset).reshape(256, 4)
        codes = np.frombuffer(data, np.uint8, width * height // 4, offset + 2048)
        blocks = codes[twiddled(width // 2, height // 2)]
        words = np.empty((height, width), np.uint16)
        for place, (dy, dx) in enumerate(((0, 0), (1, 0), (0, 1), (1, 1))):
            words[dy::2, dx::2] = book[blocks, place]
    else:
        words = np.frombuffer(data, "<u2", width * height, offset)
        words = words.reshape(height, width) if layout == RECTANGLE else words[twiddled(width, height)]
    return colours(words, pixel)


def save(image, folder, name):
    if not image[..., 3].any() or (image == image[0, 0]).all():
        return 0
    folder.mkdir(parents=True, exist_ok=True)
    Image.fromarray(image, "RGBA").save(folder / name)
    return 1


def pages(name, size):
    """CP_*.BIN has no header.  Gives (offset, width, height, colours, layout)."""
    if name.startswith("CP_SKY") or name.startswith("CP_ST"):
        side = 1024 if name.startswith("CP_SKY") else 512
        step = size_of(side, side, VQ)
        return [(at, side, side, RGB565, VQ) for at in range(0, size - step + 1, step)]
    if name == "CP_ASC":
        return [(0x00000, 256, 256, RGB1555, TWIDDLED), (0x20000, 256, 256, RGB1555, TWIDDLED),
                (0x28000, 1024, 64, RGB1555, TWIDDLED), (0x48000, 256, 256, RGB1555, TWIDDLED),
                (0x68000, 256, 256, RGB1555, TWIDDLED)]
    pixel = ARGB4444 if name.startswith("CP_PRC") else \
        YUV422 if name.startswith("CP_M_") and name != "CP_M_DUR" else RGB1555
    found, at = [], 0
    while size - at >= 256 * 256 * 2:
        side = 512 if size - at >= 512 * 512 * 2 else 256
        found.append((at, side, side, pixel, TWIDDLED))
        at += side * side * 2
    return found


def sheets(path, out):
    """These are stored bottom up."""
    data, name, count = path.read_bytes(), path.stem, 0
    folder = "skies" if name.startswith("CP_SKY") else "letters" if name in LETTERS else "screens"
    for i, (at, width, height, pixel, layout) in enumerate(pages(name, len(data))):
        image = decode(data, at, width, height, pixel, layout)
        count += save(image[::-1], out / folder, "%s-%02d-%dx%d.png" % (name, i, width, height))
    return count


def textures(path, out):
    model, data, count = path.read_bytes(), path.with_suffix(".TEX").read_bytes(), 0
    number, = struct.unpack_from("<H", model, 14)
    table, = struct.unpack_from("<I", model, 20)
    folder = {"ROB": "fighters", "MKA": "heads"}.get(path.stem[:3], "stages")
    for i in range(number):
        width, height, flags, offset, _ = struct.unpack_from("<HHIII", model, table + 16 * i)
        pixel, layout = flags & 255, flags >> 8 & 255
        if pixel > YUV422 or layout not in (TWIDDLED, VQ, RECTANGLE, TWIDDLED_RECTANGLE) or \
                offset + size_of(width, height, layout) > len(data):
            print("%s: texture %d has an unknown layout %x" % (path.name, i, flags), file=sys.stderr)
            continue
        image = decode(data, offset, width, height, pixel, layout)
        count += save(image, out / folder / path.stem, "%s-%02d-%dx%d.png" % (path.stem, i, width, height))
    return count


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("data", type=Path, help="extract/gamedata")
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args()
    out, count = args.out.expanduser(), 0
    for path in sorted(args.data.glob("CP_*.BIN")):
        count += sheets(path, out)
    for path in sorted(args.data.glob("*.POL")):
        if path.with_suffix(".TEX").exists():
            count += textures(path, out)
    print("%d pictures in %s" % (count, out))
    return 0 if count else 1


if __name__ == "__main__":
    sys.exit(main())
