#!/usr/bin/env python3
"""Replay aligned Flycast intro checkpoints through the PVR rasterizer."""

import argparse
import os
from pathlib import Path
import subprocess
import sys

from pvr2_frame_diff import read_ppm
from pvr2_scanout import scanout
from ta_split import split
from flycast_env import with_flycast_runtime


CASES = (
    ("logo_fade", "vf3_intro_scanout_phase_ref", 24, 25),
    ("demo_transition", "vf3_intro_attract_scanout_ref", 152, 154),
    ("attract_173", "vf3_intro_flycast_landmarks", 173, 175),
    ("demo_closeup", "intro_e2e_flycast", 218, 220),
    ("attract_263", "vf3_intro_flycast_landmarks", 263, 265),
    ("attract_318", "vf3_intro_flycast_landmarks", 318, 320),
    ("attract_478", "vf3_intro_flycast_clock_full480", 478, 480),
)


def verify_sdl(sdl: Path, state: Path, output: Path, width: int, height: int, rgb: bytes) -> None:
    subprocess.run([sdl, "--preview-pvr", state, "--frames", "1", "--dump-frame", output],
                   env=with_flycast_runtime({**os.environ, "SDL_VIDEODRIVER": "dummy"}),
                   check=True)
    output_w, output_h, pixels = read_ppm(output)
    if (output_w, output_h) != (640, 480) or width > output_w or height > output_h:
        raise ValueError(f"unexpected SDL output dimensions {output_w}x{output_h}")
    expected = bytearray(output_w * output_h * 3)
    left = (output_w - width) // 2
    top = (output_h - height) // 2
    for y in range(height):
        start = ((y + top) * output_w + left) * 3
        expected[start:start + width * 3] = rgb[y * width * 3:(y + 1) * width * 3]
    if pixels != expected:
        raise ValueError("SDL readback differs from the centered PVR scanout")
    print(f"  SDL presentation: {width}x{height} pixels identical, borders black", flush=True)


def main() -> int:
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rasterizer", type=Path, default=root / "build/vf3pvr.exe")
    parser.add_argument("--analysis", type=Path, default=root / "extract/analysis")
    parser.add_argument("--sdl", type=Path, help="also verify pixel-for-pixel SDL presentation")
    args = parser.parse_args()

    diff = Path(__file__).with_name("pvr2_frame_diff.py")
    output = args.analysis / "intro_video_replay"
    differs = False
    for name, directory, ta_index, scanout_index in CASES:
        capture = args.analysis / directory
        state = capture / f"reference_pvr.bin.{scanout_index}"
        case = output / name
        try:
            (ta_file,) = split(capture / "reference_ta.bin", [ta_index], case)
            width, height, rgb = scanout(state)
            reference = case / "reference.ppm"
            with reference.open("wb") as f:
                f.write(f"P6\n{width} {height}\n255\n".encode("ascii"))
                f.write(rgb)
            rendered = case / "rendered.ppm"
            rendered_state = case / "rendered.pvr"
            command = [args.rasterizer, ta_file, state, rendered, "--scanout"]
            if args.sdl:
                command.extend(["--dump-pvr", rendered_state])
            print(f"{name} (TA {ta_index}, scanout {scanout_index})", flush=True)
            subprocess.run(command, check=True)
            result = subprocess.run([sys.executable, diff, rendered, reference])
            if result.returncode > 1:
                return result.returncode
            differs |= result.returncode != 0
            if args.sdl:
                rendered_w, rendered_h, rendered_rgb = read_ppm(rendered)
                verify_sdl(args.sdl, rendered_state, case / "sdl.ppm",
                           rendered_w, rendered_h, rendered_rgb)
        except (OSError, ValueError, subprocess.CalledProcessError) as err:
            print(f"{name}: {err}", file=sys.stderr)
            return 2
    return int(differs)


if __name__ == "__main__":
    sys.exit(main())
