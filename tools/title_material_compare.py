#!/usr/bin/env python3
"""Compare a reference scanout and SDL pixels against an isolated TA material.

The isolated material is rendered by vf3pvr on a solid background. Pixels
near its silhouette are excluded. The SDL image is reduced from the 720x540
aperture to the TA's 640x480 grid. The scanout is not stretched from 476 to
480 lines; --reference-y handles its vertical placement explicitly.
"""
import argparse
from pathlib import Path
from PIL import Image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reference', type=Path)
    parser.add_argument('material', type=Path)
    parser.add_argument('port', type=Path)
    parser.add_argument('--box', type=int, nargs=4, default=(180, 250, 360, 410))
    parser.add_argument('--reference-y', type=int, default=0)
    args = parser.parse_args()
    reference = Image.open(args.reference).convert('RGB')
    material = Image.open(args.material).convert('RGB')
    port = Image.open(args.port).convert('RGB').crop((120, 0, 840, 540)).resize((640, 480))
    bg = material.getpixel((0, 0))
    x0, y0, x1, y1 = args.box
    totals = [[0, 0, 0] for _ in range(3)]
    absolute = [[0, 0, 0] for _ in range(2)]
    count = 0
    for y in range(max(2, y0), min(y1, 478, reference.height - args.reference_y)):
        for x in range(max(2, x0), min(x1, 638)):
            # Avoid silhouettes and one-pixel edges of the isolated material.
            if any(material.getpixel((x + dx, y + dy)) == bg
                   for dx, dy in ((0, 0), (-2, 0), (2, 0), (0, -2), (0, 2))):
                continue
            pixels = (reference.getpixel((x, y + args.reference_y)),
                      material.getpixel((x, y)), port.getpixel((x, y)))
            for i, rgb in enumerate(pixels):
                for c in range(3):
                    totals[i][c] += rgb[c]
            for i in (1, 2):
                for c in range(3):
                    absolute[i - 1][c] += abs(pixels[i][c] - pixels[0][c])
            count += 1
    if not count:
        raise SystemExit('no interior material pixels')
    print(f'{count} interior pixels, reference y offset {args.reference_y}')
    for name, values in zip(('reference RGB', 'TA renderer RGB', 'port RGB'), totals):
        print(name, *(f'{value / count:.2f}' for value in values))
    for name, values in zip(('TA vs reference MAE', 'port vs reference MAE'), absolute):
        print(name, *(f'{value / count:.2f}' for value in values))
    print('port minus reference red-minus-blue',
          f'{((totals[2][0] - totals[2][2]) - (totals[0][0] - totals[0][2])) / count:.3f}')


if __name__ == '__main__':
    main()
