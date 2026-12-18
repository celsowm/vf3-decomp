#!/usr/bin/env python3
"""Run the playable SDL loop with the ST0B walk pulse and a neutral control."""

import argparse
import json
import math
import os
from pathlib import Path
import subprocess

from physics_audit import load_arcade, load_trace, translate_input
from stage_objects import export_platform_replay, training_platform_frames


def pulse_window(pulse, neutral, first_frame, last_frame):
    def polls(directory):
        return [row for (_, actor), row in load_arcade(directory / 'arcade_polls.csv').items()
                if actor == 0 and (row['scene'], row['substate'], row['stage']) == (7, 9, 11)
                and first_frame <= row['game_frame'] <= last_frame]

    if any(row['dc_pressed'] for row in polls(neutral)):
        raise ValueError('neutral capture contains input')
    selected = polls(pulse)
    held = [row for row in selected if row['dc_pressed']]
    if not held or selected[0] == held[0] or selected[-1] == held[-1]:
        raise ValueError('the walk pulse needs neutral boundaries')
    start, mask = held[0]['poll'], held[0]['dc_pressed']
    end = held[-1]['poll'] + 1
    if [(row['poll'], row['dc_pressed']) for row in held] != [(p, mask) for p in range(start, end)]:
        raise ValueError('expected a single uninterrupted directional pulse')
    release = next(row for row in selected if row['poll'] == end)
    # This capture observes both edges before the next frame with a changed clip.
    return held[0]['game_frame'] + 1, release['game_frame'] + 1, mask


def response(active, neutral, start, release):
    def delta(row, idle):
        return [row[axis] - idle[axis] for axis in ('x', 'z')]

    differences = [delta(row, idle) for row, idle in zip(active, neutral, strict=True)]
    if any(value != [0.0, 0.0] for value in differences[:start]):
        raise ValueError('pulse and neutral roots differ before the input')
    moved = next((tick for tick, value in enumerate(differences) if math.hypot(*value) > 1e-6), None)
    clip = next((tick for tick, (row, idle) in enumerate(zip(active, neutral, strict=True))
                 if row['motion'] != idle['motion']), None)
    return dict(first_root_response_tick=moved, first_clip_response_tick=clip,
                clip_at_first_response=None if clip is None else active[clip]['motion'],
                root_delta_xz_at_release=differences[release], final_root_delta_xz=differences[-1],
                max_horizontal_delta=max(math.hypot(*value) for value in differences),
                root_delta_xz_by_tick=differences)


def audit(args):
    captures = (args.pulse, args.neutral)
    pulse, neutral = [list(training_platform_frames(path, args.samples)) for path in captures]
    first = pulse[0]['game_frame']
    expected_frames = list(range(first, first + args.samples))
    for frames in (pulse, neutral):
        if [row['game_frame'] for row in frames] != expected_frames:
            raise ValueError('expected consecutive, aligned Training frames')
    press_frame, release_frame, mask = pulse_window(*captures, first, expected_frames[-1])
    start, release = press_frame - first, release_frame - first
    if not 0 < start < release < args.samples:
        raise ValueError('directional pulse falls outside the replay window')
    for frame, idle in zip(pulse, neutral, strict=True):
        if (frame['phase'] != idle['phase'] or
                [a['identity'] for a in frame['actors']] != [a['identity'] for a in idle['actors']]):
            raise ValueError('Training platform phases or actors differ')
        if frame['game_frame'] < press_frame and frame['actors'] != idle['actors']:
            raise ValueError('Training actor states differ before the pulse')

    args.out.mkdir(parents=True, exist_ok=True)
    platform_path = args.out / 'neutral-platforms.bin'
    export_platform_replay(args.neutral, platform_path, args.samples)
    native_mask = translate_input(mask, {0x40: 1}, 'ST0B walking replay')
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    native = []
    for case in ('pulse', 'neutral'):
        masks = [native_mask if case == 'pulse' and start <= tick < release else 0
                 for tick in range(args.samples)]
        script = args.out / f'sdl-{case}.txt'
        trace = args.out / f'sdl-{case}.csv'
        script.write_text(''.join(f'{value:x},0\n' for value in masks[1:]), encoding='ascii')
        run = subprocess.run([str(args.exe.resolve()), str(args.assets.resolve()), '--stage', 'ST0B',
                              '--frames', str(args.samples - 1), '--physics-input', str(script.resolve()),
                              '--physics-trace', str(trace.resolve()), '--platform-replay',
                              str(platform_path.resolve())], env=env, capture_output=True, text=True,
                             timeout=max(45, args.samples))
        if run.returncode:
            raise ValueError(f'SDL {case} failed ({run.returncode}): {run.stderr.strip()}')
        rows = load_trace(trace)
        if set(rows) != {(tick, actor) for tick in range(args.samples) for actor in range(2)}:
            raise ValueError(f'{trace}: incomplete SDL trace')
        for (tick, actor), row in rows.items():
            if (row['stage'], int(row['platform_sample']), int(row['phase']), row['input']) != (
                    11, tick, 1, masks[tick]) or (int(row['actor_input']) != (0 if actor else masks[tick])):
                raise ValueError(f'{trace}: unexpected state or input at tick {tick}, actor {actor}')
        native.append(rows)

    def original(frames):
        return [dict(zip(('x', 'y', 'z'), frame['actors'][0]['position']), motion=frame['actors'][0]['motion'])
                for frame in frames]

    report = dict(status='DIAGNOSTIC', samples=args.samples, first_game_frame=first,
                  input=dict(first_tick=start, release_tick=release, held_ticks=release - start,
                             dreamcast_mask=hex(mask), sdl_mask=hex(native_mask)),
                  original=dict(capture=str(args.pulse), control=str(args.neutral), fighters=[
                      a['identity'] for a in pulse[0]['actors']],
                      **response(original(pulse), original(neutral), start, release)),
                  sdl=dict(executable=str(args.exe), fighters=[native[0][0, actor]['identity'] for actor in range(2)],
                           **response(*([rows[tick, 0] for tick in range(args.samples)] for rows in native),
                                      start, release)),
                  limitations=['different fighter lineups and initial states',
                               'SDL uses the neutral platform timeline in both runs and a scripted neutral opponent',
                               'Maple pulse edges are projected onto the next Dreamcast game frame'])
    path = args.out / 'report.json'
    path.write_text(json.dumps(report, indent=2, allow_nan=False) + '\n', encoding='utf-8')
    print(path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('pulse', type=Path)
    parser.add_argument('neutral', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--exe', type=Path, default=Path('build/vf3port.exe'))
    parser.add_argument('--assets', type=Path, default=Path('build/vf3_assets.vfa'))
    parser.add_argument('--samples', type=int, default=121)
    args = parser.parse_args()
    try:
        audit(args)
    except (OSError, ValueError, IndexError, StopIteration, subprocess.TimeoutExpired) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
