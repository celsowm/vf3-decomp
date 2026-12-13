#!/usr/bin/env python3
"""Compare the changed wall pixels of faded and forced-opaque title renders.

The SDL aperture is reduced to the reference TA grid without stretching the
476-line scanout. Render both variants with identical --title-field and set
VF3_TITLE_OPAQUE_WALLS only for the opaque control.
"""
import argparse
from pathlib import Path
from PIL import Image, ImageChops


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reference', type=Path)
    parser.add_argument('faded', type=Path)
    parser.add_argument('opaque', type=Path)
    args = parser.parse_args()
    reference = Image.open(args.reference).convert('RGB')
    def aperture(path):
        return Image.open(path).convert('RGB').crop((120, 0, 840, 540)).resize((640, 480))
    faded, opaque = aperture(args.faded), aperture(args.opaque)
    diff = ImageChops.difference(faded, opaque)
    counts = 0
    sums = [[0, 0, 0], [0, 0, 0]]
    for y in range(reference.height):
        for x in range(reference.width):
            if max(diff.getpixel((x, y))) < 4:
                continue
            ref = reference.getpixel((x, y))
            for row, image in zip(sums, (faded, opaque)):
                pixel = image.getpixel((x, y))
                for c in range(3):
                    row[c] += abs(pixel[c] - ref[c])
            counts += 1
    if not counts:
        raise SystemExit('no changed wall pixels')
    print(f'{counts} changed pixels (threshold 4); bbox {diff.getbbox()}')
    for name, values in zip(('faded MAE', 'opaque MAE'), sums):
        print(name, *(f'{value / counts:.2f}' for value in values))


if __name__ == '__main__':
    main()
