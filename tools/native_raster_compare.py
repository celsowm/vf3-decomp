#!/usr/bin/env python3
"""Compare matching vf3port captures with the CPU and D3D11 rasterizers."""

import argparse
import os
import subprocess
from pathlib import Path

from PIL import Image, ImageChops, ImageStat


def capture(exe, archive, scene, path, backend):
    env = dict(os.environ, SDL_RENDER_DRIVER="direct3d11", SDL_AUDIODRIVER="dummy")
    env.pop("VF3_RASTER_DUMP", None)
    env.pop("VF3_CPU_RASTER", None)
    if backend == "cpu":
        env["VF3_CPU_RASTER"] = "1"
    run = subprocess.run([str(exe.resolve()), str(archive.resolve()), *scene,
                          "--capture", str(path), "--camera-trace", str(path.with_suffix(".csv"))],
                         env=env, capture_output=True, text=True, timeout=60)
    if run.returncode or f"raster={backend}" not in run.stderr:
        raise SystemExit(f"{path.stem}: expected {backend} raster, exit {run.returncode}\n{run.stderr}")
    with Image.open(path) as image:
        return image.convert("RGB")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--exe", type=Path, default=Path("build/vf3port.exe"))
    parser.add_argument("--archive", type=Path, default=Path("build/vf3_assets.vfa"))
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)

    scenes = [(stage, ["--stage", stage, "--frames", "120"]) for stage in ("ST01", "ST0C")]
    for ta in (277, 390, 1400, 2000, 4150):
        scenes.append((f"TA{ta}", ["--title-field", str((ta - 149) * 3)]))
    for label, options in scenes:
        cpu, gpu = (capture(args.exe, args.archive, options, args.out / f"{label}-{backend}.png", backend)
                    for backend in ("cpu", "gpu"))
        difference = ImageChops.difference(cpu, gpu)
        red, green, blue = difference.split()
        peak = ImageChops.lighter(ImageChops.lighter(red, green), blue)
        counts = peak.histogram()
        pixels = sum(counts)
        mae = sum(ImageStat.Stat(difference).mean) / 3
        print(f"{label}: {counts[0]}/{pixels} identical, {sum(counts[2:])} over 1, "
              f"{sum(counts[9:])} over 8, max {peak.getextrema()[1]}, RGB MAE {mae:.5f}", flush=True)
        difference.save(args.out / f"{label}-diff.png")


if __name__ == "__main__":
    main()
