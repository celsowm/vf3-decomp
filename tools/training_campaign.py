#!/usr/bin/env python3
"""Audit declared Training cases and retain separate SDL diagnostic replays."""

import argparse
import csv
from itertools import groupby
import json
from math import hypot
from pathlib import Path
import re
import subprocess

from normal_fight_probe import MASKS, ROSTER, ROUTES, live_match, matched_samples
from physics_audit import (
    ROOT, load_arcade, load_training_suite, run_sdl_replay,
    training_case, training_entry, translate_input,
)


# Dreamcast pad to the SDL port's keyboard directions and action bits.
PAD_MAP = {0x10: 4, 0x20: 8, 0x40: 1, 0x80: 2, 0x400: 16, 0x200: 32, 4: 64}
FIELDS = ('motion', 'motion_frame', 'health', 'ring_out')
ERRORS = (OSError, ValueError, KeyError, subprocess.SubprocessError)


def separation(rows, poll):
    player, target = (rows[poll, actor] for actor in (0, 1))
    return hypot(player['x'] - target['x'], player['z'] - target['z'])


def replay(args, rows, case, stem):
    start, end = case['inputs'][0][0], case['end']
    polls = range(start - 10, end)
    # Select the last sample of each complete observed counter group. The
    # preceding group's last mask is a diagnostic input, not proof of latching.
    groups = [list(group) for _, group in groupby(polls, lambda poll: rows[poll, 0]['game_frame'])]
    complete = groups[1:-1]
    if len(complete) < 2:
        raise ValueError('need two complete game-frame groups')
    origin = complete[0][-1]
    opening = [rows[origin, actor] for actor in (0, 1)]
    if origin >= start or any(
        tuple(rows[poll, actor][field] for field in ('scene', 'substate', 'stage', 'identity'))
        != tuple(opening[actor][field] for field in ('scene', 'substate', 'stage', 'identity'))
        for poll in polls for actor in (0, 1)
    ) or any(rows[poll, 0]['dc_pressed'] for poll in range(start - 10, start)):
        raise ValueError('need an uninterrupted matchup and ten neutral polls before the input')
    if any(rows[poll, actor]['game_frame'] != ((opening[0]['game_frame'] + tick) & 0xffffffff)
           for tick, group in enumerate(complete) for poll in group for actor in (0, 1)):
        raise ValueError('captured game-frame counters are discontinuous')
    mixed = [group[0] for group in complete[:-1]
             if len({rows[poll, 0]['dc_pressed'] for poll in group}) > 1]
    masks = [translate_input(rows[group[-1], 0]['dc_pressed'], PAD_MAP, f'poll {group[-1]}')
             for group in complete[:-1]]
    script = stem.with_suffix('.pad')
    trace = stem.with_suffix('.csv')
    script.write_text(''.join(f'{mask:x},0\n' for mask in masks), encoding='ascii')
    captured_stage = opening[0]['stage']
    config = argparse.Namespace(**vars(args), stage=f"ST{captured_stage:02X}")
    native = run_sdl_replay(config, script, trace, len(masks))
    if any(row['stage'] != captured_stage for row in native.values()):
        raise ValueError('SDL ran the diagnostic on an unexpected stage')
    if any(int(native[tick, actor]['actor_input']) != wanted
           for tick, mask in enumerate(masks, 1) for actor, wanted in enumerate((mask, 0))):
        raise ValueError('SDL did not deliver the diagnostic input script')
    differences = {}
    earliest = None
    first_after_input = None
    first_active_tick = next((tick for tick, mask in enumerate(masks, 1) if mask), None)
    for tick, group in enumerate(complete):
        poll = group[-1]
        for actor in (0, 1):
            original, actual = rows[poll, actor], native[tick, actor]
            for field in FIELDS:
                expected, measured = original[field], int(actual[field])
                if expected != measured:
                    difference = dict(tick=tick, poll=poll, actor=actor, oracle=expected, sdl=measured)
                    if first_after_input is None and first_active_tick is not None and tick >= first_active_tick:
                        first_after_input = dict(field=field, **difference)
                    if field in differences:
                        continue
                    differences[field] = difference
                    if earliest is None:
                        earliest = dict(field=field, **difference)
    blockers = {'training_setup': 'SDL replay starts from its standard fight reset'}
    for actor in (0, 1):
        actual, expected = native[0, actor], opening[actor]
        for field in ('stage', 'identity', 'health', 'x', 'y', 'z'):
            if actual[field] != expected[field]:
                blockers[f'actor_{actor}_{field}'] = dict(oracle=expected[field], sdl=actual[field])
    if mixed:
        blockers['input_latch'] = f'mixed Dreamcast masks in {len(mixed)} sampled game frames'
    if first_active_tick is None:
        blockers['input_projection'] = 'the diagnostic projection contains no nonzero mask'
    # Even uniform Maple groups do not establish which packet the game consumed.
    return dict(status='incomparable', stage=config.stage, ticks=len(masks), input_script=str(script), trace=str(trace),
                sampling='last poll per frame, replayed with preceding frame last mask',
                mixed_group_first_polls=mixed, setup_blockers=blockers, first_difference=earliest,
                first_difference_after_projected_input=first_after_input,
                first_difference_by_field=differences)


def run_suite(args, trace, suite_path, fighter, identity):
    suite = load_training_suite(suite_path)
    if suite['player'] != identity:
        raise ValueError(f'{suite_path}: player does not match {fighter}')
    rows = load_arcade(trace)
    entry = training_entry(rows)
    results = []
    for index, case in enumerate(suite['cases'], 1):
        try:
            result = training_case(rows, suite, case)
            start = case['inputs'][0][0]
            result.update(input_start_poll=start, opening_horizontal_separation=separation(rows, start - 1),
                          input_horizontal_separation=[
                              dict(poll=poll, separation=separation(rows, poll - 1), mask=mask)
                              for poll, _, mask in case['inputs']
                          ])
            if result['passed'] and not args.oracle_only:
                stem = args.out / f'{fighter}-{suite_path.stem}-{index}'
                try:
                    result['sdl'] = replay(args, rows, case, stem)
                except ERRORS as error:
                    result['sdl'] = dict(status='error', issue=str(error))
        except ERRORS as error:
            result = dict(id=case['id'], passed=False, issue=str(error))
        results.append(result)
    return dict(trace=str(trace), suite=str(suite_path), entry_poll=entry, cases=results)


def parser_evidence(ledger):
    names = {'0x8c0782e4', '0x8c0782ea'}
    with ledger.open(newline='', encoding='utf-8-sig') as source:
        rows = [row for row in csv.DictReader(source) if row['entry'] in names]
    branches = ROOT / 'extract/analysis/braf_tables.csv'
    adapter = ROOT / 'src/fight/g782ea.c'
    branch_evidence = dict(source=str(branches), adapter=str(adapter), site='0x8c078396')
    if branches.is_file():
        with branches.open(newline='', encoding='utf-8-sig') as source:
            candidate = next((row for row in csv.DictReader(source)
                              if row['site'].lower() == branch_evidence['site']), None)
        if candidate:
            targets = {int(address, 16) for address in candidate['targets'].split(';')}
            labels = {int(address, 16) for address in re.findall(
                r'case 0x[0-9a-f]+:\s+goto L_([0-9a-f]+);', adapter.read_text(encoding='utf-8'))}
            branch_evidence.update(scanner_kind=candidate['kind'], scanner_candidate_targets=len(targets),
                                   explicit_targets_in_replayed_adapter=len(targets & labels))
    return dict(source=str(ledger), path_inventory='unresolved',
                entry_evidence=rows, static_branch_evidence=branch_evidence)


def holdout(args, fighter, identity):
    capture, neutral = args.holdout / fighter, args.neutral / fighter
    first = live_match(neutral, identity)['first_poll']
    press = ROUTES[fighter][1] or first + 24
    for path in (capture, neutral):
        live_match(path, identity)
    # Use the retained roster report only for the expected observation. The
    # evidence of a response comes from the two underlying raw CSV traces.
    expected = args.holdout_expected[fighter]
    rows, baseline = matched_samples(capture, neutral, identity, press)
    if int(rows[press, 0]['dc_pressed']) != MASKS['punch'] or int(baseline[press, 0]['dc_pressed']):
        raise ValueError('unexpected delivered punch or neutral mask')
    changed = next((row for key, row in sorted(rows.items()) if key[0] >= press and key[1] == 0
                    and key in baseline and row['motion'] != baseline[key]['motion']), None)
    motion = int(changed['motion']) if changed else None
    return dict(passed=motion == expected, input_poll=press, motion=motion, expected_motion=expected,
                capture=str(capture), neutral=str(neutral))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('manifest', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--include', action='append', type=Path, default=[], help='additional Training manifest')
    parser.add_argument('--exe', type=Path, default=ROOT / 'build/vf3port.exe')
    parser.add_argument('--assets', type=Path, default=ROOT / 'build/vf3_assets.vfa')
    parser.add_argument('--holdout', type=Path, help='existing Normal Mode punch capture directory')
    parser.add_argument('--neutral', type=Path, help='existing matched Normal Mode neutral capture directory')
    parser.add_argument('--oracle-only', action='store_true')
    args = parser.parse_args()
    if bool(args.holdout) != bool(args.neutral):
        parser.error('--holdout and --neutral must be supplied together')
    manifest = {}
    for path in (args.manifest, *args.include):
        for fighter, suites in json.loads(path.read_text(encoding='utf-8')).items():
            manifest.setdefault(fighter, []).extend(suites)
    unknown = set(manifest) - dict(ROSTER).keys()
    if unknown or not manifest:
        parser.error(f'expected known roster identities in a nonempty manifest, unknown: {sorted(unknown)}')
    if args.holdout:
        retained = json.loads((args.holdout / 'report.json').read_text(encoding='utf-8'))
        args.holdout_expected = {row['fighter']: row['match']['move_probe']['response']['motion']
                                 for row in retained['fighters'] if row.get('match', {}).get('move_probe', {}).get('response')}
    args.out.mkdir(parents=True, exist_ok=True)
    fighters = []
    failures = 0
    for fighter, identity in ROSTER:
        row = dict(fighter=fighter, identity=identity, training=[], oracle_witnesses=0, sdl_diagnostics=0)
        for case in manifest.get(fighter, []):
            try:
                suite = run_suite(args, Path(case['trace']), Path(case['suite']), fighter, identity)
                row['training'].append(suite)
                row['oracle_witnesses'] += sum(result['passed'] for result in suite['cases'])
                row['sdl_diagnostics'] += sum(result.get('sdl', {}).get('status') == 'incomparable'
                                              for result in suite['cases'])
                failures += sum(not result['passed'] or result.get('sdl', {}).get('status') == 'error'
                                for result in suite['cases'])
            except ERRORS as error:
                row['training'].append(dict(issue=str(error), **case))
                failures += 1
        if args.holdout:
            try:
                row['normal_holdout'] = holdout(args, fighter, identity)
                failures += not row['normal_holdout']['passed']
            except ERRORS as error:
                row['normal_holdout'] = dict(passed=False, issue=str(error))
                failures += 1
        fighters.append(row)
    report = dict(fighters=fighters, decomp=parser_evidence(ROOT / 'docs/decomp_status.csv'),
                  training_fighters=sum(bool(row['oracle_witnesses']) for row in fighters),
                  oracle_witnesses=sum(row['oracle_witnesses'] for row in fighters),
                  sdl_diagnostics=sum(row['sdl_diagnostics'] for row in fighters),
                  normal_holdouts=sum(row.get('normal_holdout', {}).get('passed', False) for row in fighters),
                  parity_verified=0, failures=failures)
    path = args.out / 'report.json'
    path.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(f"{report['oracle_witnesses']} Training witnesses, {report['sdl_diagnostics']} SDL diagnostics, "
          f"{report['normal_holdouts']} Normal controls, {failures} failures: {path}")
    return bool(failures)


if __name__ == '__main__':
    raise SystemExit(main())
