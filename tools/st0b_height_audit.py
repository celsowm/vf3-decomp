#!/usr/bin/env python3
"""Summarize SDL ground height against captured ST0B actor roots."""

import argparse
import csv
import json
import math
from pathlib import Path
from statistics import fmean, median


def load_trace(path):
    with path.open(newline='', encoding='utf-8-sig') as source:
        rows = {}
        for row in csv.DictReader(source):
            key = int(row['game_frame']), int(row['actor'])
            values = tuple(float(row[name]) for name in ('x', 'z', 'flycast_actor_y', 'sdl_ground_y'))
            if key in rows or key[1] not in (0, 1) or not all(map(math.isfinite, values)):
                raise ValueError(f'{path}: invalid or repeated sample {key}')
            rows[key] = values
    if not rows:
        raise ValueError(f'{path}: empty trace')
    return rows


def summarize(errors):
    return dict(rms=math.sqrt(fmean(e * e for e in errors)), median=median(errors),
                maximum_absolute=max(map(abs, errors)), exact=sum(e == 0.0 for e in errors))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='directory with the native view audit CSVs')
    parser.add_argument('out', type=Path)
    args = parser.parse_args()
    offsets = (-1, 0, 1)
    cases = ('neutral', 'crouch', 'walk')
    try:
        tables = {case: {offset: load_trace(args.directory / f'st0b-{case}-actor-heights-{offset}.csv')
                         for offset in offsets} for case in cases}
        keys = sorted(set.intersection(*(set(table) for case in tables.values() for table in case.values())))
        if not keys:
            raise ValueError('no actor samples shared by all traces')
        errors = {}
        for case, variants in tables.items():
            errors[case] = {}
            for offset, table in variants.items():
                if any(table[key][:3] != variants[0][key][:3] for key in keys):
                    raise ValueError(f'{case}: actor roots changed between platform offsets')
                errors[case][offset] = [table[key][3] - table[key][2] for key in keys]
        summaries = {case: {offset: summarize(errors[case][offset]) for offset in offsets} for case in cases}
        selected = min(offsets, key=lambda offset: summaries['neutral'][offset]['rms'])
        paired = {case: {offset: summarize([pulse - neutral for pulse, neutral in zip(
                      errors[case][offset], errors['neutral'][offset], strict=True)]) for offset in offsets}
                  for case in cases if case != 'neutral'}
        report = dict(first_frame=keys[0][0], last_frame=keys[-1][0], actor_samples_per_case=len(keys),
                      selected_offset_from_neutral=selected, ground_minus_actor_y=summaries,
                      pulse_response_error=paired)
        args.out.write_text(json.dumps(report, indent=2, allow_nan=False) + '\n', encoding='utf-8')
    except (OSError, ValueError, KeyError) as error:
        parser.error(str(error))
    print(f'{len(keys)} shared actor samples per case; neutral selects offset {selected:+d}: {args.out}')


if __name__ == '__main__':
    main()
