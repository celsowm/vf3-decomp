#!/usr/bin/env python3
"""Trace the ST0B support-height and root writes through captured game frames."""

import argparse
from bisect import bisect_left, bisect_right
from collections import defaultdict
from fractions import Fraction
import json
from pathlib import Path
import struct

from flycast_ram import ADDRESS_MASK
from physics_audit import RAM_WRITE
from stage_objects import training_platform_frames
from st0b_height_queries import cycles, float_word, registers
from st0b_write_order import BEFORE_PLATFORM_UPDATE


MOTION_Y = 0x0c0bf488
SUPPORT_OFFSET = 0x0c0c6e52
APPLY_Y = (0x0c074816, 0x0c074822)
PAIR_Y = 0x0c07487a
SUPPORT_SAMPLE = 0x0c0c6820
SUPPORT_RANGE = 0x0c0c689e
SUPPORT_MIX = 0x0c0c6dc8
MOTION_XZ = (0x0c0bf482, 0x0c0bf48c)
PAIR_XZ = (0x0c074872, 0x0c074884)
BEFORE_MOTION_X = 0x0c0bf45c
BEFORE_MOTION_Z = 0x0c0bf484


def bits(value):
    return struct.unpack('<I', struct.pack('<f', value))[0]


def round_zero(exact):
    rounded = bits(exact)
    if abs(Fraction(float_word(rounded))) > abs(exact):
        rounded -= 1
    return rounded


def validate(actual, expected, label):
    if actual != expected:
        raise ValueError(f'{label}: saw {actual!r}, expected {expected!r}')


def frame_events(directory, anchors, sites):
    observed = cycles(directory, (*sites, BEFORE_PLATFORM_UPDATE))
    callbacks = observed[BEFORE_PLATFORM_UPDATE]
    start = bisect_left(callbacks, anchors[0])
    validate(callbacks[start:start + len(anchors)], anchors, f'{directory} callback cycles')
    events = defaultdict(list)
    for pc, actor_register in sites.items():
        hits = observed[pc]
        for index in range(bisect_right(hits, anchors[0]), bisect_left(hits, anchors[-1])):
            cycle = hits[index]
            regs = registers(directory, pc, index)
            slot = bisect_right(anchors, cycle)
            events[slot, regs[actor_register] & ADDRESS_MASK, pc].append((cycle, regs))
    return events


def one(events, slot, actor, pc):
    hits = events[slot, actor, pc]
    validate(len(hits), 1, f'callback {slot}, actor {actor:#x}, PC {pc:#x} hit count')
    return hits[0]


def writes_in_frame(directory, address, start, stop):
    lines = (directory / 'run.log').read_text(encoding='utf-8', errors='replace').splitlines()
    marker = '[vf3state] instruction 0c087e4e cycle '
    begin = lines.index(marker + str(start)) + 1
    end = lines.index(marker + str(stop), begin)
    writes = []
    for line in lines[begin:end]:
        event = RAM_WRITE.match(line)
        if event and int(event[4], 16) == address and event[5] == '4':
            writes.append(dict(pc=f'{(int(event[2], 16) & ADDRESS_MASK) - 2:08x}',
                               pr=f'{int(event[3], 16) & ADDRESS_MASK:08x}',
                               ta=int(event[1]), x=float_word(int(event[6], 16))))
    if not writes:
        raise ValueError(f'{directory}: no writes to {address:#x} between cycles {start} and {stop}')
    return writes


def audit(root_dir, mix_dir, motion_dir, anchor_dir, ram, query_report, samples):
    frames = list(training_platform_frames(ram, samples, checkpoint=BEFORE_PLATFORM_UPDATE))
    anchors = cycles(ram, (BEFORE_PLATFORM_UPDATE,))[BEFORE_PLATFORM_UPDATE][:samples]
    validate(len(anchors), samples, 'RAM callback count')
    root_events = frame_events(root_dir, anchors, {MOTION_Y: 14, SUPPORT_OFFSET: 14,
                               APPLY_Y[0]: 4, APPLY_Y[1]: 5, PAIR_Y: 4})
    mix_events = frame_events(mix_dir, anchors, {SUPPORT_SAMPLE: 14, SUPPORT_RANGE: 14,
                              SUPPORT_MIX: 14, MOTION_XZ[0]: 14, MOTION_XZ[1]: 14,
                              PAIR_XZ[0]: 4, PAIR_XZ[1]: 4})
    motion_events = frame_events(motion_dir, anchors, {BEFORE_MOTION_X: 14, BEFORE_MOTION_Z: 14})
    queries = defaultdict(list)
    for row in query_report['queries']:
        if 'actor' in row:
            queries[row['game_frame'], row['actor']].append(row)

    result = []
    for slot, (prior, frame) in enumerate(zip(frames, frames[1:]), start=1):
        game_frame = frame['game_frame']
        for actor_index, address in enumerate(frame['actor_y_addresses']):
            actor = address - 0x14
            label = f'frame {game_frame}, actor {actor:#x}'
            motion_cycle, motion = one(root_events, slot, actor, MOTION_Y)
            offset_cycle, offset = one(root_events, slot, actor, SUPPORT_OFFSET)
            apply_cycle, apply = one(root_events, slot, actor, APPLY_Y[actor_index])
            pair_cycle, pair = one(root_events, slot, actor, PAIR_Y)
            mix_cycle, mix = one(mix_events, slot, actor, SUPPORT_MIX)
            range_cycle, support_range = one(mix_events, slot, actor, SUPPORT_RANGE)
            if not motion_cycle <= range_cycle <= mix_cycle <= offset_cycle <= apply_cycle <= pair_cycle:
                raise ValueError(f'{label}: unexpected root and support write order')

            f = float_word
            height_queries = queries[game_frame, actor_index]
            writes = mix_events[slot, actor, SUPPORT_SAMPLE]
            validate(len(writes), 28, f'{label} support array writes')
            validate(len(height_queries), len(writes), f'{label} paired height inputs')
            raw = []
            for index, ((write_cycle, regs), query) in enumerate(zip(writes, height_queries, strict=True)):
                if not query['return_cycle'] <= write_cycle <= range_cycle:
                    raise ValueError(f'{label}: support array write outside its query interval')
                validate(regs[2] & ADDRESS_MASK, actor + 0x15a8 + index * 4, f'{label} support slot')
                validate(regs[25], int(query['raw_words'][2], 16), f'{label} support query return')
                raw.append(regs[25])
            validate([support_range[25], support_range[26]],
                     sorted([raw[19], raw[26]], key=f), f'{label} two selected support bounds')
            validate(sorted([offset[35], offset[36]], key=f), sorted([raw[19], raw[26]], key=f),
                     f'{label} support blend endpoints')
            target = round_zero(Fraction(f(mix[21])) * Fraction(f(mix[26])) + Fraction(f(mix[27])))
            validate(offset[34], target, f'{label} fused support blend')

            y0 = motion[27]
            validate(offset[24], y0, f'{label} Y before support')
            bound = -f(offset[27])
            correction = max(-bound, min(bound, f(round_zero(Fraction(f(target)) - Fraction(f(y0))))))
            validate(offset[25], bits(correction), f'{label} clamped support offset')
            validate(apply[24], offset[25] if offset[13] else 0, f'{label} applied support offset')
            validate(apply[23], round_zero(Fraction(f(y0)) + Fraction(f(apply[24]))), f'{label} Y after support')
            validate(pair[23], round_zero(Fraction(f(apply[23])) + Fraction(f(pair[26]))), f'{label} Y after pair')

            before = prior['actors'][actor_index]['position']
            after = frame['actors'][actor_index]['position']
            motion_xz = [one(mix_events, slot, actor, pc)[1][reg] for pc, reg in zip(MOTION_XZ, (25, 26))]
            pair_xz = [one(mix_events, slot, actor, pc)[1][reg] for pc, reg in zip(PAIR_XZ, (24, 24))]
            _, motion_x = one(motion_events, slot, actor, BEFORE_MOTION_X)
            _, motion_z = one(motion_events, slot, actor, BEFORE_MOTION_Z)
            x0 = f(motion_x[24])
            x_partial = round_zero(Fraction(x0) + Fraction(f(motion_x[35])))
            x_result = round_zero(Fraction(f(x_partial)) + Fraction(f(motion_x[33])))
            z_result = round_zero(Fraction(f(motion_z[24])) + Fraction(f(motion_z[26])))
            validate(motion_xz, [x_result, z_result], f'{label} horizontal motion writes')
            validate([pair_xz[0], pair[23], pair_xz[1]], list(map(bits, after)), f'{label} observed RAM root')
            row = dict(game_frame=game_frame, actor=actor_index, identity=frame['actors'][actor_index]['identity'],
                       motion=frame['actors'][actor_index]['motion'], prior_root=before, final_root=after,
                       x_before_motion_integration=x0, motion_root=[f(x_result), f(y0), f(z_result)],
                       support_bounds=list(map(f, (support_range[25], support_range[26]))),
                       support_weight=f(mix[21]), support_target=f(target), support_limit=bound,
                       support_offset=f(apply[24]), pair_y_offset=f(pair[26]),
                       motion_y_offset=f(motion[36]), support_flags=hex(offset[13]))
            if actor_index == 0 and before[0] != after[0]:
                row['x_root_writes'] = writes_in_frame(root_dir, actor + 0x10, anchors[slot - 1], anchors[slot])
                row['x_anchor_writes'] = writes_in_frame(anchor_dir, actor + 0x430, anchors[slot - 1], anchors[slot])
                validate(bits(row['x_root_writes'][-1]['x']), bits(after[0]), f'{label} final journaled X')
            result.append(row)
    return dict(frame_range=[frames[1]['game_frame'], frames[-1]['game_frame']],
                validated_roots=len(result), frames=result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root_capture', type=Path)
    parser.add_argument('support_capture', type=Path)
    parser.add_argument('motion_capture', type=Path)
    parser.add_argument('anchor_capture', type=Path)
    parser.add_argument('ram', type=Path)
    parser.add_argument('queries', type=Path)
    parser.add_argument('report', type=Path)
    parser.add_argument('--samples', required=True, type=int)
    args = parser.parse_args()
    if args.samples < 2:
        parser.error('at least two callbacks are required')
    try:
        report = audit(args.root_capture, args.support_capture, args.motion_capture, args.anchor_capture, args.ram,
                       json.loads(args.queries.read_text(encoding='utf-8')), args.samples)
        args.report.write_text(json.dumps(report, indent=2, allow_nan=False) + '\n', encoding='utf-8')
    except (OSError, ValueError, struct.error) as error:
        parser.error(str(error))
    print(f"{report['validated_roots']} validated root positions: {args.report}")


if __name__ == '__main__':
    main()
