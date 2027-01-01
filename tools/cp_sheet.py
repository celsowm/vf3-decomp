#!/usr/bin/env python3
"""Draw the game's 2D sheets (CP_*.BIN) as a PNG to see what they hold.

    python tools/cp_sheet.py extract/gamedata/CP_GM_E.BIN ... --out sheet.png

The sheets are twiddled 16-bit pages, 512 x 512 or 256 x 256, stored bottom
up.  Most are ARGB4444; try --format 1555 or 565 when the colours look wrong.
Needs numpy and Pillow.  The PNG holds game art: keep it out of the repository.
"""
import argparse
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw


def twiddled(side):
    """Index of each pixel of a side x side page."""
    n = np.arange(side)
    spread = sum(((n >> i) & 1) << (2 * i) for i in range(10))
    return spread[:, None] | (spread[None, :] << 1)


def colours(words, layout):
    w = words.astype(np.uint32)
    if layout == "4444":
        rgb = np.stack([(w >> s & 15) * 17 for s in (8, 4, 0)], -1)
        alpha = (w >> 12) * 17
    elif layout == "1555":
        rgb = np.stack([(w >> s & 31) * 255 // 31 for s in (10, 5, 0)], -1)
        alpha = (w >> 15) * 255
    else:
        rgb = np.stack([(w >> 11) * 255 // 31, (w >> 5 & 63) * 255 // 63,
                        (w & 31) * 255 // 31], -1)
        alpha = np.full(w.shape, 255, np.uint32)
    a = alpha[..., None]
    return ((rgb * a + 40 * (255 - a)) // 255).astype(np.uint8)


def pages(path, layout):
    words = np.fromfile(path, "<u2")
    side = 512 if len(words) >= 512 * 512 else 256
    order = twiddled(side)
    for start in range(0, len(words) - side * side + 1, side * side):
        page = words[start:start + side * side][order][::-1]
        yield Image.fromarray(colours(page, layout))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("files", nargs="+", type=Path)
    ap.add_argument("--out", type=Path, required=True)
    ap.add_argument("--format", choices=("4444", "1555", "565"),
                    default="4444")
    ap.add_argument("--columns", type=int, default=3)
    args = ap.parse_args()
    shown = [("%s %d" % (path.name, i), image) for path in args.files
             for i, image in enumerate(pages(path, args.format))]
    if not shown:
        sys.exit("no complete page in these files")
    columns = min(args.columns, len(shown))
    rows = (len(shown) + columns - 1) // columns
    sheet = Image.new("RGB", (columns * 516, rows * 528))
    for i, (name, image) in enumerate(shown):
        x, y = i % columns * 516, i // columns * 528
        ImageDraw.Draw(sheet).text((x + 2, y), name, fill=(255, 255, 0))
        sheet.paste(image, (x, y + 12))
    sheet.save(args.out)
    print(args.out, sheet.size)
    return 0


if __name__ == "__main__":
    sys.exit(main())
