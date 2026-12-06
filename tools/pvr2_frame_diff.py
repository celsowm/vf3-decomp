#!/usr/bin/env python3
"""pvr2_frame_diff.py - compare two frames pixel by pixel.

The port renders a frame with its own PVR2 model; the reference emulator
renders the same frame with the hardware model.  This tool says how close they
are: the number of differing pixels, the largest channel error, the first
differing pixel, and (optionally) a difference image.

Both inputs are either a binary PPM (P6, what the port writes) or a raw RGB
dump of --width x --height bytes (what the emulator's TEST_AUTOMATION build
writes, one frame at a time).

  python tools/pvr2_frame_diff.py ours.ppm ref.raw --width 640 --height 480
  python tools/pvr2_frame_diff.py ours.ppm ref.ppm --out diff.ppm --tolerance 1
"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path


def read_ppm(path: Path) -> tuple[int, int, bytearray]:
    blob = path.read_bytes()
    if not blob.startswith(b'P6'):
        raise SystemExit(f'{path}: not a binary PPM')
    fields = []
    pos = 2
    while len(fields) < 3:
        while pos < len(blob) and blob[pos:pos + 1].isspace():
            pos += 1
        if blob[pos:pos + 1] == b'#':
            while pos < len(blob) and blob[pos:pos + 1] not in (b'\n', b'\r'):
                pos += 1
            continue
        start = pos
        while pos < len(blob) and not blob[pos:pos + 1].isspace():
            pos += 1
        fields.append(int(blob[start:pos]))
    pos += 1                       # exactly one whitespace byte after the maxval
    w, h, maxval = fields
    if maxval != 255:
        raise SystemExit(f'{path}: only 8-bit PPM is supported')
    data = bytearray(blob[pos:pos + w * h * 3])
    if len(data) != w * h * 3:
        raise SystemExit(f'{path}: truncated ({len(data)} of {w * h * 3} bytes)')
    return w, h, data


def read_raw(path: Path, w: int, h: int) -> tuple[int, int, bytearray]:
    blob = path.read_bytes()
    need = w * h * 3
    if len(blob) < need:
        raise SystemExit(f'{path}: truncated ({len(blob)} of {need} bytes)')
    return w, h, bytearray(blob[:need])


def read_any(path: Path, w: int, h: int) -> tuple[int, int, bytearray]:
    blob = path.read_bytes()[:2]
    if blob == b'P6':
        return read_ppm(path)
    return read_raw(path, w, h)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('a', type=Path)
    ap.add_argument('b', type=Path)
    ap.add_argument('--width', type=int, default=640)
    ap.add_argument('--height', type=int, default=480)
    ap.add_argument('--tolerance', type=int, default=0,
                    help='per-channel error that still counts as equal')
    ap.add_argument('--overlap', action='store_true',
                    help='compare the shared top-left region when frame dimensions differ')
    ap.add_argument('--out', type=Path, help='write a difference image (PPM)')
    ap.add_argument('--period', type=int, metavar='N',
                    help='count differing pixels at each position of a repeating N×N grid')
    ap.add_argument('--max-report', type=int, default=10)
    a = ap.parse_args()
    if a.period is not None and not 1 <= a.period <= 32:
        ap.error('--period must be between 1 and 32')

    w1, h1, da = read_any(a.a, a.width, a.height)
    w2, h2, db = read_any(a.b, a.width, a.height)
    if (w1, h1) != (w2, h2) and not a.overlap:
        raise SystemExit(f'size mismatch: {w1}x{h1} vs {w2}x{h2}')
    w, h = min(w1, w2), min(h1, h2)

    tol = a.tolerance
    differ = 0
    worst = 0
    first = None
    phase = [[0] * a.period for _ in range(a.period)] if a.period else None
    diff = bytearray(w * h * 3)
    for i in range(w * h):
        y, x = divmod(i, w)
        o1, o2 = 3 * (y * w1 + x), 3 * (y * w2 + x)
        dr = da[o1] - db[o2]
        dg = da[o1 + 1] - db[o2 + 1]
        dbl = da[o1 + 2] - db[o2 + 2]
        m = max(abs(dr), abs(dg), abs(dbl))
        if m > worst:
            worst = m
        if m > tol:
            differ += 1
            if phase is not None:
                phase[y % a.period][x % a.period] += 1
            if first is None:
                first = (x, y, tuple(da[o1:o1 + 3]), tuple(db[o2:o2 + 3]), m)
            o = 3 * i
            diff[o] = 255 if dr else 0
            diff[o + 1] = 255 if dg else 0
            diff[o + 2] = 255 if dbl else 0

    total = w * h
    print(f'{a.a} vs {a.b}: {w}x{h}')
    if (w1, h1) != (w2, h2):
        print(f'  shared top-left region of {w1}x{h1} and {w2}x{h2}')
    print(f'  differing pixels: {differ} / {total} ({100.0 * differ / total:.4f}%)'
          f'  tolerance {tol}')
    print(f'  largest channel error: {worst}')
    if first is not None:
        x, y, ours, theirs, m = first
        print(f'  first difference at ({x},{y}): ours {ours} reference {theirs} (delta {m})')
    if phase is not None:
        print(f'  difference counts by (y mod {a.period}, x mod {a.period}):')
        for row in phase:
            print('   ', ' '.join(f'{count:5d}' for count in row))
    if a.out is not None:
        header = f'P6\n{w} {h}\n255\n'.encode()
        a.out.write_bytes(header + bytes(diff))
        print(f'  difference image: {a.out}')
    return 0 if differ == 0 and (w1, h1) == (w2, h2) else 1


if __name__ == '__main__':
    sys.exit(main())
