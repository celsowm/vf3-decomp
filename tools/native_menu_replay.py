#!/usr/bin/env python3
"""Drive the standalone menu and fighter selection against retail captures."""

import argparse
import csv
import os
from pathlib import Path
import subprocess

from PIL import Image, ImageChops, ImageStat

from pvr2_scanout import scanout


START, UP, DOWN, CONFIRM, BACK = 0x80, 4, 8, 0x10, 0x20
LEFT, RIGHT, REMATCH = 1, 2, 0x100
PUNCH, KICK = 0x10, 0x20
MODES = ("team_battle", "normal", "training", "vs_records", "history", "options")
CHECKPOINTS = (511, 236, 261, 286, 311, 336)


def capture(port, assets, out, name, inputs, trace=False):
    script, png = out / f"{name}.txt", out / f"{name}.png"
    script.write_text("".join(f"{mask:x}\n" for mask in inputs), encoding="ascii")
    command = [port, assets, "--title", "--frames", str(len(inputs)), "--physics-input",
               script, "--capture", png]
    if trace:
        command += ["--physics-trace", out / f"{name}.csv"]
    subprocess.run(
        command,
        check=True, env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
    )
    with Image.open(png) as image:
        return image.convert("RGB")


def native_aperture(image, height):
    width = image.height * 4 // 3
    left = (image.width - width) // 2
    logical = image.crop((left, 0, left + width, image.height))
    logical = logical.resize((640, 480), Image.Resampling.BILINEAR)
    return logical.crop((0, 0, 640, height))


def mean_error(a, b):
    return sum(ImageStat.Stat(ImageChops.difference(a, b)).mean) / 3


def require(condition, message):
    if not condition:
        raise ValueError(message)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path, help="main-menu cycle Flycast capture directory")
    parser.add_argument("--selection-reference", type=Path, help="Normal Mode checkpoint 315")
    parser.add_argument("--port", type=Path, default=Path("build/vf3port.exe"))
    parser.add_argument("--assets", type=Path, default=Path("build/vf3_assets.vfa"))
    parser.add_argument("--out", type=Path, default=Path("build/native_menu_replay"))
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)

    def run(name, inputs, trace=False):
        return capture(args.port, args.assets, args.out, name, inputs, trace)

    try:
        refs = []
        for checkpoint in CHECKPOINTS:
            w, h, rgb = scanout(args.reference / f"reference_pvr.bin.{checkpoint}")
            require((w, h) == (640, 476), f"unexpected reference size {w}x{h}")
            refs.append(Image.frombytes("RGB", (w, h), rgb))
        entered = [START, START, 0]
        captures = []
        label_area = (160, 417, 465, 438)
        for index, name in enumerate(MODES):
            frame = run(name, entered + [DOWN, 0] * index)
            captures.append(frame)
            native = native_aperture(frame, h)
            label = native.crop(label_area)
            errors = [mean_error(label, ref.crop(label_area)) for ref in refs]
            require(errors[index] == min(errors) and errors.count(errors[index]) == 1,
                    f"{name}: did not match the expected retail label")
            print(f"{name}: mean absolute RGB error {mean_error(native, refs[index]):.2f}, "
                  f"label area {errors[index]:.2f}")

        for name, inputs, expected in (
            ("up_wrap", entered + [UP], captures[-1]),
            ("down_wrap", entered + [DOWN, 0] * len(MODES), captures[0]),
            ("held_down", entered + [DOWN] * 5, captures[1]),
        ):
            require(run(name, inputs).tobytes() == expected.tobytes(), f"{name}: wrong mode")

        title = run("title", [0])
        require(run("cancel", entered + [BACK, 0]).tobytes() == title.tobytes(),
                "back did not return to the opening")
        require(run("unavailable", entered + [CONFIRM, 0, DOWN, 0]).tobytes() ==
                captures[1].tobytes(), "an unavailable mode prevented further navigation")

        through_normal = entered + [DOWN, 0, CONFIRM, CONFIRM, 0]
        select = run("select_akira", through_normal, trace=True)
        with (args.out / "select_akira.csv").open(newline="") as trace:
            require(not list(csv.DictReader(trace)), "opening the selector started a fight")
        require(run("select_cancel", through_normal + [BACK, 0]).tobytes() ==
                captures[1].tobytes(), "selection cancel did not restore Normal Mode")

        portrait_area = (25, 65, 300, 330)
        portraits = set()
        for row in range(2):
            for column in range(6):
                inputs = through_normal + [DOWN, 0] * row + [RIGHT, 0] * column
                frame = select if row == column == 0 else run(f"roster_{row}_{column}", inputs)
                portraits.add(native_aperture(frame, h).crop(portrait_area).tobytes())
        require(len(portraits) == 12, "some roster cells did not show distinct portraits")
        require(run("select_left_wrap", through_normal + [LEFT, 0]).tobytes() ==
                run("select_kage", through_normal + [RIGHT, 0] * 5).tobytes(),
                "selection did not wrap to the last column")
        run("select_unavailable", through_normal + [RIGHT, 0, CONFIRM, 0], trace=True)
        with (args.out / "select_unavailable.csv").open(newline="") as trace:
            require(not list(csv.DictReader(trace)), "an unavailable fighter entered the match")

        for name, column, identities, idles, strikes in (
            ("fight_akira", 0, (0, 20), (0x41a, 0x5c8), (0x62f, 0x1b3)),
            ("fight_wolf", 3, (20, 0), (0x5c8, 0x41a), (0x611, 0x220)),
        ):
            inputs = through_normal + [RIGHT, 0] * column + [CONFIRM, CONFIRM, 0, REMATCH, 0]
            run(name, inputs, trace=True)
            with (args.out / f"{name}.csv").open(newline="") as trace:
                rows = list(csv.DictReader(trace))
            require(len(rows) == 10 and all(r["phase"] == "1" for r in rows),
                    f"{name}: expected five active fight ticks")
            require(all(int(r["identity"]) == identities[int(r["actor"])] for r in rows),
                    f"{name}: wrong fighter or rematch changed the selection")
            for tick in (len(inputs) - 4, len(inputs) - 1):
                motions = tuple(int(r["motion"]) for r in rows if int(r["tick"]) == tick)
                require(motions == idles, f"{name}: wrong motion bank at tick {tick}")

            for button, motion in zip((PUNCH, KICK), strikes):
                probe = f"{name}_strike_{button}"
                run(probe, inputs + [button, 0], trace=True)
                with (args.out / f"{probe}.csv").open(newline="") as trace:
                    active = [r for r in csv.DictReader(trace) if r["actor"] == "0"]
                require(int(active[-3]["health"]) == 201, f"{probe}: wrong opening life")
                require(all(int(r["motion"]) == motion for r in active[-2:]),
                        f"{probe}: expected Dreamcast motion {motion:#x}")

        if args.selection_reference:
            w, h, rgb = scanout(args.selection_reference)
            retail = Image.frombytes("RGB", (w, h), rgb)
            native = native_aperture(select, h)
            for name, bounds in (("heading", (20, 18, 526, 46)),
                                 ("roster", (41, 348, 599, 467))):
                x0, y0, x1, y1 = bounds
                aligned = retail.crop(bounds)
                error = mean_error(native.crop(bounds), aligned)
                for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                    shifted = native.crop((x0 + dx, y0 + dy, x1 + dx, y1 + dy))
                    require(mean_error(shifted, aligned) > error,
                            f"selection {name} differs from the retail placement")
                print(f"selection {name}: mean absolute RGB error {error:.2f}")
            for name, bounds, ceiling in (
                ("head", (21, 59, 309, 339), 20),
                ("profile", (350, 58, 620, 297), 30),
                ("timer", (545, 18, 609, 47), 45),
            ):
                error = mean_error(native.crop(bounds), retail.crop(bounds))
                require(error < ceiling, f"selection {name}: error {error:.2f} exceeds {ceiling}")
                print(f"selection {name}: mean absolute RGB error {error:.2f}")
            later = run("select_timer", through_normal + [0] * 100)
            timer = (545, 18, 609, 47)
            require(mean_error(native.crop(timer), native_aperture(later, h).crop(timer)) > 5,
                    "selection timer did not decrement")
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"native_menu_replay: {error}\n")
    print("Main menu, 12 roster portraits, cancel, both fighter launches, rematches and basic strike IDs passed.")


if __name__ == "__main__":
    main()
