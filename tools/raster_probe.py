#!/usr/bin/env python3
"""Check the port's raster depth and shadow mask against retail coordinates.

Run vf3port with VF3_RASTER_DUMP=PREFIX first; it writes PREFIX.depth
(float32 view depth per pixel) and PREFIX.shadow (bit 0: darkened).  Probes
are retail 640x480 "x,y[,invW]" points, e.g. vertices from ta_draw_geom;
--mask paints the shadowed pixels over the port's capture.

    VF3_RASTER_DUMP=build/r build/vf3port.exe --title-field 384 --capture build/f.png
    python tools/raster_probe.py build/r 320,400,0.15 --mask build/f.png build/m.png
"""

import argparse
import array
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("prefix")
    parser.add_argument("points", nargs="*", metavar="x,y[,invW]")
    parser.add_argument("--size", type=int, nargs=2, default=(960, 540))
    parser.add_argument("--mask", type=Path, nargs=2, metavar=("CAPTURE", "OUT"))
    args = parser.parse_args()
    width, height = args.size
    depth = array.array("f", Path(args.prefix + ".depth").read_bytes())
    mask = Path(args.prefix + ".shadow").read_bytes()
    if len(depth) != width * height or len(mask) != width * height:
        raise SystemExit("dump does not match --size")
    scale = height / 480
    for point in args.points:
        values = [float(value) for value in point.split(",")]
        x = int((width - 640 * scale) / 2 + values[0] * scale)
        y = int(values[1] * scale)
        if not (0 <= x < width and 0 <= y < height):
            print(f"{point}: off screen")
            continue
        found = depth[y * width + x]
        line = f"{point}: depth {found:.4f} shadow {mask[y * width + x] & 1}"
        if len(values) > 2:
            line += f" retail {1 / values[2]:.4f} ratio {found * values[2]:.4f}"
        print(line)
    print(f"shadowed pixels {sum(value & 1 for value in mask)}")
    if args.mask:
        from PIL import Image
        image = Image.open(args.mask[0]).convert("RGB")
        overlay = Image.frombytes("L", (width, height), bytes(128 if v & 1 else 0 for v in mask))
        Image.composite(Image.new("RGB", image.size, (0, 255, 0)), image, overlay).save(args.mask[1])


if __name__ == "__main__":
    main()
