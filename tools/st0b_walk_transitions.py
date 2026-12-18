#!/usr/bin/env python3
"""Match ST0B walk transitions and horizontal root writes to Flycast checkpoints."""

import argparse
from bisect import bisect_left, bisect_right
from collections import defaultdict
from fractions import Fraction
import json
from pathlib import Path
import struct

from flycast_ram import ADDRESS_MASK
from physics_audit import RAM_WRITE
from stage_objects import PLATFORM_TICK_RETURN, training_platform_frames
from st0b_height_queries import CHECKPOINT, cycles, float_word, registers
from st0b_root_audit import bits, round_zero, validate


POSE = 0x0c09e49e
COPY_ROOT = 0x0c0ad284
CORRECT_ROOT = 0x0c0af7b0
SET_MOTION = 0x0c0ad2bc
LOCAL_X = 0x0c0af78e
LOCAL_Z = 0x0c0af794


def root_journal(directory, anchors, actor):
    writes = defaultdict(list)
    slot = 0
    with (directory / 'run.log').open(encoding='utf-8', errors='replace') as log:
        for line in log:
            checkpoint = CHECKPOINT.match(line)
            if checkpoint and int(checkpoint[1], 16) & ADDRESS_MASK == PLATFORM_TICK_RETURN:
                cycle = int(checkpoint[2])
                if slot < len(anchors) and cycle == anchors[slot]:
                    slot += 1
                if slot == len(anchors):
                    break
            match = RAM_WRITE.match(line)
            if not match or slot == 0 or match[5] != '4':
                continue
            offset = int(match[4], 16) - actor
            if offset in (0x10, 0x18):
                writes[slot].append(dict(axis='x' if offset == 0x10 else 'z',
                                         pc=f'{(int(match[2], 16) & ADDRESS_MASK) - 2:08x}',
                                         pr=f'{int(match[3], 16) & ADDRESS_MASK:08x}',
                                         ta=int(match[1]), value=float_word(int(match[6], 16))))
    validate(slot, len(anchors), 'write journal callback count')
    return writes


def audit(capture, ram, neutral, samples, local_capture=None):
    frames = list(training_platform_frames(ram, samples))
    controls = list(training_platform_frames(neutral, samples))
    validate([f['game_frame'] for f in frames], [f['game_frame'] for f in controls], 'neutral frames')
    anchors = cycles(ram, (PLATFORM_TICK_RETURN,))[PLATFORM_TICK_RETURN][:samples]
    observed = cycles(capture, (PLATFORM_TICK_RETURN, POSE, COPY_ROOT, CORRECT_ROOT, SET_MOTION))
    callbacks = observed[PLATFORM_TICK_RETURN]
    start = bisect_left(callbacks, anchors[0])
    validate(callbacks[start:start + samples], anchors, 'matched platform callbacks')
    actor = frames[0]['actor_y_addresses'][0] - 0x14
    journal = root_journal(capture, anchors, actor)
    local = cycles(local_capture, (LOCAL_X, LOCAL_Z, CORRECT_ROOT)) if local_capture else None

    def checkpoints(pc, a, b, directory=capture, log=observed):
        hits = log[pc]
        result = []
        for index in range(bisect_right(hits, a), bisect_right(hits, b)):
            regs = registers(directory, pc, index)
            if regs[14] & ADDRESS_MASK == actor:
                result.append((hits[index], regs))
        return result

    rows = []
    for slot, (prior, frame) in enumerate(zip(frames, frames[1:]), start=1):
        before, after = prior['actors'][0], frame['actors'][0]
        prior_xz, current_xz = before['position'][::2], after['position'][::2]
        if before['motion'] == after['motion'] and prior_xz == current_xz:
            continue
        a, b = anchors[slot - 1:slot + 1]
        root_writes = journal[slot]
        for axis, expected in zip(('x', 'z'), current_xz, strict=True):
            values = [entry['value'] for entry in root_writes if entry['axis'] == axis]
            validate(bits(values[-1]), bits(expected), f"{frame['game_frame']} final {axis}")

        motion = [(cycle, regs[5] & 0xffff) for cycle, regs in checkpoints(SET_MOTION, a, b)]
        if before['motion'] != after['motion']:
            validate(motion[-1][1], after['motion'], 'final motion store')
        preceding_pose = checkpoints(POSE, anchors[max(0, slot - 2)], a)
        pose_cycle, pose = preceding_pose[-1]
        pose_xz = tuple(float_word(pose[index] >> 16) for index in (50, 52))
        copies = []
        for cycle, regs in checkpoints(COPY_ROOT, a, b):
            validate(regs[24], bits(pose_xz[0]), f"{frame['game_frame']} copy of preceding pose X")
            copies.append(dict(cycle=cycle, x=float_word(regs[24]), prior_pose_cycle=pose_cycle))
        captured_corrections = checkpoints(CORRECT_ROOT, a, b)
        local_inputs = {}
        if local is not None:
            inputs = [checkpoints(pc, a, b, local_capture, local) for pc in (LOCAL_X, LOCAL_Z, CORRECT_ROOT)]
            for (xc, x), (zc, z), (rc, rotated) in zip(*inputs, strict=True):
                if not xc <= zc <= rc:
                    raise ValueError('local offset checkpoints are out of order')
                validate(x[4], z[4], 'rotation angle at each load')
                local_inputs[rc] = (x, z, rotated)
            validate(sorted(local_inputs), [cycle for cycle, _ in captured_corrections], 'correction checkpoint cycles')
        corrections = []
        for cycle, regs in captured_corrections:
            subtract_xz = tuple(float_word(regs[index]) for index in (24, 23))
            predicted = tuple(round_zero(Fraction(pos) - Fraction(delta)) for pos, delta in
                              zip(pose_xz, subtract_xz, strict=True))
            actual = (regs[26], regs[25])
            validate(actual, predicted, f"{frame['game_frame']} correction after transition")
            correction = dict(cycle=cycle, local_offset_rotated_xz=subtract_xz, result_xz=list(map(float_word, actual)))
            if local_inputs:
                x, z, rotated = local_inputs[cycle]
                validate(rotated[23:27], regs[23:27], 'repeat capture of rotated offset and root')
                local_x, local_z = float_word(x[24]), float_word(z[24])
                yaw = x[4] & 0xffff
                cardinal = {0: (local_x, local_z), 0x4000: (local_z, -local_x),
                            0x8000: (-local_x, -local_z), 0xc000: (-local_z, local_x)}
                if yaw in cardinal:
                    validate(subtract_xz, cardinal[yaw], 'offset at the captured quarter-turn yaw')
                correction.update(local_offset_xz=[local_x, local_z], yaw=hex(yaw),
                                  cardinal_rotation_checked=yaw in cardinal)
            corrections.append(correction)
        rows.append(dict(game_frame=frame['game_frame'], motion_from=hex(before['motion']), motion_to=hex(after['motion']),
                         before_xz=prior_xz, after_xz=current_xz, preceding_pose_xz=pose_xz,
                         copies=copies, corrections=corrections, motion_stores=motion, root_writes=root_writes))
    return dict(frame_range=[frames[0]['game_frame'], frames[-1]['game_frame']], compared_frames=samples,
                control_root_changes=sum(a['actors'][0]['position'][::2] != b['actors'][0]['position'][::2]
                                         for a, b in zip(controls, controls[1:])), transitions=rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('capture', type=Path)
    parser.add_argument('ram', type=Path)
    parser.add_argument('neutral', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--samples', type=int, default=121)
    parser.add_argument('--local-capture', type=Path)
    args = parser.parse_args()
    if args.samples < 3:
        parser.error('at least three inclusive callbacks are required')
    try:
        report = audit(args.capture, args.ram, args.neutral, args.samples, args.local_capture)
        args.out.write_text(json.dumps(report, indent=2, allow_nan=False) + '\n', encoding='utf-8')
    except (OSError, ValueError, IndexError, struct.error) as error:
        parser.error(str(error))
    print(f"{len(report['transitions'])} transitions in {args.samples} frames: {args.out}")


if __name__ == '__main__':
    main()
