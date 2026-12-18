#!/usr/bin/env python3
"""Export in-match Flycast terrain queries and their SDL replay inputs."""

import argparse
from bisect import bisect_right
from collections import Counter
import json
import math
from pathlib import Path
import re
import struct

from stage_objects import TERRAIN_HEIGHT, training_platform_frames
from st0b_write_order import BEFORE_PLATFORM_UPDATE


RETURN = 0x0c068f8e
SUPPORT_CALLER = 0x0c0c681c
CHECKPOINT = re.compile(r'^\[vf3state\] instruction ([0-9a-f]+) cycle (\d+)$', re.M)


def cycles(directory, pcs=(TERRAIN_HEIGHT, RETURN, BEFORE_PLATFORM_UPDATE)):
    result = {pc: [] for pc in pcs}
    log = (directory / 'run.log').read_text(encoding='utf-8', errors='replace')
    for pc, cycle in CHECKPOINT.findall(log):
        address = int(pc, 16) & 0x1fffffff
        if address in result:
            result[address].append(int(cycle))
    return result


def registers(directory, pc, index):
    path = directory / f'reference_state.bin.{pc + 2:08x}.{index:06d}'
    words = struct.unpack('<55Q', path.read_bytes())
    if (words[0] >> 16) & 0x1fffffff != pc + 2 or words[0] & 0xffff != 0xfa30:
        raise ValueError(f'{path}: unexpected register marker')
    return words[1:]


def float_word(word):
    return struct.unpack('<f', struct.pack('<I', word))[0]


def export(capture, ram, samples):
    observed = cycles(capture)
    anchors = cycles(ram)[BEFORE_PLATFORM_UPDATE][:samples]
    frames = list(training_platform_frames(ram, samples, checkpoint=BEFORE_PLATFORM_UPDATE))
    callbacks = observed[BEFORE_PLATFORM_UPDATE]
    if len(anchors) != samples or not set(anchors) <= set(callbacks):
        raise ValueError('RAM callbacks do not match register capture cycles')
    start = callbacks.index(anchors[0])
    if callbacks[start:start + samples] != anchors:
        raise ValueError('RAM callbacks are not consecutive in the register capture')

    queries = []
    replay = bytearray()
    entries, returns = observed[TERRAIN_HEIGHT], observed[RETURN]
    first = bisect_right(entries, anchors[0])
    last = bisect_right(entries, anchors[-1])
    if first == last:
        raise ValueError('no terrain queries between the matched callbacks')
    for index in range(first, last):
        entry_cycle = entries[index]
        return_cycle = returns[index]
        frame_index = bisect_right(anchors, entry_cycle)
        if not entry_cycle <= return_cycle <= entries[index + 1] or return_cycle > anchors[frame_index]:
            raise ValueError(f'query {index} has no return within the same callback interval')
        entry = registers(capture, TERRAIN_HEIGHT, index)
        exit_regs = registers(capture, RETURN, index)
        if entry[16] != exit_regs[16] or entry[15] - 4 != exit_regs[15]:
            raise ValueError(f'query {index} has inconsistent PR or stack pointer')

        frame = frames[frame_index]
        x_bits, z_bits, y_bits = entry[25], entry[26], exit_regs[21]
        x, z, y = map(float_word, (x_bits, z_bits, y_bits))
        row = dict(hit=index, game_frame=frame['game_frame'], entry_cycle=entry_cycle,
                   return_cycle=return_cycle, pr=f'{entry[16]:08x}', x=x, z=z, height=y,
                   raw_words=[f'{word:08x}' for word in (x_bits, z_bits, y_bits)])
        if entry[16] & 0x1fffffff == SUPPORT_CALLER:
            # This caller negates the support point's world Z in the JSR delay slot.
            matches = [i for i, addr in enumerate(frame['actor_y_addresses'])
                       if addr - 0x14 == entry[14] & 0x1fffffff]
            if len(matches) != 1:
                raise ValueError(f'query {index} has no active support actor')
            actor = matches[0]
            root_x, root_y, root_z = frame['actors'][actor]['position']
            row.update(actor=actor, root_xz_distance=math.hypot(x - root_x, -z - root_z),
                       actor_root_y=root_y)
        queries.append(row)
        replay.extend(struct.pack('<3I', x_bits, z_bits, y_bits))
        for region in frame['platforms']:
            replay.extend(struct.pack('<21f', *region['matrix'], *region['origin'], *region['size_xz']))

    support = [row for row in queries if 'actor' in row]
    report = dict(capture=str(capture), ram=str(ram), frame_range=[frames[1]['game_frame'],
                  frames[-1]['game_frame']], matched_callbacks=samples, query_count=len(queries),
                  callers=dict(Counter(row['pr'] for row in queries)),
                  support_count=len(support),
                  support_exact_root_xz=sum(row['root_xz_distance'] == 0 for row in support),
                  support_max_root_xz_distance=max((row['root_xz_distance'] for row in support), default=None),
                  queries=queries)
    return report, replay


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('capture', type=Path)
    parser.add_argument('ram', type=Path)
    parser.add_argument('report', type=Path)
    parser.add_argument('replay', type=Path)
    parser.add_argument('--samples', required=True, type=int)
    args = parser.parse_args()
    if args.samples < 2:
        parser.error('at least two callbacks are required')
    try:
        report, replay = export(args.capture, args.ram, args.samples)
        args.report.write_text(json.dumps(report, indent=2, allow_nan=False) + '\n', encoding='utf-8')
        args.replay.write_bytes(replay)
    except (OSError, ValueError, IndexError, struct.error) as error:
        parser.error(str(error))
    print(f"{report['query_count']} paired queries between {args.samples} callbacks: {args.report}")


if __name__ == '__main__':
    main()
