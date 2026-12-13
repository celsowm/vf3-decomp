#!/usr/bin/env python3
"""Side-by-side sheet of the Dreamcast opening and the SDL port.

Each row is DC | SDL for one Dreamcast checkpoint.  Reference images are given as
TA=IMAGE (a PPM/PNG from tools/pvr2_scanout.py); a bare directory argument
TA=DIR picks DIR/scanTA.png or .ppm.  The scanout lags the TA marker by about
three frames: the image of checkpoint N shows TA N-3, so the port is rendered at
N - LAG (--lag, default 3; use 0 for images indexed by the TA they show).

    python tools/title_compare.py build/compare.png \
        277=extract/analysis/intro_head_frames 1193=extract/analysis/intro_head_frames
"""

import argparse
import os
from pathlib import Path
import subprocess
import tempfile

from PIL import Image, ImageDraw, ImageStat

SIZE = (720, 540)


def reference(spec):
    frame, separator, path = spec.partition("=")
    if not separator:
        raise SystemExit(f"{spec}: expected TA=IMAGE or TA=DIR")
    path = Path(path)
    if path.is_dir():
        found = [path / f"scan{frame}{suffix}" for suffix in (".png", ".ppm")]
        path = next((item for item in found if item.exists()), found[0])
    return int(frame), path


def capture(port, frame, out):
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    env["PATH"] = r"C:\msys64\ucrt64\bin" + os.pathsep + env["PATH"]
    subprocess.run([str(Path(port).resolve()), "--title-field", str((frame - 149) * 3), "--capture", str(out)],
                   env=env, check=True, stdout=subprocess.DEVNULL)
    image = Image.open(out).convert("RGB")
    width = image.height * 4 // 3  # the retail 4:3 area of the widescreen port
    left = (image.width - width) // 2
    return image.crop((left, 0, left + width, image.height)).resize(SIZE)


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("out", type=Path)
    parser.add_argument("frames", nargs="+", type=reference, metavar="TA=IMAGE")
    parser.add_argument("--port", default="build/vf3port.exe")
    parser.add_argument("--lag", type=int, default=3, help="scanout lag in TA frames")
    parser.add_argument("--crop", type=int, nargs=4, metavar=("X0", "Y0", "X1", "Y1"),
                        help="compare only this box of the 720x540 pictures")
    parser.add_argument("--zoom", type=int, default=1, help="enlarge the crop")
    parser.add_argument("--probe", type=int, nargs=4, action="append", default=[],
                        metavar=("X0", "Y0", "X1", "Y1"),
                        help="print the mean RGB of this box in DC and SDL (repeatable)")
    args = parser.parse_args()
    box = args.crop or (0, 0, *SIZE)
    width, height = ((box[2] - box[0]) * args.zoom, (box[3] - box[1]) * args.zoom)
    sheet = Image.new("RGB", (width * 2, height * len(args.frames)))
    with tempfile.TemporaryDirectory() as work:
        for row, (frame, path) in enumerate(args.frames):
            pictures = (Image.open(path).convert("RGB").resize(SIZE),
                        capture(args.port, frame - args.lag, Path(work) / f"{frame}.png"))
            for probe in args.probe:
                means = [ImageStat.Stat(picture.crop(probe)).mean for picture in pictures]
                print(frame, probe, *(f"{name} {mean[0]:.1f} {mean[1]:.1f} {mean[2]:.1f}"
                                      for name, mean in zip(("DC", "SDL"), means)))
            for column, picture in enumerate(pictures):
                sheet.paste(picture.crop(box).resize((width, height)),
                            (column * width, row * height))
            ImageDraw.Draw(sheet).text((8, row * height + 8), f"scan {frame} / TA {frame - args.lag}  DC | SDL",
                                       fill=(255, 255, 0))
    sheet.save(args.out)


if __name__ == "__main__":
    main()
