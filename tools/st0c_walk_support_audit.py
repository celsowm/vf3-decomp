#!/usr/bin/env python3
"""Verify the ST0C floor-to-actor height adjustment during Akira's walk."""

import argparse
from bisect import bisect_left, bisect_right
from fractions import Fraction
import json
from pathlib import Path
import struct

from flycast_ram import ADDRESS_MASK
from physics_audit import load_arcade, load_trace
from st0b_height_queries import cycles, float_word, registers
from st0b_root_audit import APPLY_Y, MOTION_Y, PAIR_Y, SUPPORT_MIX, SUPPORT_OFFSET, SUPPORT_RANGE
from st0b_root_audit import bits, round_zero, validate


FLOOR_Y = 0x0c0c7ea0


def audit(capture, sdl_path, start_poll, end_poll):
    actor = 0x0c1fefe4
    pcs = {FLOOR_Y: 14, MOTION_Y: 14, SUPPORT_RANGE: 14, SUPPORT_MIX: 14, SUPPORT_OFFSET: 14,
           APPLY_Y[0]: 4, PAIR_Y: 4}
    captured = {}
    for pc, hits in cycles(capture, pcs).items():
        captured[pc] = [(cycle, regs) for index, cycle in enumerate(hits)
                        if (regs := registers(capture, pc, index))[pcs[pc]] & ADDRESS_MASK == actor]
    timestamps = {pc: [cycle for cycle, _ in entries] for pc, entries in captured.items()}
    trace = load_arcade(capture / 'arcade_polls.csv')
    polls = [trace[poll, 0] for poll in range(start_poll, end_poll + 1)]
    for row in polls:
        validate((row['scene'], row['substate'], row['stage'], row['identity']), (7, 9, 12, 0),
                 f"poll {row['poll']} in active ST0C with Akira")
    poll_cycles = [row['cycles'] for row in polls]

    def latest(pc, cycle):
        index = bisect_right(timestamps[pc], cycle) - 1
        if index < 0:
            raise ValueError(f'no checkpoint for {pc:#010x} by cycle {cycle}')
        return captured[pc][index]

    def adjustment(apply_cycle, apply, y_before):
        offset_cycle, offset = latest(SUPPORT_OFFSET, apply_cycle)
        mix_cycle, mix = latest(SUPPORT_MIX, offset_cycle)
        range_cycle, bounds = latest(SUPPORT_RANGE, mix_cycle)
        validate(sorted(bounds[25:27], key=float_word), sorted(offset[35:37], key=float_word),
                 'captured support heights')
        weight, difference, lower = (Fraction(float_word(mix[reg])) for reg in (21, 26, 27))
        target = round_zero(weight * difference + lower)
        validate(offset[34], target, 'fused target height')
        validate(offset[24], y_before, 'Y before support')
        limit = abs(float_word(offset[27]))
        change = float_word(round_zero(Fraction(float_word(target)) - Fraction(float_word(y_before))))
        correction = bits(max(-limit, min(limit, change)))
        validate(offset[25], correction, 'bounded offset')
        validate(apply[24], correction if offset[13] else 0, 'applied offset')
        value = round_zero(Fraction(float_word(y_before)) + Fraction(float_word(apply[24])))
        validate(apply[23], value, 'adjusted root Y')
        return dict(range_cycle=range_cycle, y_before=float_word(y_before), y_after=float_word(value),
                    selected_heights=list(map(float_word, bounds[25:27])), weight=float(weight),
                    target=float_word(target), limit=limit, adjustment=float_word(apply[24]))

    floor_cycle, floor = latest(FLOOR_Y, poll_cycles[0])
    first_apply = bisect_left(timestamps[APPLY_Y[0]], floor_cycle)
    init_cycle, init_regs = captured[APPLY_Y[0]][first_apply]
    opening = adjustment(init_cycle, init_regs, floor[25])
    sdl_opening = load_trace(sdl_path)[0, 0]['y']
    validate(bits(sdl_opening), floor[25], 'SDL starting Y and original mesh height')
    rows = []
    applications = captured[APPLY_Y[0]]
    for index, (cycle, apply) in enumerate(applications[:-1]):
        if not poll_cycles[0] < cycle < poll_cycles[-1]:
            continue
        motion_cycle, motion = latest(MOTION_Y, cycle)
        row = adjustment(cycle, apply, motion[27])
        if not applications[index - 1][0] < motion_cycle <= row['range_cycle']:
            raise ValueError('motion and support capture did not come from the same tick')
        pair_index = bisect_left(timestamps[PAIR_Y], cycle)
        pair_cycle, pair = captured[PAIR_Y][pair_index]
        observed_poll = polls[bisect_left(poll_cycles, pair_cycle)]
        if not cycle <= pair_cycle <= observed_poll['cycles'] < applications[index + 1][0]:
            raise ValueError('pair correction and Maple sample did not come from the same tick')
        expected = round_zero(Fraction(row['y_after']) + Fraction(float_word(pair[26])))
        validate(pair[23], expected, 'Y after opponent spacing')
        validate(bits(observed_poll['y']), expected, 'Y observed by Maple')
        row.update(poll=observed_poll['poll'], game_frame=observed_poll['game_frame'],
                   clip=hex(observed_poll['motion']), phase=observed_poll['motion_frame'],
                   y_motion_delta=float_word(motion[36]), y_pair_delta=float_word(pair[26]),
                   y_final=observed_poll['y'])
        rows.append(row)
    if not rows:
        raise ValueError('no complete support updates in the specified walk window')
    return dict(initialization=dict(floor_cycle=floor_cycle, apply_cycle=init_cycle, sdl_y=sdl_opening, **opening),
                checked_updates=len(rows), updates=rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('capture', 'sdl', 'out'):
        parser.add_argument(name, type=Path)
    parser.add_argument('--start', type=int, default=2228)
    parser.add_argument('--end', type=int, default=2314)
    args = parser.parse_args()
    try:
        report = audit(args.capture, args.sdl, args.start, args.end)
        args.out.write_text(json.dumps(report, indent=2, allow_nan=False) + '\n', encoding='utf-8')
    except (OSError, ValueError, IndexError, KeyError, struct.error) as error:
        parser.error(str(error))
    print(f"{report['checked_updates']} support updates: {args.out}")


if __name__ == '__main__':
    main()
