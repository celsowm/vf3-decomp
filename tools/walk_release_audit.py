#!/usr/bin/env python3
"""Compare the arcade walk release checkpoint, RAM journal and SDL trace."""

import argparse
from bisect import bisect_left
from fractions import Fraction
import json
from pathlib import Path
import struct
from types import SimpleNamespace

from flycast_ram import ADDRESS_MASK
from physics_audit import actor_writes, load_arcade, load_trace
from st0b_height_queries import cycles, float_word, registers
from st0b_root_audit import bits, round_zero, validate
from st0b_walk_transitions import COPY_ROOT, CORRECT_ROOT, POSE, SET_MOTION


def audit(args):
    trace = args.capture / 'arcade_polls.csv'
    journal = actor_writes(SimpleNamespace(trace=trace, log=args.capture / 'run.log', press=args.press,
                                          end=args.end, actor=0, actor_address=args.actor_address,
                                          command='root-writes', axis='x'))
    polls = load_arcade(trace)
    before, after = (polls[journal[side]['poll'], 0] for side in ('before', 'after'))
    validate((before['stage'], before['identity'], after['identity']), (12, 0, 0), 'ST0C Akira')
    validate((before['dc_pressed'], after['dc_pressed']), (0, 0), 'neutral packets at clip exit')
    validate([int(write['pc'], 16) for write in journal['writes']], [COPY_ROOT, CORRECT_ROOT],
             'horizontal root write sequence')
    checkpoints = cycles(args.capture, (COPY_ROOT, CORRECT_ROOT, SET_MOTION, POSE))

    def snapshots(pc, first, last):
        hits = checkpoints[pc]
        for index in range(bisect_left(hits, first), bisect_left(hits, last)):
            state = registers(args.capture, pc, index)
            if state[14] & ADDRESS_MASK == args.actor_address:
                yield hits[index], state

    window = before['cycles'], after['cycles']
    (copy_cycle, copy), = snapshots(COPY_ROOT, *window)
    (correction_cycle, correction), = snapshots(CORRECT_ROOT, *window)
    (_, motion), = snapshots(SET_MOTION, *window)
    (pose_cycle, pose) = list(snapshots(POSE, polls[before['poll'] - 8, 0]['cycles'], copy_cycle))[-1]
    validate(motion[5] & 0xffff, after['motion'], 'idle clip store')
    pose_bits = [pose[index] >> 16 for index in (50, 52)]
    validate(copy[24], pose_bits[0], 'X from the preceding pose')
    offset = [float_word(correction[index]) for index in (24, 23)]
    predicted = [round_zero(Fraction(float_word(word)) - Fraction(delta))
                 for word, delta in zip(pose_bits, offset, strict=True)]
    validate(predicted, list(correction[25:27][::-1]), 'rotated correction result registers')
    validate(predicted, [bits(after[axis]) for axis in ('x', 'z')], 'final horizontal root')
    validate([copy[24], predicted[0]], [int(write['bits'], 16) for write in journal['writes']],
             'register values against the RAM journal')

    prior_trace, sdl_trace = (load_trace(path) for path in (args.dreamcast, args.sdl))
    prior, sdl = prior_trace[args.tick, 0], sdl_trace[args.tick, 0]
    sdl_before = sdl_trace[args.tick - 1, 0]
    for axis in ('x', 'y', 'z'):
        validate(bits(prior[axis]), bits(after[axis]), f'previous 47-tick replay final {axis}')
    for row, observed in ((sdl_before, before), (sdl, after)):
        validate((row['stage'], row['identity'], int(row['motion']), int(row['motion_frame'])),
                 (observed['stage'], observed['identity'], observed['motion'], observed['motion_frame']),
                 'SDL and captured player clip and phase')
    result = dict(capture=str(args.capture), stage='ST0C', player='Akira', tick=args.tick,
                  before=dict(poll=before['poll'], clip=hex(before['motion']), phase=before['motion_frame']),
                  after=dict(poll=after['poll'], clip=hex(after['motion']), phase=after['motion_frame']),
                  cycles=dict(prior_pose=pose_cycle, copy=copy_cycle, correction=correction_cycle),
                  prior_pose_xz=list(map(float_word, pose_bits)), rotated_offset_xz=offset,
                  dreamcast_final_xz=[after['x'], after['z']], sdl_final_xz=[sdl['x'], sdl['z']],
                  sdl_final_minus_dreamcast_pose_x=sdl['x'] - float_word(pose_bits[0]),
                  dreamcast_final_minus_sdl_x=after['x'] - sdl['x'], journal=journal['writes'])
    args.out.write_text(json.dumps(result, indent=2, allow_nan=False) + '\n', encoding='utf-8')
    print(args.out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('capture', 'dreamcast', 'sdl', 'out'):
        parser.add_argument(name, type=Path)
    for name in ('press', 'end', 'tick', 'actor-address'):
        parser.add_argument(f'--{name}', required=True, type=lambda value: int(value, 0))
    args = parser.parse_args()
    args.actor_address &= ADDRESS_MASK
    try:
        audit(args)
    except (OSError, IndexError, KeyError, ValueError, struct.error) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
