#!/usr/bin/env python3
"""Follow the first seven-pass point into the ST0B walking root."""

import argparse
from bisect import bisect_right
from fractions import Fraction
import json
import mmap
from pathlib import Path
import struct
import subprocess

from flycast_ram import ADDRESS_MASK
from mt_motion_find import ACTIVE_MT_POINTER, SLOT_BYTES
from physics_audit import RAM_WRITE
from stage_objects import checkpoint_field
from st0b_height_queries import CHECKPOINT, cycles, float_word, registers
from st0b_root_audit import bits, round_zero, validate
from st0b_write_order import BEFORE_PLATFORM_UPDATE


POINT_RETURN = 0x0c09db9e
POSE_INPUT = 0x0c09eb3a
STACK_SAVE = 0x0c09eb42
AIM_CALL = 0x0c09ed0e
RESTORE_X = 0x0c09d514
MATRIX_COPY_RETURN = 0x0c09e49e
ROOT_X_STORE = 0x0c0ad284
ACTOR = 0x0c1fefe4


def local_vectors(directory, point_cycles):
    latest = [None, None, None]
    vectors = {}
    with (directory / 'run.log').open(encoding='utf-8', errors='replace') as stream:
        for line in stream:
            write = RAM_WRITE.match(line)
            if write and write[5] == '4':
                offset = int(write[4], 16) - (ACTOR + 0x1d04)
                if offset in (0, 4, 8):
                    latest[offset // 4] = dict(pc=f'{(int(write[2], 16) & ADDRESS_MASK) - 2:08x}',
                                               ta=int(write[1]), value=float_word(int(write[6], 16)))
            event = CHECKPOINT.match(line)
            if event and int(event[1], 16) & ADDRESS_MASK == POINT_RETURN:
                cycle = int(event[2])
                if cycle in point_cycles:
                    if None in latest:
                        raise ValueError(f'cycle {cycle} has incomplete local point writes')
                    vectors[cycle] = tuple(latest)
    return vectors


def events(directory, observed, pc, start, stop, predicate):
    hits = observed[pc]
    selected = []
    for hit in range(bisect_right(hits, start), bisect_right(hits, stop)):
        regs = registers(directory, pc, hit)
        if predicate(regs):
            selected.append((hits[hit], regs))
    return selected


def audit(source, local, ram, root, start, stop):
    pose_pcs = (POSE_INPUT, STACK_SAVE, AIM_CALL, RESTORE_X, MATRIX_COPY_RETURN, ROOT_X_STORE)
    observed = cycles(source, (*pose_pcs, BEFORE_PLATFORM_UPDATE))
    local_observed = cycles(local, (POINT_RETURN, BEFORE_PLATFORM_UPDATE))
    anchors = cycles(ram, (BEFORE_PLATFORM_UPDATE,))[BEFORE_PLATFORM_UPDATE]
    first_frame = root['frame_range'][0]
    vectors = local_vectors(local, set(local_observed[POINT_RETURN]))
    frames = []
    for frame in range(start, stop + 1):
        index = frame - first_frame
        a, b = anchors[index:index + 2]
        for capture in (observed, local_observed):
            if a not in capture[BEFORE_PLATFORM_UPDATE] or b not in capture[BEFORE_PLATFORM_UPDATE]:
                raise ValueError(f'frame {frame} has no matching callback bounds')

        def same_actor(regs):
            return regs[14] & ADDRESS_MASK == ACTOR

        def first_point(regs):
            return same_actor(regs) and regs[11] & ADDRESS_MASK == ACTOR + 0x1efc and regs[13] == 7

        points = events(local, local_observed, POINT_RETURN, a, b, first_point)
        loaded, saved, aims, copies, root_writes = (
            events(source, observed, pc, a, b, same_actor)
            for pc in (POSE_INPUT, STACK_SAVE, AIM_CALL, MATRIX_COPY_RETURN, ROOT_X_STORE))
        if not points:
            raise ValueError(f'frame {frame} has no first-point captures')
        legs = []
        for point, load, save, aim, copy in zip(points, loaded, saved, aims, copies, strict=True):
            if not point[0] <= load[0] <= save[0] <= aim[0] <= copy[0]:
                raise ValueError(f'frame {frame} has inconsistent pose call order')
            point_words = point[1][25:28]
            local_writes = vectors[point[0]]
            local_x, local_y, local_z = (write['value'] for write in local_writes)
            matrix = [Fraction(float_word(word >> 16)) for word in point[1][38:54]]
            world_x = matrix[0] * Fraction(local_x) + matrix[4] * Fraction(local_y) + matrix[8] * Fraction(local_z) + matrix[12]
            validate(round_zero(world_x), point_words[0], f'{frame} transformed local X')
            for label, state in (('XF load', load), ('stack save', save), ('matrix copy', copy)):
                validate(tuple(word >> 16 for word in state[1][50:53]), point_words, f'{frame} {label} translation')
            scratch = aim[1][5]
            validate(save[1][4], scratch + 0x30, f'{frame} saved translation address')
            validate(copy[1][5] & ADDRESS_MASK, ACTOR + 0x440, f'{frame} matrix copy end address')
            restored = events(source, observed, RESTORE_X, aim[0] - 1, copy[0], lambda r: r[14] == scratch)
            validate(len(restored), 1, f'{frame} X restore count')
            validate(restored[0][1][24], point_words[0], f'{frame} preserved X')
            legs.append(dict(point_cycle=point[0], matrix_cycle=copy[0],
                             translation=list(map(float_word, point_words)), scratch=f'{scratch:08x}',
                             local_writes=local_writes, transform_x_row=list(map(float, matrix[0::4]))))
        row = next(row for row in root['frames'] if row['game_frame'] == frame and row['actor'] == 0)
        transition = []
        for cycle, regs in root_writes:
            if not frames or cycle >= legs[0]['point_cycle']:
                raise ValueError(f'frame {frame} selected root store does not precede new pose')
            x = float_word(regs[24])
            validate(x, frames[-1]['pose_passes'][-1]['translation'][0], f'{frame} preceding pose X')
            validate(x, row['final_root'][0], f'{frame} root X')
            transition.append(dict(cycle=cycle, x=x, prior_matrix_cycle=frames[-1]['pose_passes'][-1]['matrix_cycle']))
        frames.append(dict(game_frame=frame, motion=row['motion'], root_x=row['final_root'][0],
                           pose_passes=legs, transition_root_stores=transition))
    return dict(frame_range=[start, stop], pose_passes=sum(len(row['pose_passes']) for row in frames),
                root_stores=sum(len(row['transition_root_stores']) for row in frames), frames=frames)


def verify_mt(report, ram, first_frame, sampler, archive, disc_pack):
    with disc_pack.open('rb') as stream:
        source_table = stream.read(SLOT_BYTES)
    paths = sorted(ram.glob('reference_state.bin.[0-9][0-9][0-9][0-9][0-9][0-9]'))
    for row in report['frames']:
        index = row['game_frame'] - first_frame + 1
        with paths[index].open('rb') as stream, mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as state:
            frame, = checkpoint_field(state, 0x0c1fd7c8, '<I')
            validate(frame, row['game_frame'], 'MT checkpoint frame')
            table, = checkpoint_field(state, ACTIVE_MT_POINTER, '<I')
            validate(checkpoint_field(state, table, f'<{SLOT_BYTES}s')[0] == source_table, True,
                     f'{frame} active MT pack table')
            motion, phase = checkpoint_field(state, ACTOR + 0x3c, '<2H')
            cycle, = checkpoint_field(state, ACTOR + 0x1a00, '<H')
            expected = checkpoint_field(state, ACTOR + 0x1d04, '<3I')
        validate(motion, row['motion'], f'{frame} MT motion')
        command = [str(sampler.resolve()), str(archive), disc_pack.name, hex(motion), str(cycle),
                   str(phase), '1', '--verify-source-cycle']
        output = subprocess.run(command, capture_output=True, text=True)
        if output.returncode:
            raise ValueError(f'MT sampler failed for frame {frame}: {output.stderr.strip()}')
        line = next(line for line in output.stdout.splitlines() if line.startswith('frame='))
        actual = tuple(bits(float(value)) for value in line.split()[2:5])
        validate(actual, expected, f'{frame} native MT root channels')
        row['mt_sample'] = dict(asset=disc_pack.name, frame=phase, cycle=cycle,
                                local_point=list(map(float_word, actual)), verified_words=3)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('local', type=Path)
    parser.add_argument('ram', type=Path)
    parser.add_argument('root_report', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--frames', type=int, nargs=2, required=True, metavar=('FIRST', 'LAST'))
    parser.add_argument('--verify-mt', nargs=3, type=Path, metavar=('SAMPLER', 'VFA', 'DISC_PACK'))
    args = parser.parse_args()
    try:
        root = json.loads(args.root_report.read_text(encoding='utf-8'))
        if not root['frame_range'][0] <= args.frames[0] <= args.frames[1] <= root['frame_range'][1]:
            raise ValueError('requested frames are outside the root report')
        report = audit(args.source, args.local, args.ram, root, *args.frames)
        if args.verify_mt:
            verify_mt(report, args.ram, root['frame_range'][0], *args.verify_mt)
        args.out.write_text(json.dumps(report, indent=2, allow_nan=False) + '\n', encoding='utf-8')
    except (OSError, ValueError, IndexError, KeyError, struct.error, StopIteration) as error:
        parser.error(str(error))
    print(f"{report['pose_passes']} verified pose passes, {report['root_stores']} matching root stores: {args.out}")


if __name__ == '__main__':
    main()
