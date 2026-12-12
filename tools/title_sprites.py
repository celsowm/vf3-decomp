#!/usr/bin/env python3
"""Export local SDL sprite commands from a cold reference TA capture."""

import argparse
from bisect import bisect_right
from collections import Counter
import math
import mmap
from pathlib import Path
import struct
import tempfile

from pvr2_scanout import load_state
from ta_split import BLOCK, MARKER


WORD = struct.Struct('<I')
HEADER = struct.Struct('<8sII')
RECT = struct.Struct('<I8f')
PAGE_BYTES = 512 * 512 * 2


def uv(word):
    return struct.unpack('<2f', struct.pack('<II', word & 0xffff0000, word << 16 & 0xffffffff))


def pages(snapshot, assets):
    _, vram = load_state(snapshot)
    contents = bytes(vram)
    by_address = {}
    for name, texture in assets.items():
        address = contents.find(texture)
        if address >= 0:
            if address % 8 or contents.find(texture, address + 1) >= 0:
                raise ValueError(f'{snapshot}: ambiguous address for {name}')
            by_address[address] = name
    if not by_address:
        raise ValueError(f'{snapshot}: no matching texture pages')
    return by_address


def rectangle(data, start):
    ax, ay, az, bx, by, bz, cx, cy, cz, dx, dy = struct.unpack_from('<11f', data, start + 36)
    au, av = uv(WORD.unpack_from(data, start + 84)[0])
    bu, bv = uv(WORD.unpack_from(data, start + 88)[0])
    cu, cv = uv(WORD.unpack_from(data, start + 92)[0])
    if not all(math.isfinite(v) for v in (ax, ay, bx, by, cx, cy, dx, dy, az, bz, cz,
                                          au, av, bu, bv, cu, cv)):
        raise ValueError('non-finite sprite vertex')
    if (max(abs(ax-dx), abs(ay-by), abs(bx-cx), abs(cy-dy)) > 0.001 or
            az != bz or az != cz or au > bu or av != bv or bu != cu or
            not all(0 <= v <= 1 for v in (au, av, cu, cv))):
        raise ValueError('sprite does not describe an axis-aligned rectangle with affine UVs')
    return ax, ay, cx, cy, au, av, cu, cv


def write_c_array(path, data):
    with path.open('w', encoding='ascii', newline='\n') as stream:
        stream.write('/* Generated from the local opening TA capture. */\n#include <stddef.h>\n\n')
        stream.write('const unsigned char vf3_title_sprite_track[] = {\n')
        for offset in range(0, len(data), 24):
            stream.write('    ' + ', '.join(f'0x{byte:02x}' for byte in data[offset:offset + 24]) + ',\n')
        stream.write('};\nconst size_t vf3_title_sprite_track_size = sizeof vf3_title_sprite_track;\n')


def export(capture, snapshots, first, last, output, c_output=None):
    boundaries = [marker for marker, _ in snapshots]
    frames = [[] for _ in range(last - first + 1)]
    names = {}
    with capture.open('rb') as source, mmap.mmap(source.fileno(), 0, access=mmap.ACCESS_READ) as data:
        marker = None
        for start in range(0, len(data) - BLOCK + 1, BLOCK):
            if data[start:start+4] == MARKER:
                marker = WORD.unpack_from(data, start + 4)[0]
                if marker > last:
                    break
                continue
            if marker is None or marker < first or start + 3 * BLOCK > len(data):
                continue
            pcw, _, tsp, tcw, color = struct.unpack_from('<5I', data, start)
            if pcw != 0xa0000009 or tcw >> 21 != 0xc0 or tsp & 63 != 54:
                continue
            if WORD.unpack_from(data, start + BLOCK)[0] >> 29 != 7:
                continue
            index = bisect_right(boundaries, marker) - 1
            address = (tcw & 0x1fffff) * 8
            if index < 0 or address not in snapshots[index][1]:
                raise ValueError(f'TA {marker}: unmapped sprite page at {address:#x}')
            if color != 0xffffffff or (tsp >> 13) & 3 != 1:
                raise ValueError(f'TA {marker}: unsupported sprite shading {color:#x}, {tsp:#x}')
            name = snapshots[index][1][address]
            slot = names.setdefault(name, len(names))
            frames[marker - first].append(RECT.pack(slot, *rectangle(data, start)))
        if marker is None or marker <= last:
            raise ValueError(f'capture ends before frame {last} has completed')
    if not names:
        raise ValueError('no sprite packets found')
    output.parent.mkdir(parents=True, exist_ok=True)
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=output.parent, delete=False) as stream:
            temporary = Path(stream.name)
            stream.write(HEADER.pack(b'VF3SPRT1', len(frames), len(names)))
            for name in names:
                stream.write(struct.pack('<16s', name.encode('ascii')))
            offset = 0
            for frame in frames:
                stream.write(WORD.pack(offset))
                offset += len(frame)
            stream.write(WORD.pack(offset))
            for frame in frames:
                stream.writelines(frame)
        temporary.replace(output)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)
    if c_output is not None:
        write_c_array(c_output, output.read_bytes())
    totals = Counter()
    for frame in frames:
        totals.update(WORD.unpack_from(row)[0] for row in frame)
    for name, slot in names.items():
        print(f'{name}: {totals[slot]} sprite submissions')
    print(f'{output}: {sum(totals.values())} sprites across TA {first}–{last}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('capture', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--snapshot', type=Path, action='append', required=True,
                        help='PVR capture with its starting TA marker as the file suffix')
    parser.add_argument('--first', type=int, default=149, help='first TA marker of playback')
    parser.add_argument('--last', type=int, required=True, help='last TA marker of playback')
    parser.add_argument('--assets', type=Path, default=Path('extract/gamedata'))
    parser.add_argument('--c-output', type=Path, help='generate a C array of the sprite commands')
    args = parser.parse_args()
    try:
        if not 0 <= args.first <= args.last:
            raise ValueError('invalid frame range')
        assets = {path.name: path.read_bytes() for path in args.assets.glob('CP_M_*.BIN')}
        if any(len(blob) != PAGE_BYTES for blob in assets.values()):
            raise ValueError('expected 512×512 YUV422 portrait pages')
        snapshots = sorted((int(path.suffix[1:]), pages(path, assets)) for path in args.snapshot)
        export(args.capture, snapshots, args.first, args.last, args.output, args.c_output)
    except (OSError, ValueError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
