#!/usr/bin/env python3
"""Verify the SDL fight and ST0B terrain pause and resume together."""

import argparse
import os
from pathlib import Path
import subprocess

from physics_audit import load_trace


def verify(trace, reactive):
    rows = load_trace(trace)
    if set(rows) != {(tick, actor) for tick in range(56) for actor in range(2)}:
        raise ValueError(f'{trace}: expected both fighters for ticks 0 through 55')
    contact = [tick for (tick, actor), row in rows.items() if actor == 0 and int(row['blocked'])]
    paused = [tick for (tick, actor), row in rows.items() if actor == 0 and int(row['hitstop'])]
    if len(contact) != 1 or paused != list(range(contact[0] + 1, contact[0] + 4)):
        raise ValueError(f'{trace}: expected one block followed by three paused ticks')
    impact = contact[0]
    resume = paused[-1] + 1
    frozen_fields = ('platform_sample', 'timer_frames', 'motion', 'motion_frame', 'pose_y',
                     'x', 'y', 'z', 'effective_x', 'effective_y', 'effective_z')
    for actor in range(2):
        anchor = rows[impact, actor]
        for tick in paused:
            for field in frozen_fields:
                if rows[tick, actor][field] != anchor[field]:
                    raise ValueError(f'{trace}: actor {actor} {field} changed during hitstop at tick {tick}')
        resumed = rows[resume, actor]
        if int(resumed['timer_frames']) != int(anchor['timer_frames']) - 1:
            raise ValueError(f'{trace}: timer failed to resume after hitstop')
        if not reactive and int(resumed['platform_sample']) != int(anchor['platform_sample']) + 1:
            raise ValueError(f'{trace}: platform replay failed to resume after hitstop')
    if reactive and all(rows[resume, actor]['effective_y'] == rows[impact, actor]['effective_y']
                        for actor in range(2)):
        raise ValueError(f'{trace}: reactive platforms did not move after hitstop')
    print(f'{trace}: impact {impact}, paused {paused[0]}–{paused[-1]}, resumed {resume}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('out', type=Path)
    parser.add_argument('--exe', type=Path, default=Path('build/vf3port.exe'))
    parser.add_argument('--assets', type=Path, default=Path('build/vf3_assets.vfa'))
    parser.add_argument('--platforms', type=Path)
    args = parser.parse_args()
    try:
        platforms = args.platforms or args.assets.with_name(args.assets.name + '.st0b-platforms')
        if not platforms.is_file():
            raise ValueError(f'platform replay missing: {platforms}')
        args.out.mkdir(parents=True, exist_ok=True)
        script = args.out / 'block.txt'
        script.write_text('2,2\n' * 24 + '10,40\n' + '0,40\n' * 30, encoding='ascii')
        env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
        for name in ('playback', 'reactive'):
            trace = args.out / f'{name}.csv'
            command = [str(args.exe.resolve()), str(args.assets.resolve()), '--stage', 'ST0B', '--frames', '55',
                       '--physics-input', str(script.resolve()), '--physics-trace', str(trace.resolve()),
                       '--preview-hitstop-block', '3', '--platform-replay', str(platforms.resolve())]
            reactive = name == 'reactive'
            if reactive:
                command.append('--platform-response-preview')
            run = subprocess.run(command, env=env, capture_output=True, text=True, timeout=45)
            if run.returncode:
                raise ValueError(f'{name}: SDL exited {run.returncode}: {run.stderr.strip()}')
            verify(trace, reactive)
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
