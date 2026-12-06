#!/usr/bin/env python3
"""Compare fixed, sample-aligned ranges of two uncompressed 16-bit WAV files."""
from __future__ import annotations

import argparse
from pathlib import Path
import struct
import wave


def first_active(audio, frame_format, start):
    if start >= audio.getnframes():
        return None
    audio.setpos(start)
    index = start
    while data := audio.readframes(4096):
        for frame in frame_format.iter_unpack(data):
            if any(frame):
                return index, frame
            index += 1
    return None


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("a", type=Path)
    parser.add_argument("b", type=Path)
    parser.add_argument("--start-a", type=int, default=0, metavar="FRAME")
    parser.add_argument("--start-b", type=int, default=0, metavar="FRAME")
    parser.add_argument("--frames", type=int, help="compare exactly this many sample frames")
    parser.add_argument("--swap-b", action="store_true",
                        help="swap file B's stereo channels before comparing")
    parser.add_argument("--first-active", action="store_true",
                        help="report each file's first nonzero sample frame without comparing lengths")
    args = parser.parse_args()
    if args.start_a < 0 or args.start_b < 0 or (args.frames is not None and args.frames <= 0):
        parser.error("sample offsets must be nonnegative and the frame count must be positive")
    if args.first_active and args.frames is not None:
        parser.error("--first-active and --frames cannot be combined")

    with wave.open(str(args.a), "rb") as a, wave.open(str(args.b), "rb") as b:
        fmt = (a.getnchannels(), a.getsampwidth(), a.getframerate())
        if fmt != (b.getnchannels(), b.getsampwidth(), b.getframerate()) or fmt[1] != 2:
            parser.error("the WAV files must have matching 16-bit PCM formats")
        channels = fmt[0]
        if args.swap_b and channels != 2:
            parser.error("--swap-b requires stereo WAV files")
        frame_format = struct.Struct("<" + "h" * channels)
        if args.first_active:
            for label, audio, start in (("A", a, args.start_a), ("B", b, args.start_b)):
                active = first_active(audio, frame_format, start)
                if active and label == "B" and args.swap_b:
                    active = active[0], active[1][::-1]
                message = f"frame {active[0]} {active[1]}" if active else "silent in the selected range"
                print(f"{label}: {message}")
            return 0
        available_a = a.getnframes() - args.start_a
        available_b = b.getnframes() - args.start_b
        frames = args.frames if args.frames is not None else available_a
        if frames <= 0 or frames > min(available_a, available_b):
            parser.error("sample range exceeds the WAV data")
        if args.frames is None and available_a != available_b:
            parser.error("WAV lengths differ; specify a comparison window with --frames")
        a.setpos(args.start_a)
        b.setpos(args.start_b)
        differing = max_delta = peak_a = peak_b = 0
        first = None
        for offset in range(0, frames, 4096):
            count = min(4096, frames - offset)
            samples_a = a.readframes(count)
            samples_b = b.readframes(count)
            if len(samples_a) != count * frame_format.size or len(samples_b) != len(samples_a):
                parser.error("truncated PCM data")
            pairs = zip(frame_format.iter_unpack(samples_a), frame_format.iter_unpack(samples_b))
            for index, (frame_a, frame_b) in enumerate(pairs):
                if args.swap_b:
                    frame_b = frame_b[::-1]
                peak_a = max(peak_a, *map(abs, frame_a))
                peak_b = max(peak_b, *map(abs, frame_b))
                if frame_a != frame_b:
                    differing += 1
                    max_delta = max(max_delta, *(abs(x - y) for x, y in zip(frame_a, frame_b)))
                    if first is None:
                        first = (offset + index, frame_a, frame_b)

    print(f"{differing}/{frames} sample frames differ at {fmt[2]} Hz, {channels} channels")
    print(f"peak sample magnitude {peak_a}/{peak_b}, largest difference {max_delta}")
    if first is not None:
        offset, frame_a, frame_b = first
        print(f"first difference at A {args.start_a + offset}, B {args.start_b + offset}: {frame_a} vs {frame_b}")
    return int(differing != 0)


if __name__ == "__main__":
    raise SystemExit(main())
