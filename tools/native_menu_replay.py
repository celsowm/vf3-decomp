#!/usr/bin/env python3
"""Drive the standalone menu and fighter selection against retail captures."""

import argparse
import csv
import os
from pathlib import Path
import subprocess

from PIL import Image, ImageChops, ImageStat

from normal_fight_probe import ROSTER, live_match
from pvr2_scanout import scanout


START, UP, DOWN, CONFIRM, BACK = 0x80, 4, 8, 0x10, 0x20
LEFT, RIGHT, REMATCH = 1, 2, 0x100
PUNCH, KICK = 0x10, 0x20
MODES = ("team_battle", "normal", "training", "vs_records", "history", "options")
CHECKPOINTS = (511, 236, 261, 286, 311, 336)
# Lists the selector draws no head after a cursor move (the port's preview gap,
# 24; retail shows 22-30) and the age at which the port's first head matches
# Normal Mode checkpoint 315 (57 lists after the scene opens).
HEAD_GAP = 30
HEAD_AT_CHECKPOINT = 55


def capture(port, assets, out, name, inputs, trace=False, stage=None):
    script, png = out / f"{name}.txt", out / f"{name}.png"
    script.write_text("".join(
        ",".join(f"{mask:x}" for mask in tick) + "\n" if isinstance(tick, tuple) else f"{tick:x}\n"
        for tick in inputs
    ), encoding="ascii")
    command = [port, assets, "--title", "--frames", str(len(inputs)), "--physics-input",
               script, "--capture", png]
    if trace:
        command += ["--physics-trace", out / f"{name}.csv"]
    if stage is not None:
        command += ["--stage", f"ST{stage:02X}"]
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


def check_match_flow(run, through_normal, out, menu):
    # Approach after each hit so knockback does not leave the next kick out of range.
    attack = [(RIGHT, RIGHT)] * 24 + ([(RIGHT, 0)] * 24 + [(KICK, 0)] + [(0, 0)] * 51) * 12
    inputs = through_normal + [CONFIRM, 0] + attack + [(START, 0), (0, 0)] + attack
    result = run("match_result", inputs + [(BACK, 0), (0, 0)], trace=True, stage=12)
    with (out / "match_result.csv").open(newline="") as trace:
        opponent = [row for row in csv.DictReader(trace) if row["actor"] == "1"]
    finished = {int(row["round"]) for row in opponent if row["phase"] == "2" and
                ((row["result"] == "1" and row["health"] == "0") or row["result"] == "2")}
    require(finished == {1, 2}, f"expected two rounds ending in a KO or ring-out, got {sorted(finished)}")
    require(opponent[-1]["phase"] == "3", "match did not reach the final result")
    require(result.tobytes() == menu.tobytes(), "back did not return from match result to Normal Mode")
    print("Two rounds, match result and return to Normal Mode passed.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path, help="main-menu cycle Flycast capture directory")
    parser.add_argument("--roster-reference", type=Path,
                        help="directory of neutral Dreamcast captures for all roster slots")
    parser.add_argument("--require-playable-roster", action="store_true",
                        help="fail if any roster slot cannot start a fight")
    parser.add_argument("--match-flow", action="store_true",
                        help="also play two complete rounds and return to the main menu")
    parser.add_argument("--selection-reference", type=Path, help="Normal Mode checkpoint 315")
    parser.add_argument("--port", type=Path, default=Path("build/vf3port.exe"))
    parser.add_argument("--assets", type=Path, default=Path("build/vf3_assets.vfa"))
    parser.add_argument("--out", type=Path, default=Path("build/native_menu_replay"))
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)

    def run(name, inputs, trace=False, stage=None):
        return capture(args.port, args.assets, args.out, name, inputs, trace, stage)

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
                frame = run(f"roster_{row}_{column}", inputs + [0] * HEAD_GAP)
                portraits.add(native_aperture(frame, h).crop(portrait_area).tobytes())
        require(len(portraits) == 12, "some roster cells did not show distinct portraits")
        require(run("select_left_wrap", through_normal + [LEFT, 0] + [0] * HEAD_GAP).tobytes() ==
                run("select_kage", through_normal + [RIGHT, 0] * 5 + [0] * HEAD_GAP).tobytes(),
                "selection did not wrap to the last column")
        unavailable = []
        for slot, (fighter, kind) in enumerate(ROSTER):
            # ROSTER is in the retail capture route's order: along the top row,
            # then back along the bottom one.
            row, column = (0, slot) if slot < 6 else (1, 11 - slot)
            name = f"launch_{fighter}"
            inputs = through_normal + [DOWN, 0] * row + [RIGHT, 0] * column
            reference = live_match(args.roster_reference / fighter, kind) if args.roster_reference else None
            run(name, inputs + [CONFIRM, 0, RIGHT, RIGHT, 0, PUNCH, 0, REMATCH, 0, KICK, 0],
                trace=True, stage=reference["stage"] if reference else None)
            with (args.out / f"{name}.csv").open(newline="") as trace:
                rows = list(csv.DictReader(trace))
            if not rows:
                unavailable.append(fighter)
                print(f"{fighter}: confirmation did not enter a native fight")
                continue
            first_tick = rows[0]["tick"]
            first = {int(sample["actor"]): sample for sample in rows if sample["tick"] == first_tick}
            require(set(first) == {0, 1} and all(sample["phase"] == "1" for sample in first.values()),
                    f"{fighter}: incomplete active fight at tick {first_tick}")
            require(int(first[0]["pose_kind"]) == kind, f"{fighter}: wrong player kind at startup")
            player = [sample for sample in rows if sample["actor"] == "0"]
            require(all(sample["identity"] == first[0]["identity"] for sample in player),
                    f"{fighter}: rematch changed the fighter costume")
            require({"1", "2"} <= {sample["action"] for sample in player},
                    f"{fighter}: punch or kick did not start")
            if reference:
                for field, actual, expected in (
                    ("stage", int(first[0]["stage"]), reference["stage"]),
                    ("player costume", int(first[0]["identity"]), reference["player"]),
                    ("opponent costume", int(first[1]["identity"]), reference["opponent"]),
                    ("player motion", int(first[0]["motion"]), reference["player_motion"]),
                    ("opponent motion", int(first[1]["motion"]), reference["opponent_motion"]),
                ):
                    if actual != expected:
                        print(f"{fighter}: first startup mismatch is {field} ({actual} vs {expected})")
                        break
        require(not args.require_playable_roster or not unavailable,
                f"unavailable roster slots: {', '.join(unavailable)}")

        for name, column, identities, idles, strikes in (
            ("fight_akira", 0, (0, 19), (0x41a, 0x952), (0x62f, 0x1b3)),
            ("fight_wolf", 3, (20, 19), (0x5c8, 0x952), (0x611, 0x220)),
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

        if args.match_flow:
            check_match_flow(run, through_normal, args.out, captures[1])

        if args.selection_reference:
            w, h, rgb = scanout(args.selection_reference)
            retail = Image.frombytes("RGB", (w, h), rgb)
            native = native_aperture(select, h)
            head_frame = native_aperture(
                run("select_head", through_normal + [0] * HEAD_AT_CHECKPOINT), h)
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
                shown = head_frame if name == "head" else native
                error = mean_error(shown.crop(bounds), retail.crop(bounds))
                require(error < ceiling, f"selection {name}: error {error:.2f} exceeds {ceiling}")
                print(f"selection {name}: mean absolute RGB error {error:.2f}")
            later = run("select_timer", through_normal + [0] * 100)
            timer = (545, 18, 609, 47)
            require(mean_error(native.crop(timer), native_aperture(later, h).crop(timer)) > 5,
                    "selection timer did not decrement")
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"native_menu_replay: {error}\n")
    print(f"Menu and selection checks passed. {len(ROSTER) - len(unavailable)}/{len(ROSTER)} slots entered a fight.")


if __name__ == "__main__":
    main()
