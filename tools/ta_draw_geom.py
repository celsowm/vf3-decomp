#!/usr/bin/env python3
"""Attribute a frame's TA polygons to the game code that emitted them.

Input is reference_draws.txt.ta from `flycast_capture.py --reference-draw-tas`.
Lists the polygons (optionally only those inside a screen box) with their
TA list, writer PC/PR, ISP/TSP/texture words and stack return-address
candidates.  --group totals them by header/writer instead, --shadowed keeps
the shadow receivers (PCW bit 7) and --overlay draws the selection as a
wireframe over a scanout of the same frame.
"""

import argparse
from pathlib import Path
import struct


def polygons(path, frame):
    """Yield one dict per polygon header of the frame, with its vertices."""
    current, skip = None, 0
    with path.open() as stream:
        for line in stream:
            fields = line.split()
            if len(fields) < 11 or int(fields[0]) != frame:
                continue
            if skip:  # second half of a 64-byte TA parameter
                skip -= 1
                continue
            words = [int(word, 16) for word in fields[3:11]]
            kind, control = words[0] >> 29, words[0]
            colour = control >> 4 & 3
            if kind == 7 and current:
                skip = int(bool(current["words"][0] & 8) and
                           (current["words"][0] >> 4 & 3) == 1)
                current["vertices"].append(struct.unpack("<3f", struct.pack("<3I", *words[1:4])))
                current["writer"] = fields[1], fields[2]
                continue
            if current:
                yield current
                current = None
            if kind == 4:
                skip = int(bool(control & 8) and colour == 2 and bool(control & 4))
                current = {"header": (fields[1], fields[2]), "words": words,
                           "stack": fields[11:], "vertices": [], "writer": None}
    if current:
        yield current


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("frame", type=int, help="TA frame number")
    parser.add_argument("--box", type=float, nargs=4, metavar=("X0", "Y0", "X1", "Y1"),
                        help="only polygons entirely inside this screen box")
    parser.add_argument("--shadowed", action="store_true", help="only shadow receivers")
    parser.add_argument("--group", action="store_true", help="totals per header and writer")
    parser.add_argument("--overlay", type=Path, nargs=2, metavar=("IMAGE", "OUT"),
                        help="draw the selected polygons over an image (needs Pillow)")
    args = parser.parse_args()
    selected = []
    for index, polygon in enumerate(polygons(args.log, args.frame)):
        if not polygon["vertices"] or args.shadowed and not polygon["words"][0] & 0x80:
            continue
        xs, ys = ([vertex[axis] for vertex in polygon["vertices"]] for axis in (0, 1))
        if args.box and not (args.box[0] <= min(xs) and max(xs) <= args.box[2] and
                             args.box[1] <= min(ys) and max(ys) <= args.box[3]):
            continue
        selected.append((index, polygon, (min(xs), min(ys), max(xs), max(ys))))
    if args.group:
        groups = {}
        for _, polygon, _ in selected:
            total = groups.setdefault((*polygon["header"], *polygon["writer"]),
                                      [0, 0, set(), polygon["stack"]])
            total[0] += 1
            total[1] += len(polygon["vertices"])
            total[2].add(polygon["words"][3])
        for key, total in sorted(groups.items(), key=lambda item: -item[1][1]):
            print("header %s/%s writer %s/%s" % key, f"polygons {total[0]} "
                  f"vertices {total[1]} textures {len(total[2])} "
                  f"stack {','.join(total[3][:6])}")
    else:
        for index, polygon, box in selected:
            words = polygon["words"]
            print(f"{index:5d} list {words[0] >> 24 & 7} writer "
                  f"{polygon['writer'][0]}/{polygon['writer'][1]} isp {words[1]:08x} "
                  f"tsp {words[2]:08x} tcw {words[3]:08x} "
                  f"vertices {len(polygon['vertices']):4d} "
                  f"box {' '.join(f'{value:.0f}' for value in box)} "
                  f"stack {','.join(polygon['stack'])}")
    if args.overlay:
        from PIL import Image, ImageDraw
        image = Image.open(args.overlay[0]).convert("RGB")
        draw = ImageDraw.Draw(image)
        for _, polygon, _ in selected:
            points = [vertex[:2] for vertex in polygon["vertices"]]
            for i in range(2, len(points)):
                triangle = points[i - 2:i + 1]
                if all(abs(value) < 5000 for point in triangle for value in point):
                    draw.polygon(triangle, outline=(0, 255, 0))
        image.save(args.overlay[1])


if __name__ == "__main__":
    main()
