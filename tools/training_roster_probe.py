#!/usr/bin/env python3
"""Capture one declared punch probe per fighter in the original Training mode."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import subprocess
import sys

from normal_fight_probe import CAPTURE, ROSTER, SELECTION
from physics_audit import ROOT, load_arcade, training_case, training_entry


def schedule(index):
    source = Path(__file__).with_name('vf3_training_probe_polls.txt')
    menu = []
    for line in source.read_text(encoding='ascii').splitlines():
        start, end, mask = (int(value, base) for value, base in zip(line.split(), (10, 10, 16), strict=True))
        if start >= 900:
            break
        menu.append((start, end, mask))
    browse = []
    for line in SELECTION.read_text(encoding='ascii').splitlines():
        start, end, mask = (int(value, base) for value, base in zip(line.split(), (10, 10, 16), strict=True))
        if start >= 920:
            browse.append((start + 10, end + 10, mask))
    route = browse[:index]
    confirm = max(1000, route[-1][0] + 68) if route else 1000
    press = confirm + 1600
    controls = [(confirm + delay, confirm + delay + 5, 4) for delay in (0, 200, 400)]
    return menu + route + controls + [(press, press + 5, 0x400)], press


def probe(args, index, fighter, identity, expected):
    out = args.out / fighter
    route, press = schedule(index)
    trace = out / 'arcade_polls.csv'
    if not args.reuse and trace.is_file():
        raise ValueError(f'{out}: capture exists, use --reuse to audit it')
    if not args.reuse:
        pad = out.with_suffix('.pad')
        pad.write_text(''.join(f'{start} {end} {mask:x}\n' for start, end, mask in route),
                       encoding='ascii')
        command = [sys.executable, str(CAPTURE), '--emulator', str(args.emulator),
                   '--hle-bios', '--arcade-trace', '--arcade-pad', str(pad),
                   '--reference-title', '--reference-ta-word', '0xdeadbeef',
                   '--reference-frame', '1000', '--timeout', str(args.timeout), '--out', str(out)]
        child = subprocess.run(command, capture_output=True, text=True)
        if child.returncode:
            raise ValueError(child.stderr.strip() or child.stdout.strip() or f'capture exited {child.returncode}')
    rows = load_arcade(trace)
    entry = training_entry(rows)
    player, opponent = (rows[press - 1, actor] for actor in (0, 1))
    if opponent['identity'] < 0:
        raise ValueError('the opponent slot is inactive')
    setup = dict(player=identity, opponent=opponent['identity'], stage=player['stage'])
    case = dict(id='punch', inputs=[[press, press + 5, 0x400]], end=press + 50, player_motions=[expected])
    result = training_case(rows, setup, case)
    suite = out.with_suffix('.json')
    suite.write_text(json.dumps(dict(**setup, cases=[case]), indent=2) + '\n', encoding='utf-8')
    return dict(trace=str(trace), suite=str(suite), training_stage_select_poll=entry, matchup=setup, **result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('out', type=Path)
    parser.add_argument('--expect', required=True, type=Path, help='existing Normal roster punch report')
    parser.add_argument('--emulator', type=Path, default=ROOT / 'tools/emu/flycast-ref-build/flycast.exe')
    parser.add_argument('--jobs', type=int, default=1)
    parser.add_argument('--timeout', type=int, default=65)
    parser.add_argument('--fighter', action='append', choices=dict(ROSTER))
    parser.add_argument('--reuse', action='store_true')
    args = parser.parse_args()
    if args.jobs <= 0 or args.timeout <= 0:
        parser.error('--jobs and --timeout must be positive')
    recorded = json.loads(args.expect.read_text(encoding='utf-8'))
    expected = {row['fighter']: row['match']['move_probe']['response']['motion'] for row in recorded['fighters']}
    args.out.mkdir(parents=True, exist_ok=True)

    def capture(item):
        index, (fighter, identity) = item
        try:
            result = probe(args, index, fighter, identity, expected[fighter])
        except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
            result = dict(passed=False, issue=str(error))
        print(f'{fighter}: {result.get("passed")} {result.get("issue", "")}', flush=True)
        return dict(fighter=fighter, **result)

    selected = [item for item in enumerate(ROSTER) if not args.fighter or item[1][0] in args.fighter]
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        results = list(pool.map(capture, selected))
    manifest = {row['fighter']: [dict(trace=row['trace'], suite=row['suite'])]
                for row in results if row['passed']}
    for name, content in (('report.json', results), ('manifest.json', manifest)):
        (args.out / name).write_text(json.dumps(content, indent=2) + '\n', encoding='utf-8')
    print(f'{len(manifest)}/{len(results)} Training punches match the declared motion')
    return len(manifest) != len(results)


if __name__ == '__main__':
    raise SystemExit(main())
