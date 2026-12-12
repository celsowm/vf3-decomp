#!/usr/bin/env python3
"""ta_split.py - cut a reference TA capture into frames.

The instrument (tools/refemu/vf3dump.c) writes every 32-byte TA block the
reference received, and at every TA_LIST_INIT a marker block whose first word
is 0xDEADBE01 and whose second word is the marker index. Frame N is the run of
blocks between markers N-1 and N. Match its starting scene to the title log's
TA index N-1. New captures include the SH-4 cycles in
words 2 and 3, and the captured PCM sample cursor in words 4 and 5.

  python tools/ta_split.py ref_ta.bin 299 300 --out-dir frames/   # ta_fr299.bin ...
  python tools/ta_split.py ref_ta.bin --list                      # marker table
"""
from __future__ import annotations

import argparse
from collections import Counter
import mmap
import re
import struct
import sys
from pathlib import Path

MARKER = b'\x01\xbe\xad\xde'      # 0xDEADBE01, little-endian
BLOCK = 32
SDL_FIELD = re.compile(r"vf3sdl: frame (\d+): (\d+) TA words")


def find_markers(m) -> dict[int, int]:
    """frame number -> index of its marker block"""
    marks: dict[int, int] = {}
    for i in range(len(m) // BLOCK):
        if m[i * BLOCK:i * BLOCK + 4] == MARKER:
            marks[struct.unpack_from('<I', m, i * BLOCK + 4)[0]] = i
    return marks


def sprite_texture_counts(m, tcw: int) -> Counter[int]:
    """Count textured sprite headers followed by a vertex packet, per starting marker."""
    word = struct.Struct('<I')
    markers = iter((hit.start(), word.unpack_from(m, hit.start() + 4)[0])
                   for hit in re.finditer(re.escape(MARKER), m)
                   if hit.start() % BLOCK == 0 and hit.start() + BLOCK <= len(m))
    next_marker = next(markers, None)
    frame = None
    counts = Counter()
    for hit in re.finditer(re.escape(word.pack(tcw)), m):
        header = hit.start() - 12
        if header < 0 or header % BLOCK or header + 3 * BLOCK > len(m):
            continue
        pcw = word.unpack_from(m, header)[0]
        vertex = word.unpack_from(m, header + BLOCK)[0]
        if pcw >> 29 != 5 or not (pcw & 8) or vertex >> 29 != 7:
            continue
        while next_marker is not None and next_marker[0] < header:
            _, frame = next_marker
            next_marker = next(markers, None)
        if frame is not None:
            counts[frame] += 1
    return counts


def frame_blocks(m, marks: dict[int, int], frame: int) -> bytes:
    if frame not in marks:
        raise SystemExit(f'frame {frame} has no marker (have {min(marks)}..{max(marks)})')
    start = marks[frame - 1] + 1 if frame - 1 in marks else 0
    return bytes(m[start * BLOCK:marks[frame] * BLOCK])


def split(path: Path, frames: list[int], out_dir: Path) -> list[Path]:
    out_dir.mkdir(parents=True, exist_ok=True)
    with path.open('rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as m:
        marks = find_markers(m)
        out = []
        for fr in frames:
            data = frame_blocks(m, marks, fr)
            p = out_dir / f'ta_fr{fr}.bin'
            p.write_bytes(data)
            out.append(p)
        return out


def sdl_field_spans(path: Path, expected_bytes: int) -> dict[int, tuple[int, int]]:
    spans = {}
    offset = 0
    with path.open(errors="replace") as log:
        for line in log:
            match = SDL_FIELD.search(line)
            if not match:
                continue
            field, words = map(int, match.groups())
            length = words * 4
            if field in spans:
                raise ValueError(f"repeated SDL field {field}")
            spans[field] = (offset, length)
            offset += length
    if not spans or offset != expected_bytes:
        raise ValueError(f"SDL log covers {offset} TA bytes, capture contains {expected_bytes}")
    return spans


def split_sdl(path: Path, field_log: Path, frames: list[int], out_dir: Path, listing: bool) -> int:
    try:
        spans = sdl_field_spans(field_log, path.stat().st_size)
        if not listing:
            out_dir.mkdir(parents=True, exist_ok=True)
        with path.open("rb") as capture:
            for field in frames or sorted(spans):
                if field not in spans:
                    raise ValueError(f"field {field} is missing from {field_log}")
                offset, length = spans[field]
                if listing:
                    print(f"field {field}: bytes {offset}..{offset + length}, {length // 4} words")
                else:
                    target = out_dir / f"ta_field{field}.bin"
                    capture.seek(offset)
                    target.write_bytes(capture.read(length))
                    print(f"{target} ({length // 4} words)")
    except (OSError, ValueError) as error:
        sys.exit(f"ta_split: {error}")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=(__doc__ or '').split('\n')[0])
    ap.add_argument('capture', type=Path)
    ap.add_argument('frames', type=int, nargs='*')
    ap.add_argument('--out-dir', type=Path, default=Path('.'))
    ap.add_argument('--list', action='store_true', help='print the markers and exit')
    ap.add_argument('--sdl-field-log', type=Path, help='pair a raw SDL TA stream with its field log')
    ap.add_argument('--sprite-texture', type=lambda value: int(value, 0), metavar='TCW',
                    help='count submitted sprites with this texture control word by starting marker')
    a = ap.parse_args()
    if a.sprite_texture is not None:
        if a.sdl_field_log or a.list or not 0 <= a.sprite_texture <= 0xFFFFFFFF:
            ap.error('--sprite-texture requires a 32-bit TCW and a reference TA capture')
        with a.capture.open('rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as m:
            counts = sprite_texture_counts(m, a.sprite_texture)
        for frame in a.frames or sorted(counts):
            print(f'TA {frame}: {counts[frame]} sprites with TCW {a.sprite_texture:#010x}')
        return 0
    if a.sdl_field_log:
        if not a.list and not a.frames:
            ap.error('give SDL field numbers or --list')
        return split_sdl(a.capture, a.sdl_field_log, a.frames, a.out_dir, a.list)
    if a.list:
        with a.capture.open('rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as m:
            marks = find_markers(m)
            frames = a.frames or sorted(marks)
            for fr in frames:
                if fr not in marks:
                    ap.error(f'no marker for frame {fr}')
                marker = marks[fr]
                prev = marks.get(fr - 1, -1)
                cycles, samples = struct.unpack_from('<QQ', m, marker * BLOCK + 8)
                clock = f', SH-4 cycle {cycles}' if cycles else ''
                audio = f', PCM frame {samples}' if samples else ''
                print(f'frame {fr}: marker block {marker}, {marker - prev - 1} blocks{clock}{audio}')
        return 0
    if not a.frames:
        ap.error('give frame numbers or --list')
    for p in split(a.capture, a.frames, a.out_dir):
        print(f'{p} ({p.stat().st_size // BLOCK} blocks)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
