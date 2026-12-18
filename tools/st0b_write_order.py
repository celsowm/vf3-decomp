#!/usr/bin/env python3
"""Compare Flycast checkpoints before and after the ST0B platform update."""

import argparse
from collections import defaultdict
import json
from pathlib import Path
import struct

from flycast_ram import ADDRESS_MASK
from physics_audit import RAM_WRITE
from stage_objects import training_platform_frames


BEFORE_PLATFORM_UPDATE = 0x0c087e4e


def actor_y_stores(log, address, samples):
    targets = [struct.unpack('<I', struct.pack('<f', sample))[0] for sample in samples]
    events = defaultdict(list)
    with log.open(encoding='utf-8', errors='replace') as stream:
        for line_number, line in enumerate(stream, 1):
            match = RAM_WRITE.match(line)
            if match and match[5] == '4' and int(match[4], 16) == address:
                pc = hex((int(match[2], 16) & ADDRESS_MASK) - 2)
                events[pc].append(dict(ta=int(match[1]), line=line_number, value=int(match[6], 16)))
    matches = []
    for pc, writes in events.items():
        window = [write['value'] for write in writes]
        for i, value in enumerate(window):
            if value == targets[0] and window[i:i + len(targets)] == targets:
                matches.append(dict(pc=pc, writes=writes[i:i + len(targets)]))
    return dict(status='matched' if matches else 'unresolved', consecutive_matches=matches)


def compare(before_dir, after_dir, count, after_skip):
    before = list(training_platform_frames(before_dir, count, checkpoint=BEFORE_PLATFORM_UPDATE))
    after = list(training_platform_frames(after_dir, count, skip=after_skip))
    frames = []
    for left, right in zip(before, after, strict=True):
        if (left['hit'], left['game_frame'], left['actor_y_addresses']) != (
                right['hit'], right['game_frame'], right['actor_y_addresses']):
            raise ValueError(f"checkpoints do not line up at hit {left['hit']}")
        if left['phase'] + right['phase_step'] != right['phase']:
            raise ValueError(f"unexpected phase update at hit {left['hit']}")
        second_matrix_changes = []
        if frames:
            for prior, current in zip(after[len(frames) - 1]['platforms'], left['platforms'], strict=True):
                if any(prior[key] != current[key] for key in ('model', 'matrix', 'origin', 'size_xz')):
                    raise ValueError(f"first platform matrix before hit {left['hit']} differs from the previous return")
                for index, (a, b) in enumerate(zip(prior['second_matrix'], current['second_matrix'], strict=True)):
                    if a != b:
                        second_matrix_changes.append(dict(model=current['model'], coefficient=index,
                                                          previous_return=a, before_update=b))
        changed_models = [a['model'] for a, b in zip(left['platforms'], right['platforms'], strict=True)
                          if (a['matrix'], a['second_matrix']) != (b['matrix'], b['second_matrix'])]
        frames.append(dict(game_frame=left['game_frame'], hit=left['hit'],
                           phases=[left['phase'], right['phase']], changed_models=changed_models,
                           second_matrix_changes_before_update=second_matrix_changes,
                           actor_y_before=[a['position'][1] for a in left['actors']],
                           actor_y_after=[a['position'][1] for a in right['actors']]))

    writes = actor_y_stores(before_dir / 'run.log', before[0]['actor_y_addresses'][0],
                            [frame['actor_y_before'][0] for frame in frames])
    return dict(before=str(before_dir), after=str(after_dir), matched_frames=count,
                actor_y_unchanged_in_callback=sum(f['actor_y_before'] == f['actor_y_after'] for f in frames),
                frames_with_early_second_matrix_changes=sum(bool(f['second_matrix_changes_before_update'])
                                                            for f in frames),
                frames_with_platform_update=sum(bool(f['changed_models']) for f in frames),
                player_y_journal=writes, frames=frames)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path)
    parser.add_argument('after', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--samples', type=int, required=True)
    parser.add_argument('--after-skip', type=int, default=0)
    args = parser.parse_args()
    if args.samples <= 0 or args.after_skip < 0:
        parser.error('--samples must be positive and --after-skip nonnegative')
    try:
        report = compare(args.before, args.after, args.samples, args.after_skip)
        args.out.write_text(json.dumps(report, indent=2, allow_nan=False) + '\n', encoding='utf-8')
    except (OSError, ValueError, struct.error) as error:
        parser.error(str(error))
    print(f"{report['matched_frames']} matched callbacks: {args.out}")


if __name__ == '__main__':
    main()
