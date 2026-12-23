#!/usr/bin/env python3
"""Run a fixed number of standalone SDL fight ticks for each shipped arena."""

import argparse
import csv
import os
import re
import statistics
import subprocess
from pathlib import Path


def p95(values):
    return statistics.quantiles(values, n=100, method="inclusive")[94] if len(values) > 1 else values[0]


def camera_cadence(trace, tick_range=None):
    with trace.open(newline="") as source:
        # The game may still be writing the last CSV line when we sample it.
        rows = list(csv.DictReader(line for line in source if line.endswith("\n")))
    if tick_range:
        first, last = tick_range
        rows = [row for row in rows if first <= int(row["tick"]) <= last]
    if not rows:
        raise ValueError("empty camera trace")
    gaps = [float(b["present_ms"]) - float(a["present_ms"]) for a, b in zip(rows, rows[1:])]
    skipped = sum(max(0, int(b["tick"]) - int(a["tick"]) - 1) for a, b in zip(rows, rows[1:]))
    cadence = f"{len(rows)} presented frames, {skipped} ticks without a presentation"
    seconds = sum(gaps) / 1000
    if seconds > 0:
        ticks = int(rows[-1]["tick"]) - int(rows[0]["tick"])
        cadence += (f", {len(gaps) / seconds:.2f} FPS, {ticks / seconds:.2f} ticks/s"
                    f", frame intervals median {statistics.median(gaps):.2f}, "
                    f"p95 {p95(gaps):.2f}, max {max(gaps):.2f} ms"
                    f", {sum(gap > 20 for gap in gaps)} intervals over 20 ms")
    for column, name in (("update_ms", "update"), ("draw_ms", "draw"),
                         ("stage_ms", "stage"), ("sdl_present_ms", "SDL present")):
        if column in rows[0]:
            values = [float(row[column]) for row in rows]
            cadence += f"\n  {name} median {statistics.median(values):.2f}, p95 {p95(values):.2f} ms"
    opening = [row for row in rows if row.get("opening_sample", "0") != "0"]
    animation = [row for row in opening if row.get("opening_card") != "1"]
    if len(animation) > 1:
        seconds = (float(animation[-1]["present_ms"]) - float(animation[0]["present_ms"])) / 1000
        changes = sum((a["opening_pair"], a["opening_sample"]) !=
                      (b["opening_pair"], b["opening_sample"])
                      for a, b in zip(animation, animation[1:]))
        if seconds > 0:
            cadence += f"\n  opening animation {changes / seconds:.2f} distinct samples/s presented"
    if opening and "opening_audio_frame" in opening[0]:
        start = float(opening[0]["present_ms"])
        previous = None
        for row in opening:
            marker = "card" if row["opening_card"] == "1" else f"pair {row['opening_pair']}"
            if marker != previous:
                wall = (float(row["present_ms"]) - start) / 1000
                audio = int(row["opening_audio_frame"]) / 44100
                cadence += f"\n  {marker} at {wall:.3f} s, audio stream {audio:.3f} s"
                previous = marker
            if marker == "card":
                break
    return int(rows[-1]["tick"]), cadence


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=Path("build/play/vf3port.exe"))
    parser.add_argument("--disc-files", type=Path, default=Path("extract/gamedata"))
    parser.add_argument("--archive", type=Path)
    parser.add_argument("--frames", type=int, default=120)
    parser.add_argument("--camera-traces", type=Path,
                        help="save per-frame camera CSVs and report presentation cadence")
    parser.add_argument("--captures", type=Path, help="save the last frame of each run as PNG")
    parser.add_argument("--summarize-camera", type=Path,
                        help="report presentation cadence from an existing camera CSV")
    parser.add_argument("--tick-range", type=int, nargs=2, metavar=("FIRST", "LAST"),
                        help="summarize only presented samples in this inclusive tick range")
    parser.add_argument("--live", action="store_true", help="use the normal SDL video and audio drivers")
    parser.add_argument("--title", action="store_true", help="measure the opening sequence")
    parser.add_argument("stages", nargs="*", help="stage IDs, or all shipped arenas")
    args = parser.parse_args()
    if args.tick_range and (not args.summarize_camera or
                            not 0 <= args.tick_range[0] < args.tick_range[1]):
        parser.error("--tick-range requires --summarize-camera and 0 <= FIRST < LAST")
    if args.summarize_camera:
        ticks, cadence = camera_cadence(args.summarize_camera, args.tick_range)
        print(f"through tick {ticks}, {cadence}")
        return 0
    if args.frames < 1:
        parser.error("--frames must be positive")

    names = {path.name.upper() for path in args.disc_files.iterdir() if path.is_file()}
    stages = args.stages or sorted(name[:4] for name in names
        if re.fullmatch(r"ST[0-9A-F]{2}\.CLI", name)
        and any({name[:4] + suffix + ext for ext in (".POL", ".TEX")} <= names
                for suffix in ("", "_E")))
    if not stages:
        parser.error("no arena assets found")
    if args.camera_traces:
        args.camera_traces.mkdir(parents=True, exist_ok=True)
    if args.captures:
        args.captures.mkdir(parents=True, exist_ok=True)
    command = [str(args.exe.resolve())]
    if args.archive:
        command.append(str(args.archive.resolve()))
    env = os.environ.copy()
    if not args.live:
        env.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    failed = False
    for stage in stages:
        stage_command = [*command, "--stage", stage, "--frames", str(args.frames)]
        if args.title:
            stage_command.append("--title")
        if args.captures and re.fullmatch(r"ST[0-9A-F]{2}", stage, re.IGNORECASE):
            stage_command.extend(("--capture", str(args.captures / f"{stage.upper()}.png")))
        trace = None
        if args.camera_traces and re.fullmatch(r"ST[0-9A-F]{2}", stage, re.IGNORECASE):
            trace = args.camera_traces / f"{stage.upper()}.csv"
            stage_command.extend(("--camera-trace", str(trace)))
        try:
            run = subprocess.run(stage_command,
                                 env=env, capture_output=True, text=True, timeout=60)
        except subprocess.TimeoutExpired:
            print(f"{stage}: timeout", flush=True)
            failed = True
            continue
        if run.returncode:
            print(f"{stage}: exit {run.returncode}\n{run.stderr}", flush=True)
            failed = True
        else:
            cadence = ""
            if trace:
                ticks, cadence = camera_cadence(trace)
                if ticks != args.frames:
                    print(f"{stage}: incomplete camera trace", flush=True)
                    failed = True
                    continue
                cadence = f", {cadence}"
                backend = next((line.removeprefix("vf3port: ") for line in run.stderr.splitlines()
                                if line.startswith("vf3port: renderer=")), "")
                if backend:
                    cadence += f"\n  {backend}"
            print(f"{stage}: {args.frames} fight ticks{cadence}", flush=True)
    return int(failed)


if __name__ == "__main__":
    raise SystemExit(main())
