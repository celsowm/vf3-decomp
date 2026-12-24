#!/usr/bin/env python3
"""Compare the SDL fight tick trace with consecutive original-game checkpoints."""

import argparse
from bisect import bisect_right
import csv
import json
import math
import os
from pathlib import Path
import re
import struct
import subprocess

from flycast_ram import DEFAULT_IMAGE_ADDRESS, load_state, locate_ram, read_ram
from native_motion_timeline_probe import parse_schedule
from normal_fight_probe import MASKS, ROUTES, matched_samples
from state_ram import RAM_BASE, entry_ram, entry_registers
from title_travel import CAMERA_TIME, NEXT_PAIR, PAIR_SIZE, TITLE_PAIR_COUNT, TITLE_PAIRS_START


ROOT = Path(__file__).resolve().parents[1]
SCENE = 0x0C29B864
ACTOR_SLOTS = (0x0C29BB94, 0x0C29BB98)
WORLD_AXES = ('x', 'y', 'z')
UNMAPPED = ('contact type', 'block outcome', 'hitstop', 'airborne/support state',
            'collision normals and penetration', 'juggle and landing events')
EVENTS = ('health_loss', 'ring_out')
RAM_WRITE = re.compile(r'^\[vf3write\] TA (\d+) PC ([0-9a-f]+) PR ([0-9a-f]+) '
                       r'([0-9a-f]+)/(2|4) = ([0-9a-f]+)', re.IGNORECASE)


def integer(text):
    return int(text, 0)


def float32(value):
    if not math.isfinite(value):
        raise ValueError('non-finite physics coordinate')
    return struct.unpack('<f', struct.pack('<f', value))[0]


def parse_key_map(pairs):
    key_map = {}
    for pair in pairs:
        retail, native = (integer(value) for value in pair.split(':'))
        if (not 0 < retail <= 0xffff or retail & (retail - 1) or
                not 0 < native <= 0x3ff or retail in key_map):
            raise ValueError('--key expects a unique Dreamcast bit and a native mask')
        key_map[retail] = native
    return key_map


def translate_input(remaining, key_map, location):
    result = 0
    for retail, native in key_map.items():
        if remaining & retail:
            result |= native
            remaining &= ~retail
    if remaining:
        raise ValueError(f'{location}: unmapped Dreamcast input bits {remaining:#x}')
    return result


def retail_rows(args):
    timeline = json.loads(args.timeline.read_text(encoding='utf-8'))
    image = args.image.read_bytes()
    schedule = (ROOT / timeline['schedule']).read_text(encoding='utf-8')
    lines = []
    for line in schedule.splitlines():
        parts = line.split('#', 1)[0].split()
        if len(parts) >= 2 and parts[1].upper() == 'SAVEF':
            continue
        lines.append(line)
    events, end = parse_schedule('\n'.join(lines))
    inputs = dict((tick, mask) for tick, cmd, mask in events if cmd == 'KEYF')
    starts = sorted(inputs)
    key_map = parse_key_map(args.key)
    if any(inputs.values()) and args.input_lag is None:
        raise ValueError('non-neutral schedules require an explicit --input-lag')

    def input_for(tick):
        index = bisect_right(starts, tick - (args.input_lag or 0)) - 1
        remaining = inputs[starts[index]] if tick and index >= 0 else 0
        return translate_input(remaining, key_map, f'tick {tick}')

    samples = {0: timeline['state']}
    for item in timeline['rows']:
        tick, state = item['frame'], item['state']
        if not 0 < tick < end or (tick in samples and samples[tick] != state):
            raise ValueError(f'conflicting checkpoint for tick {tick}')
        samples[tick] = state
    for tick, state in sorted(samples.items()):
        _, ram, _ = locate_ram(load_state(str(ROOT / state)), image, DEFAULT_IMAGE_ADDRESS, None)

        def read(address, fmt):
            return struct.unpack('<' + fmt, read_ram(ram, address, struct.calcsize('<' + fmt)))

        scene, _, _, substate = read(SCENE + 8, '4B')
        stage = read(SCENE + 0x1c, 'B')[0] & 15
        match = 'attract' if scene == 3 else 'unverified'
        if scene != 3 and args.control_evidence:
            match = 'versus_cpu'
        ring_out = int(bool(read(0x0C29BCCC, 'I')[0] & 0x400))
        for slot, pointer in enumerate(ACTOR_SLOTS):
            actor = read(pointer, 'I')[0] & 0x1fffffff
            if not 0x0c000000 <= actor < 0x0cfff000 or not read(actor, 'I')[0] & 0x01000000:
                raise ValueError(f'tick {tick}: original actor {slot} is inactive')
            x, y, z = (float32(value) for value in read(actor + 0x10, '3f'))
            identity, pose_kind = read(actor + 0x60, '2B')
            yield dict(tick=tick, actor=slot, stage=stage, input=input_for(tick), identity=identity,
                       pose_kind=pose_kind, x=x, y=y, z=z, health=read(actor + 0x46, 'H')[0],
                       motion=read(actor + 0x3c, 'H')[0], ring_out=ring_out, scene=scene, substate=substate,
                       match=match, control_evidence=args.control_evidence or '', checkpoint=state)


def load_arcade(path):
    rows = {}
    with path.open(newline='', encoding='utf-8-sig') as stream:
        for row in csv.DictReader(stream):
            for name in ('poll', 'cycles', 'scene', 'substate', 'stage', 'dc_pressed',
                         'actor', 'identity', 'motion', 'health', 'ring_out'):
                row[name] = int(row[name])
            for name in ('game_frame', 'motion_frame'):
                if name in row:
                    row[name] = int(row[name])
            for axis in WORLD_AXES:
                bits = int(row.pop(axis + '_bits'), 16)
                row[axis] = float32(struct.unpack('<f', struct.pack('<I', bits))[0])
            key = row['poll'], row['actor']
            if key in rows:
                raise ValueError(f'{path}: duplicate poll and actor {key}')
            rows[key] = row
    return rows


def arcade_frame_samples(rows, start, stride, ticks, actors):
    if start <= 0 or stride < 1 or ticks < 4:
        raise ValueError('use a positive start and poll stride and at least four samples')
    fields = ('identity', 'motion', 'motion_frame', 'health')
    samples = []
    for tick in range(ticks):
        poll = start + tick * stride
        frame = rows[start, actors[0]]['game_frame'] + tick
        pair = []
        for actor in actors:
            if rows[poll, actor]['game_frame'] != frame & 0xffffffff:
                raise ValueError(f'poll {poll}: gameplay samples must be one frame apart')
            sample = tuple(rows[poll, actor][name] for name in fields)
            for packet in range(poll, poll + stride):
                row = rows[packet, actor]
                # The frame counter can advance on a poll before either actor
                # updates. Check the sampled counter and the whole pose group.
                if ((row['scene'], row['substate']) != (7, 9) or
                    tuple(row[name] for name in fields) != sample or sample[0] != rows[start, actor]['identity']):
                    raise ValueError(f'poll {packet}: unstable Arcade motion sample')
            pair.append(sample)
        samples.append(pair)
    return samples


def reaction_timing(args):
    rows = load_arcade(args.trace)
    samples = arcade_frame_samples(rows, args.start, args.poll_stride, args.ticks,
                                   (args.attacker, 1 - args.attacker))

    hit = next((tick for tick in range(1, len(samples))
                if samples[tick][1][3] < samples[tick - 1][1][3]), None)
    if hit is None or hit + 2 >= len(samples):
        raise ValueError('expected life loss with at least two subsequent samples')
    before, impact, first, second = samples[hit - 1:hit + 3]
    if (impact[1][1:3] != (before[1][1], before[1][2] + 1) or first[1][1:3] != (args.reaction, 1) or
        second[1][1:3] != (args.reaction, 2) or first[1][3] != impact[1][3] or second[1][3] != impact[1][3]):
        raise ValueError('reaction did not start at frame 1 one game tick after life loss')
    attack_frames = [pair[0][2] for pair in (before, impact, first, second)]
    if (any(pair[0][1] != impact[0][1] for pair in (before, first, second)) or
        attack_frames != list(range(attack_frames[0], attack_frames[0] + 4))):
        raise ValueError('the attacking motion did not advance once per tick through the hit')
    return {'damage_poll': args.start + hit * args.poll_stride, 'damage': before[1][3] - impact[1][3],
            'reaction_poll': args.start + (hit + 1) * args.poll_stride, 'delay_ticks': 1,
            'reaction': args.reaction, 'attacker_frames': attack_frames,
            'defender_frames': [pair[1][2] for pair in (before, impact, first, second)]}


def throw_timing(args):
    rows = load_arcade(args.trace)
    first = rows[args.start, 0]
    _, neutral = matched_samples(args.trace.parent, args.neutral, first['identity'], args.start)
    if first['dc_pressed'] != MASKS['throw'] or int(neutral[args.start, 0]['dc_pressed']):
        raise ValueError('the starting poll must deliver P+G against a neutral control run')
    samples = arcade_frame_samples(rows, args.start, args.poll_stride, args.ticks, (0, 1))
    entry = next((tick for tick, (attacker, target) in enumerate(samples[1:], 1)
                  if attacker[2] == target[2] == 1 and target[1] != samples[tick - 1][1][1]
                  and attacker[1] != samples[tick - 1][0][1]), None)
    if entry is None:
        raise ValueError('no synchronized entry into paired motions')
    motions = tuple(actor[1] for actor in samples[entry])
    release = next((tick for tick, pair in enumerate(samples[entry + 1:], entry + 1)
                    if tuple(actor[1] for actor in pair) != motions), None)
    if release is None:
        raise ValueError('capture must include the end of the paired motions')
    health = samples[entry][1][3]
    damage = []
    for tick in range(entry, release):
        attacker, target = samples[tick]
        clip_frame = tick - entry + 1
        if attacker[2] != clip_frame or target[2] != clip_frame:
            raise ValueError('paired motions must advance one clip frame per gameplay frame')
        if target[3] > health:
            raise ValueError('target life increased during the paired motions')
        if target[3] < health:
            damage.append(dict(poll=args.start + tick * args.poll_stride, clip_frame=clip_frame,
                               damage=health - target[3], target_health=target[3]))
        health = target[3]
    if not damage:
        raise ValueError('no target life loss during the paired motions')
    return dict(input_poll=args.start, paired_start_poll=args.start + entry * args.poll_stride,
                attacker_motion=motions[0], target_motion=motions[1],
                paired_frames=release - entry, damage=damage,
                total_damage=sum(event['damage'] for event in damage),
                paired_end_poll=args.start + release * args.poll_stride,
                target_motion_after_pair=samples[release][1][1])


def training_entry(rows):
    previous = None
    for (poll, actor), row in sorted(rows.items()):
        if actor != 0:
            continue
        state = row['scene'], row['substate']
        if state == (7, 9):
            break
        if previous == (23, 3) and state == (6, 3):
            return poll
        previous = state
    raise ValueError('trace does not include the Training selection to stage transition')


def training_case(rows, setup, case):
    inputs = case['inputs']
    if not isinstance(inputs, list) or not inputs or any(
        not isinstance(item, list) or len(item) != 3 or any(type(value) is not int for value in item)
        for item in inputs
    ):
        raise ValueError('provide controller ranges as [first poll, end poll, mask]')
    start = inputs[0][0]
    end = case['end']
    if type(end) is not int:
        raise ValueError('end poll must be an integer')
    expected_input = {}
    previous_end = start
    for first, last, mask in inputs:
        if not 1 < start <= first < last <= end or first < previous_end or mask & ~0x06fe:
            raise ValueError('invalid or overlapping controller ranges')
        expected_input.update((poll, mask) for poll in range(first, last))
        previous_end = last
    expected = [case.get('player_motions', []), case.get('opponent_motions', [])]
    forbidden = [case.get('forbidden_player_motions', []), case.get('forbidden_opponent_motions', [])]
    if not any(expected + forbidden) or any(
        not isinstance(motions, list) or any(type(motion) is not int or not 0 <= motion <= 0xffff
                                            for motion in motions)
        for motions in expected + forbidden
    ):
        raise ValueError('provide expected or forbidden motion IDs')
    require_opponent_life = case.get('opponent_life_unchanged', False)
    exact_opponent = case.get('opponent_motions_exact', False)
    paired_entry = case.get('paired_entry', False)
    if any(type(value) is not bool for value in (require_opponent_life, exact_opponent, paired_entry)):
        raise ValueError('opponent_life_unchanged, opponent_motions_exact and paired_entry must be boolean')
    if paired_entry and not all(expected):
        raise ValueError('paired_entry requires expected motions for both actors')
    observed = [[], []]
    prior = [rows[start - 1, actor] for actor in (0, 1)]
    initial_life = prior[1]['health']
    opponent_life_changed = False
    for poll in range(start - 1, end):
        for actor, identity in enumerate((setup['player'], setup['opponent'])):
            row = rows[poll, actor]
            if (row['scene'], row['substate'], row['stage'], row['identity']) != (7, 9, setup['stage'], identity):
                raise ValueError(f'poll {poll}: left the expected Training matchup')
            if row['dc_pressed'] != expected_input.get(poll, 0):
                raise ValueError(f'poll {poll}: delivered controller mask differs from the case')
            if actor == 1:
                opponent_life_changed |= row['health'] != initial_life
            motion, frame = row['motion'], row['motion_frame']
            # An idle loop can wrap while the command is being processed.
            restarted = observed[actor] and frame == 1 and prior[actor]['motion_frame'] > 1
            if motion != prior[actor]['motion'] or restarted:
                observed[actor].append(dict(poll=poll, game_frame=row['game_frame'], motion=motion, frame=frame))
            prior[actor] = row
    matched = all([event['motion'] for event in events[:len(want)]] == want
                  for events, want in zip(observed, expected))
    forbidden_observed = [[event for event in events if event['motion'] in banned]
                          for events, banned in zip(observed, forbidden)]
    matched &= not any(forbidden_observed) and not (require_opponent_life and opponent_life_changed)
    if exact_opponent:
        matched &= [event['motion'] for event in observed[1]] == expected[1]
    paired_poll = None
    if paired_entry and matched:
        attacker = observed[0][len(expected[0]) - 1]
        target = observed[1][0]
        if attacker['poll'] == target['poll'] and attacker['frame'] == target['frame'] == 1:
            paired_poll = attacker['poll']
        matched = paired_poll is not None
    return dict(id=case['id'], passed=matched, expected_player=expected[0], expected_opponent=expected[1],
                player=observed[0], opponent=observed[1], forbidden_observed=forbidden_observed,
                opponent_life_changed=opponent_life_changed, paired_entry_poll=paired_poll)


def load_training_suite(path):
    suite = json.loads(path.read_text(encoding='utf-8'))
    if not isinstance(suite, dict) or any(type(suite.get(key)) is not int for key in ('player', 'opponent', 'stage')):
        raise ValueError('provide player, opponent and stage as numeric identities')
    cases = suite['cases']
    if not isinstance(cases, list) or not cases or any(
        not isinstance(case, dict) or not isinstance(case.get('id'), str) or not case['id'] for case in cases
    ):
        raise ValueError('provide one or more Training cases with nonempty string IDs')
    ids = {case['id'] for case in cases}
    if len(ids) != len(cases):
        raise ValueError('Training case IDs must be unique')
    return suite


def training_check(args):
    suite = load_training_suite(args.cases)
    rows = load_arcade(args.trace)
    entry = training_entry(rows)
    results = []
    for case in suite['cases']:
        try:
            results.append(training_case(rows, suite, case))
        except (KeyError, ValueError) as error:
            results.append(dict(id=case['id'], passed=False, issue=str(error)))
    passed = sum(case['passed'] for case in results)
    print(json.dumps(dict(trace=str(args.trace), training_stage_select_poll=entry,
                          player=suite['player'], opponent=suite['opponent'], stage=suite['stage'],
                          passed=passed, total=len(results), cases=results), indent=2))
    return 0 if passed == len(results) else 1


def arcade_rows(args):
    active = load_arcade(args.trace)
    neutral = load_arcade(args.neutral)
    key_map = parse_key_map(args.key)
    if args.start is None:
        args.start = min((poll for (poll, actor), row in active.items()
                          if actor == 0 and (row['scene'], row['substate']) == (7, 9)
                          and row['identity'] >= 0), default=0)
    stride = getattr(args, 'poll_stride', 1)
    if getattr(args, 'ticks', None) is not None:
        args.end = args.start + args.ticks * stride
    if args.start <= stride or args.end <= args.start:
        raise ValueError('use an increasing range of positive Maple poll indices')
    for rows in (active, neutral):
        if any(rows[p, 0]['dc_pressed'] for p in range(args.start - stride, args.start)):
            raise ValueError('the round window must start after a neutral Maple poll group')
    state_fields = ('scene', 'substate', 'stage', 'identity', 'motion', 'motion_frame', 'health',
                    'ring_out', *WORLD_AXES)
    samples = []
    controls = []
    starting_frame = active[args.start, 0].get('game_frame')
    clock_verified = starting_frame is not None
    first_input = first_response = None
    for tick, poll in enumerate(range(args.start, args.end + 1, stride)):
        packets = [active[p, 0]['dc_pressed'] for p in range(poll - stride, poll)]
        masks = [translate_input(pressed, key_map, f'poll {p}')
                 for p, pressed in enumerate(packets, poll - stride)]
        # The state sample precedes the packet for this poll. The last preceding
        # packet drives the diagnostic SDL replay. Mixed groups need latch evidence.
        mixed = int(len(set(packets)) > 1)
        packet_text = ' '.join(f'{pressed:04x}' for pressed in packets)
        for actor in range(2):
            actual, control = active[poll, actor], neutral[poll, actor]
            if clock_verified:
                expected = (starting_frame + tick) & 0xffffffff
                clock_verified = actual.get('game_frame') == control.get('game_frame') == expected
            for row in (actual, control):
                if row['scene'] != 7 or row['substate'] != 9 or row['identity'] < 0:
                    raise ValueError(f'poll {poll}: expected a live scene 7/9 Arcade round')
            for step in range(stride):
                for observation, group in ((actual, active), (control, neutral)):
                    sample = group[poll + step, actor]
                    if any(sample.get(field) != observation.get(field) for field in state_fields):
                        raise ValueError(f'poll {poll}, actor {actor}: state changes within the poll group')
                if neutral[poll + step, actor]['dc_pressed']:
                    raise ValueError(f'poll {poll + step}: the control replay contains a pressed button')
            if (actual['stage'], actual['identity']) != (control['stage'], control['identity']):
                raise ValueError(f'poll {poll}, actor {actor}: reference scenarios differ')
            differs = any(actual.get(field) != control.get(field) for field in state_fields)
            if differs and (first_input is None or poll <= first_input):
                raise ValueError(f'poll {poll}, actor {actor}: replays differ before the input')
            if first_response is None and differs and actor == 0:
                first_response = poll
            samples.append(dict(tick=tick, input=masks[-1], dc_packets=packet_text, mixed_packets=mixed, **actual))
            controls.append(dict(tick=tick, input=0, dc_packets=' '.join(['0000'] * stride),
                                 mixed_packets=0, **control))
        if first_input is None:
            first_input = next((p for p in range(poll, poll + stride) if active[p, 0]['dc_pressed']), None)
    if first_response is None:
        raise ValueError('the player never diverged from the neutral replay after input')
    evidence = f'first pressed poll {first_input}; first player response at poll {first_response}'
    clock = 'retail_frame' if clock_verified else 'maple_poll'
    for row in samples + controls:
        row.update(match='versus_cpu', control_evidence=evidence, clock=clock)
    print(evidence)
    print(f'clock: {clock}')
    return samples, controls


def write_trace(path, rows):
    with path.open('w', newline='', encoding='utf-8') as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)


def load_trace(path):
    rows = {}
    with path.open(newline='', encoding='utf-8-sig') as stream:
        reader = csv.DictReader(stream)
        required = {'tick', 'actor', 'stage', 'input', 'identity', 'health', 'ring_out', *WORLD_AXES}
        if not reader.fieldnames or not required.issubset(reader.fieldnames):
            raise ValueError(f'{path}: missing required physics columns')
        for row in reader:
            tick, actor = int(row['tick']), int(row['actor'])
            if tick < 0 or actor not in (0, 1) or (tick, actor) in rows:
                raise ValueError(f'{path}: invalid or repeated tick {tick}, actor {actor}')
            for name in WORLD_AXES:
                row[name] = float32(float(row[name]))
            for name in ('stage', 'input', 'identity', 'health', 'ring_out'):
                row[name] = int(row[name])
            rows[tick, actor] = row
    if not rows:
        raise ValueError(f'{path}: empty trace')
    return rows


def compare_response(native, reference, native_neutral, reference_neutral, epsilon):
    if not native.keys() == reference.keys() == native_neutral.keys() == reference_neutral.keys():
        raise ValueError('response comparison requires the same ticks and actors in all four traces')
    effects = {axis: {'first_native': None, 'first_reference': None, 'first_difference': None,
                      'max_abs_difference': 0}
               for axis in WORLD_AXES}
    compared_ticks = 0
    started = False
    first_input = None
    motion_response = {}
    for tick, actor in sorted(native):
        key = tick, actor
        actual, original = native[key], reference[key]
        if actual['input'] != original['input'] or actual['stage'] != original['stage']:
            raise ValueError(f'tick {tick}: pulse cases have unequal stage or input')
        for pulse, neutral in ((actual, native_neutral[key]), (original, reference_neutral[key])):
            if neutral['input'] or any(pulse[f] != neutral[f] for f in ('stage', 'identity')):
                raise ValueError(f'tick {tick}, actor {actor}: mismatched neutral replay')
            if not (started or actual['input']) and any(
                    pulse[f] != neutral[f] for f in (*WORLD_AXES, 'health', 'ring_out')):
                raise ValueError(f'tick {tick}, actor {actor}: neutral and pulse differ before input')
        if original.get('clock') != 'retail_frame' or reference_neutral[key].get('clock') != 'retail_frame':
            raise ValueError('response comparison requires verification of both retail frame counters')
        started = started or bool(actual['input'])
        if actor:
            continue
        if actual['identity'] != original['identity']:
            raise ValueError('response comparison requires the same player fighter')
        if first_input is None and actual['input']:
            first_input = tick
        for name, pulse, neutral in (('native', actual, native_neutral[key]),
                                     ('reference', original, reference_neutral[key])):
            motion, idle = pulse.get('motion'), neutral.get('motion')
            if started and name not in motion_response and motion and idle and motion != idle:
                motion_response[name] = dict(tick=tick, motion=int(motion), neutral_motion=int(idle))
        compared_ticks += 1
        for axis, report in effects.items():
            actual_delta = actual[axis] - native_neutral[key][axis]
            original_delta = original[axis] - reference_neutral[key][axis]
            for name, delta in (('first_native', actual_delta), ('first_reference', original_delta)):
                if report[name] is None and abs(delta) > epsilon:
                    report[name] = dict(tick=tick, delta=delta)
            difference = abs(actual_delta - original_delta)
            if report['first_difference'] is None and difference > epsilon:
                report['first_difference'] = dict(tick=tick, native=actual_delta, reference=original_delta)
            report['max_abs_difference'] = max(report['max_abs_difference'], difference)
    if not started:
        raise ValueError('response comparison requires a non-neutral input')
    return dict(actor=0, compared_ticks=compared_ticks, first_input_tick=first_input,
                first_motion_response=motion_response, metrics=effects)


def actor_writes(args):
    rows = load_arcade(args.trace)
    start = args.press if args.press is not None else args.after_poll
    first = rows[start, args.actor]
    if (first['scene'], first['substate']) != (7, 9):
        raise ValueError('the starting poll must be in a live Arcade fight')
    if args.press is not None and not rows[start, 0]['dc_pressed']:
        raise ValueError('--press must name a pressed Maple packet in the active Arcade round')
    life = args.command == 'life-writes'
    field = 'health' if life else args.axis
    offset = 0x46 if life else 0x10 + 4 * WORLD_AXES.index(field)
    address = (args.actor_address & 0x1fffffff) + offset
    width = 2 if life else 4
    before = first
    for poll in range(start + 1, args.end + 1):
        after = rows[poll, args.actor]
        if (after['scene'], after['substate'], after['identity'], after['stage']) != (
                7, 9, first['identity'], first['stage']):
            raise ValueError('the search crossed out of the original Arcade matchup')
        if after[field] != before[field]:
            break
        before = after
    else:
        raise ValueError(f'no observed {field} change after poll {start}')
    if life and after[field] > before[field]:
        raise ValueError('the first life change was an increase')

    prior_bits, wanted_bits = before[field], after[field]
    if not life:
        prior_bits = struct.unpack('<I', struct.pack('<f', prior_bits))[0]
        wanted_bits = struct.unpack('<I', struct.pack('<f', wanted_bits))[0]
    candidates = []
    pending = None
    last_bits = None
    with args.log.open(encoding='utf-8', errors='replace') as stream:
        for line_number, line in enumerate(stream, 1):
            match = RAM_WRITE.match(line)
            if not match:
                continue
            ta, raw_pc, raw_pr, raw_dest, size, raw_bits = match.groups()
            if int(raw_dest, 16) != address or int(size) != width:
                continue
            pc, pr, bits = (int(value, 16) for value in (raw_pc, raw_pr, raw_bits))
            if bits == prior_bits:
                pending = []
            elif pending is not None and bits != last_bits:
                value = bits if life else struct.unpack('<f', struct.pack('<I', bits))[0]
                pending.append(dict(line=line_number, ta=int(ta), pc=f'{(pc - 2) & 0x1fffffff:#010x}',
                                    pr=f'{pr:#010x}', bits=f'{bits:#010x}', value=value))
                if bits == wanted_bits:
                    candidates.append(pending)
                    pending = None
            last_bits = bits
    if len(candidates) != 1:
        raise ValueError(f'expected one write sequence joining the two snapshots, found {len(candidates)}')
    fields = ('poll', 'game_frame', 'identity', 'motion', field) if life else ('poll', 'game_frame', 'motion', field)
    return dict(trace=str(args.trace), log=str(args.log), actor=args.actor,
                **({'field': field} if life else {'axis': field}),
                address=f'{address:#010x}',
                **({'first_pressed_poll': start} if args.press is not None else {'after_poll': start}),
                before={key: before[key] for key in fields}, after={key: after[key] for key in fields},
                writes=candidates[0])


def physics_report(native, reference, epsilon, required_events=()):
    common = sorted(native.keys() & reference.keys())
    if not common:
        raise ValueError('the traces have no common ticks and actors')
    blockers = {}
    last = max(tick for tick, _ in common)
    if last == 0 or len(common) != 2 * (last + 1) or native.keys() != reference.keys():
        blockers['coverage'] = 'unequal, sparse or tick-zero-only traces'
    equal_opening_life = {actor for actor in (0, 1) if (0, actor) in native and (0, actor) in reference
                          and native[0, actor]['health'] == reference[0, actor]['health']}
    metrics = {}
    for tick, actor in common:
        key = tick, actor
        actual, original = native[key], reference[key]
        if original.get('match') != 'versus_cpu' or not original.get('control_evidence'):
            blockers.setdefault('control', f"original control is {original.get('match', 'unverified')}")
        if actor == 1 and actual.get('actor_input_driven') == '1':
            blockers.setdefault('control', f'tick {tick}: scripted opponent versus original CPU')
        if original.get('clock') != 'retail_frame':
            blockers.setdefault('clock', 'the original physics frame counter was not verified')
        if int(original.get('mixed_packets', 0)):
            blockers.setdefault('input_latch', f'tick {tick}: multiple masks before the sample; the replay uses the last packet')
        for field in ('stage', 'identity', 'input'):
            if actual[field] != original[field]:
                blockers.setdefault(field, f'tick {tick}, actor {actor}: {actual[field]} vs {original[field]}')
        values = {axis: (actual[axis], original[axis]) for axis in WORLD_AXES}
        if not tick and any(abs(a - b) > epsilon for a, b in values.values()):
            blockers.setdefault('initial_position', f'actor {actor} starts at a different origin')
        values['ring_out'] = actual['ring_out'], original['ring_out']
        if actual.get('motion') is not None and original.get('motion') is not None:
            values['motion'] = int(actual['motion']), int(original['motion'])
            motion_frames = int(actual.get('motion_frame', 0)), int(original.get('motion_frame', 0))
            if values['motion'][0] == values['motion'][1] and min(motion_frames) > 0:
                values['motion_frame'] = motion_frames
        if actor in equal_opening_life:
            values['health'] = actual['health'], original['health']
        previous = tick - 1, actor
        if previous in native and previous in reference:
            past_native, past_reference = native[previous], reference[previous]
            for axis in WORLD_AXES:
                values['delta_' + axis] = actual[axis] - past_native[axis], original[axis] - past_reference[axis]
            values['health_loss'] = actual['health'] < past_native['health'], original['health'] < past_reference['health']
        for field, (a, b) in values.items():
            difference = abs(a - b)
            tolerance = epsilon if field in WORLD_AXES or field.startswith('delta_') else 0
            report = metrics.setdefault(field, dict(samples=0, mismatches=0, max_abs=0, first=None))
            report['samples'] += 1
            report['max_abs'] = max(report['max_abs'], difference)
            if difference > tolerance:
                report['mismatches'] += 1
                if report['first'] is None:
                    report['first'] = dict(tick=tick, actor=actor, native=a, reference=b)
            if field in EVENTS:
                for source, occurred in (('native', a), ('reference', b)):
                    count = source + '_active_samples'
                    report[count] = report.get(count, 0) + int(occurred)
                    if occurred:
                        report.setdefault(source + '_first_active', dict(tick=tick, actor=actor))
    for field in required_events:
        if not metrics.get(field, {}).get('reference_active_samples'):
            blockers.setdefault('event_coverage', []).append(field)
    mismatch = any(report['mismatches'] for report in metrics.values())
    status = 'INCOMPARABLE' if blockers else 'DIVERGENT' if mismatch else 'MATCHED_MEASUREMENTS'
    return dict(status=status, compared_rows=len(common), epsilon=epsilon, blockers=blockers,
                metrics=metrics, unmapped=UNMAPPED)


def comparison(args):
    native = load_trace(args.native)
    reference = load_trace(args.reference)
    result = physics_report(native, reference, args.epsilon, args.require_event)
    if args.native_neutral and args.reference_neutral:
        result['response_to_input'] = compare_response(
            native, reference, load_trace(args.native_neutral), load_trace(args.reference_neutral), args.epsilon)
    return result


def compare_native_replays(first, second, required_events):
    expected = load_trace(first)
    actual = load_trace(second)
    last = max((tick for tick, _ in expected), default=0)
    if not last or expected.keys() != {(tick, actor) for tick in range(last + 1) for actor in (0, 1)}:
        raise ValueError('expected a complete replay starting at tick zero with two actor rows per tick')
    if expected.keys() != actual.keys():
        raise ValueError('replays have different ticks or actor rows')
    coverage = {}
    for key in sorted(expected):
        a, b = expected[key], actual[key]
        fields = sorted(name for name in a.keys() | b.keys() if a.get(name) != b.get(name))
        if fields:
            return dict(tick=key[0], actor=key[1], differences={
                name: [a.get(name), b.get(name)] for name in fields
            }), 1
        if int(a.get('contact', 0)):
            coverage.setdefault('contact', key[0])
        for event in ('blocked', 'counter', 'damage', 'ring_out', 'hitstop', 'escaped'):
            if int(a.get(event, 0)):
                coverage.setdefault(event, key[0])
    missing = sorted(set(required_events) - coverage.keys())
    return dict(ticks=last, first_event_ticks=coverage, missing_events=missing), 2 if missing else 0


def repertoire_expectations(path):
    expected = {}
    victims = {}
    for line_number, line in enumerate(path.read_text(encoding='ascii').splitlines(), 1):
        fields = line.split('#', 1)[0].split()
        if not fields:
            continue
        fixed_fields = 6 if len(fields) > 4 and fields[4].startswith('clip=') else 12
        if len(fields) < fixed_fields:
            raise ValueError(f'{path}:{line_number}: incomplete move row')
        options = {}
        for field in fields[fixed_fields:]:
            name, separator, value = field.partition('=')
            if not separator or name not in ('id', 'chain', 'hits', 'escape', 'victim') or name in options:
                raise ValueError(f'{path}:{line_number}: invalid move option {field!r}')
            options[name] = value
        side, move_id = int(fields[0]), int(options.get('id', '0'))
        if side not in (1, 2) or move_id <= 0:
            raise ValueError(f'{path}:{line_number}: coverage requires a positive id for each move')
        if (side, move_id) in expected:
            raise ValueError(f'{path}:{line_number}: duplicate move id {move_id} for side {side}')
        extra_hits = len(options['hits'].split('/')) if 'hits' in options else 0
        expected[side, move_id] = {
            'started': None,
            **{f'window_{window}': None for window in range(1, 2 + extra_hits)}
        }
        if 'escape' in options:
            expected[side, move_id]['escaped'] = None
        if 'victim' in options:
            expected[side, move_id]['victim_animation'] = None
            victims[side, move_id] = int(options['victim'])
    if not expected:
        raise ValueError(f'{path}: no moves to verify')
    return expected, victims


def run_sdl_replay(args, script, trace, ticks, *, moves=None):
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    command = [str(args.exe.resolve()), str(args.assets.resolve()),
               '--stage', args.stage, '--frames', str(ticks),
               '--physics-input', str(script.resolve()), '--physics-trace', str(trace.resolve())]
    if moves is not None:
        command.extend(('--preview-moves', str(moves.resolve())))
    subprocess.run(command, cwd=ROOT, env=env, check=True, capture_output=True, text=True,
                   timeout=max(30, ticks / 5 + 15))
    rows = load_trace(trace)
    if len(rows) != (ticks + 1) * 2 or max(tick for tick, _ in rows) != ticks:
        raise ValueError(f'{trace}: incomplete replay')
    return rows


def locomotion_check(args):
    stages = (1, 2, 4, 5, 6, 7, 8, 9, 11, 12, 13, 14, 15)
    # Retreat, add depth, release horizontal, reverse depth, stop, advance, stop.
    sequence = ((18, '1,1'), (15, '9,9'), (8, '8,8'), (16, '4,4'),
                (6, '0,0'), (12, '2,2'), (8, '0,0'))
    ticks = sum(duration for duration, _ in sequence)
    args.out.mkdir(parents=True, exist_ok=True)
    script = args.out / 'movement.txt'
    script.write_text(''.join((mask + '\n') * duration for duration, mask in sequence), encoding='ascii')
    results = []
    for stage in stages:
        args.stage = f'ST{stage:02X}'
        trace = args.out / f'{args.stage}.csv'
        try:
            rows = run_sdl_replay(args, script, trace, ticks)
            if any(row['stage'] != stage or row['phase'] != '1' for row in rows.values()):
                raise ValueError('unexpected stage or fight phase')
            for actor, direction in enumerate((1, -1)):
                positions = [(float(rows[tick, actor]['effective_x']), float(rows[tick, actor]['effective_z']))
                             for tick in range(ticks + 1)]
                checks = (
                    ('retreat', direction * (positions[18][0] - positions[0][0]) < 0),
                    ('depth during diagonal', positions[33][1] < positions[18][1]),
                    ('depth after horizontal release', positions[40][1] < positions[33][1]),
                    ('depth reversal', positions[57][1] > positions[43][1]),
                    ('advance', direction * (positions[75][0] - positions[63][0]) > 0),
                    ('settled after release', all(point == positions[77] for point in positions[77:])),
                )
                for description, passed in checks:
                    if not passed:
                        raise ValueError(f'actor {actor}: {description}')
        except (ValueError, OSError, subprocess.SubprocessError) as error:
            results.append(dict(stage=args.stage, passed=False, error=getattr(error, 'stderr', None) or str(error)))
        else:
            results.append(dict(stage=args.stage, passed=True))
    passed = sum(result['passed'] for result in results)
    path = args.out / 'report.json'
    path.write_text(json.dumps(dict(ticks=ticks, passed=passed, stages=results), indent=2) + '\n', encoding='utf-8')
    print(f'{passed}/{len(results)} stages passed: {path}')
    return int(passed != len(results))


def basic_strikes_check(args):
    # ST0C fixtures, cross-checked against the MT/MOTHEAD bank test.
    strikes = (
        ('Akira', 0, 1, 1583, 8, 32, 12, 'akira-x', 'akira-neutral', 1900),
        ('Akira', 0, 2, 435, 13, 49, 25, 'akira-early-kick', 'akira-neutral', 1890),
        ('Wolf', 1, 1, 1553, 11, 34, 14, 'wolf-confirmed-x', 'wolf-confirmed-neutral', 2020),
        ('Wolf', 1, 2, 544, 15, 51, 30, 'wolf-200', 'wolf-confirmed-neutral', 2020),
    )
    start_tick, ticks = 25, 80
    args.out.mkdir(parents=True, exist_ok=True)
    cases = []
    retail_checks = []
    for fighter, side, action, motion, first, duration, damage, capture, neutral, press in strikes:
        attack = 'punch' if action == 1 else 'kick'
        if args.retail_captures is not None:
            retail_checks.append(retail_strike_motion(args.retail_captures, fighter, attack,
                                                      capture, neutral, press, motion))
        for outcome in ('hit', 'block', 'whiff'):
            case = args.out / f'{fighter.lower()}-{attack}-{outcome}'
            script = case.with_suffix('.txt')
            masks = []
            for tick in range(1, ticks + 1):
                if tick < start_tick and outcome != 'whiff':
                    masks.append('2,2')
                    continue
                attack_input = ('10' if action == 1 else '20') if tick == start_tick else '0'
                defense = '40' if outcome == 'block' else '0'
                inputs = (defense, attack_input) if side else (attack_input, defense)
                masks.append(','.join(inputs))
            script.write_text('\n'.join(masks) + '\n', encoding='ascii')
            rows = run_sdl_replay(args, script, case.with_suffix('.csv'), ticks)
            observed = [(tick, actor, int(row['contact']), int(row['motion']),
                         int(row['damage']), int(row['blocked']), int(row['counter']))
                        for (tick, actor), row in sorted(rows.items()) if int(row['contact'])]
            expected = [] if outcome == 'whiff' else [
                (start_tick + first, side, action, motion, damage if outcome == 'hit' else 0,
                 int(outcome == 'block'), 0)]
            end_tick = start_tick + duration - 1
            expected_action = [(action, motion)] * (duration - 1)
            played = [(int(rows[tick, side]['action']), int(rows[tick, side]['motion']))
                      for tick in range(start_tick, end_tick)]
            life_lost = rows[0, side ^ 1]['health'] - rows[ticks, side ^ 1]['health']
            expected_loss = damage if outcome == 'hit' else 0
            problems = []
            if observed != expected or life_lost != expected_loss:
                problems.append('contact or life loss')
            if played != expected_action or int(rows[end_tick, side]['action']) != 0:
                problems.append('move, clip or recovery duration')
            cases.append(dict(fighter=fighter, attack=attack, outcome=outcome,
                              expected_contacts=expected, observed_contacts=observed,
                              life_lost=life_lost, issues=problems))
    failures = sum(bool(case['issues']) for case in cases)
    retail_failures = sum(not case['matched'] for case in retail_checks)
    report = args.out / 'report.json'
    report.write_text(json.dumps(dict(cases=cases, failures=failures, retail_motion=retail_checks,
                                      retail_motion_failures=retail_failures), indent=2) + '\n',
                      encoding='utf-8')
    print(f'{len(cases) - failures}/{len(cases)} SDL strike cases passed: {report}')
    if retail_checks:
        print(f'{len(retail_checks) - retail_failures}/{len(retail_checks)} retail motion IDs matched')
    return 1 if failures or retail_failures else 0


def retail_move_samples(root, fighter, attack, capture, neutral, press):
    path = root / f'normal-fight-{capture}'
    kind = ROUTES[fighter.lower()][0]
    rows, baseline = matched_samples(path, root / f'normal-fight-{neutral}', kind, press)
    if int(rows[press, 0]['dc_pressed']) != MASKS[attack] or int(baseline[press, 0]['dc_pressed']):
        raise ValueError(f'{path}: expected {attack} pulse against neutral at poll {press}')
    return path, rows, baseline


def retail_strike_motion(root, fighter, attack, capture, neutral, press, motion):
    path, rows, baseline = retail_move_samples(root, fighter, attack, capture, neutral, press)
    changed = next((row for key, row in sorted(rows.items())
                    if key[0] >= press and key[1] == 0 and key in baseline
                    and row['motion'] != baseline[key]['motion']), None)
    observed = int(changed['motion']) if changed is not None else None
    return dict(fighter=fighter, attack=attack, capture=str(path), input_poll=press,
                observed_motion=observed, expected_motion=motion,
                transition_poll=int(changed['poll']) if changed is not None else None,
                matched=observed == motion)


def basic_throws_check(args):
    start, contact, recovery, ticks = 25, 32, 62, 69
    throw_motion = 0x52b
    args.out.mkdir(parents=True, exist_ok=True)
    cases, retail = [], []
    for side, fighter, neutral in ((0, 'akira', 'akira-neutral'),
                                   (1, 'wolf', 'wolf-confirmed-neutral')):
        if args.retail_captures is not None:
            press = ROUTES[fighter][1]
            path, rows, _ = retail_move_samples(args.retail_captures, fighter, 'throw',
                                                 f'{fighter}-404', neutral, press)
            opener = [rows[press + offset, 0] for offset in (2, 5)]
            sequence = [(int(row['motion']), int(row['motion_frame'])) for row in opener]
            target_life = sorted({int(row['health']) for (poll, actor), row in rows.items()
                                  if poll >= press and actor == 1})
            retail.append(dict(fighter=fighter, capture=str(path), input_poll=press,
                               sequence=sequence, target_life=target_life,
                               matched=(sequence == [(0x93, 1), (throw_motion, 1)]
                                        and len(target_life) == 1)))
        for guarded in (True, False):
            # Both recorded catches beat the guard the walk leaves in range.
            catches = guarded
            entry, taken, held = {'akira': (0x9c1, 40, 105), 'wolf': (0x450, 60, 150)}[fighter]
            length = held if catches else ticks
            scenario = 'guarded' if guarded else 'out-of-range'
            case = args.out / f'{fighter}-{scenario}'
            script = case.with_suffix('.txt')
            inputs = []
            for tick in range(1, length + 1):
                if guarded and tick < start:
                    inputs.append('2,2')
                    continue
                masks = ['0', '0']
                masks[side] = '50' if tick == start else '0'
                masks[side ^ 1] = '40' if guarded else '0'
                inputs.append(','.join(masks))
            script.write_text('\n'.join(inputs) + '\n', encoding='ascii')
            rows = run_sdl_replay(args, script, case.with_suffix('.csv'), length)
            observed = [(tick, actor, int(row['contact']), int(row['blocked']), int(row['damage']))
                        for (tick, actor), row in sorted(rows.items()) if int(row['contact'])]
            begin = rows[start, side]
            lost = rows[0, side ^ 1]['health'] - rows[length, side ^ 1]['health']
            expected = [(contact, side, 3, 0, 24)] if guarded else []
            if catches:
                expected = [(start, side, 3, 0, 0)]
            problems = []
            if not catches:
                entry = throw_motion
            if (int(begin['action']), int(begin['motion']), int(begin['motion_frame'])) != (3, entry, 1):
                problems.append('throw entry')
            if not catches and (int(rows[recovery - 1, side]['action']) != 3 or
                                int(rows[recovery, side]['action']) != 0):
                problems.append('throw recovery')
            if observed != expected or lost != (taken if catches else 0):
                problems.append('contact or life loss')
            if guarded and not catches and not int(rows[contact - 1, side ^ 1]['guarding']):
                problems.append('defender did not enter guard')
            cases.append(dict(fighter=fighter, scenario=scenario, observed_contacts=observed,
                              expected_contacts=expected, life_lost=lost, issues=problems))
    failed = sum(bool(case['issues']) for case in cases)
    retail_failed = sum(not case['matched'] for case in retail)
    report = args.out / 'report.json'
    report.write_text(json.dumps(dict(sdl_preview=cases, retail_attempts=retail,
                                      failures=failed + retail_failed), indent=2) + '\n', encoding='utf-8')
    print(f'{len(cases) - failed}/{len(cases)} SDL throw preview cases passed: {report}')
    if retail:
        print(f'{len(retail) - retail_failed}/{len(retail)} retail throw attempts matched their capture sequence')
    return 1 if failed or retail_failed else 0


def repertoire_check(args):
    expected, victims = repertoire_expectations(args.moves)
    args.out.mkdir(parents=True, exist_ok=True)
    for index, script in enumerate(args.scripts, 1):
        with script.open(encoding='ascii') as stream:
            ticks = sum(1 for _ in stream)
        if not ticks:
            raise ValueError(f'{script}: empty input script')
        trace = args.out / f'replay-{index}.csv'
        rows = run_sdl_replay(args, script, trace, ticks, moves=args.moves)
        for (tick, actor), row in rows.items():
            evidence = dict(replay=index, tick=tick)
            started = int(row['move_started'])
            if started:
                events = expected[actor + 1, started]
                events['started'] = events['started'] or evidence
            move = int(row['contact_move'])
            if move:
                key = actor + 1, move
                events = expected[key]
                escaped = int(row['escaped'])
                event = 'escaped' if escaped else f"window_{row['contact_window']}"
                events[event] = events[event] or evidence
                if key in victims and not escaped:
                    target = rows[tick, actor ^ 1]
                    if int(target['motion']) == victims[key]:
                        events['victim_animation'] = events['victim_animation'] or evidence
    moves = [dict(side=side, id=move_id, evidence=events,
                  missing=[name for name, evidence in events.items() if evidence is None])
             for (side, move_id), events in sorted(expected.items())]
    missing = sum(bool(move['missing']) for move in moves)
    report = dict(moves=moves, incomplete_moves=missing, scripts=[str(script) for script in args.scripts])
    path = args.out / 'report.json'
    path.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(f'{len(moves) - missing}/{len(moves)} moves covered: {path}')
    return 2 if missing else 0


def report_exit(result):
    return {'MATCHED_MEASUREMENTS': 0, 'DIVERGENT': 1, 'INCOMPARABLE': 2}[result['status']]


def write_native_input(path, rows):
    masks = {row['tick']: row['input'] for row in rows if row['actor'] == 0}
    if len(masks) != max(masks) + 1:
        raise ValueError('--native-input requires consecutive checkpoints')
    path.write_text(''.join(f'{masks[tick]:x}\n' for tick in range(1, len(masks))), encoding='ascii')


def arcade_check(args):
    rows, neutral = arcade_rows(args)
    if any(row['clock'] != 'retail_frame' for row in rows):
        raise ValueError('the selected Maple polls do not cover consecutive original physics frames')
    stage = rows[0]['stage']
    if any(row['stage'] != stage for row in rows):
        raise ValueError('the selected Arcade window spans multiple stages')

    args.out.mkdir(parents=True, exist_ok=True)
    args.reference = args.out / 'dreamcast.csv'
    args.reference_neutral = args.out / 'dreamcast-neutral.csv'
    args.native = args.out / 'sdl.csv'
    args.native_neutral = args.out / 'sdl-neutral.csv'
    write_trace(args.reference, rows)
    write_trace(args.reference_neutral, neutral)

    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    for trace, samples in ((args.native, rows), (args.native_neutral, neutral)):
        input_path = trace.with_suffix('.txt')
        write_native_input(input_path, samples)
        subprocess.run([str(args.exe.resolve()), str(args.assets.resolve()),
                        '--stage', f'ST{stage:02X}', '--frames', str(args.ticks),
                        '--physics-input', str(input_path.resolve()), '--physics-trace', str(trace.resolve())],
                       cwd=ROOT, env=env, check=True, capture_output=True, text=True,
                       timeout=max(30, args.ticks / 5 + 15))
    result = comparison(args)
    result['arcade_case'] = dict(
        stage=f'ST{stage:02X}', first_poll=args.start, last_poll=args.end,
        first_frame=rows[0]['game_frame'], last_frame=rows[-1]['game_frame'],
        polls_per_tick=args.poll_stride,
        pulse_capture=str(args.trace), neutral_capture=str(args.neutral),
        dreamcast_to_sdl=args.key, executable=str(args.exe), assets=str(args.assets))
    report_path = args.out / 'report.json'
    report_path.write_text(json.dumps(result, indent=2, allow_nan=False) + '\n', encoding='utf-8')
    print(f'{result["status"]}: {report_path}')
    return report_exit(result)


TITLE_POSE = re.compile(
    r'title pose pair=(\d+) time=(\d+) actor=([01]) motion=([0-9a-f]+) frame=(\d+) yaw=([0-9a-f]+) '
    r'origin=\(([^)]+)\) pelvis=\(([^)]+)\) wrist_left=\(([^)]+)\) wrist_right=\(([^)]+)\)'
)
TITLE_ACTORS = (0x0C1FEFE4, 0x0C20138C)
TITLE_POINTS = {'origin': 0x10, 'pelvis': 0x1b0,
                'wrist_left': 0x1b0 + 5 * 64, 'wrist_right': 0x1b0 + 9 * 64}
TITLE_JOINTS = 18
TITLE_MATRIX = struct.Struct('<16f')


def intro_check(args):
    reports = []
    image = args.image.read_bytes()
    pair_table = TITLE_PAIRS_START - DEFAULT_IMAGE_ADDRESS
    starts = [149]
    for pair in range(TITLE_PAIR_COUNT):
        ticks = struct.unpack_from('<H', image, pair_table + PAIR_SIZE * pair + 2)[0] + 1
        starts.append(starts[-1] + ticks)
    inputs = [(False, *row) for row in args.checkpoint] + [(True, *row) for row in args.savestate]
    if not inputs:
        raise ValueError('intro-check requires --checkpoint or --savestate')
    for saved, ta_text, state, log in inputs:
        ta = int(ta_text)
        state = Path(state)
        pair = bisect_right(starts, ta)
        if not 1 <= pair <= TITLE_PAIR_COUNT:
            raise ValueError(f'TA {ta} is outside the opening')
        time = ta - starts[pair - 1] + 1
        if saved:
            _, ram, _ = locate_ram(load_state(str(state)), image, DEFAULT_IMAGE_ADDRESS, None)
        else:
            pc, _ = entry_registers(state)
            if pc & 0x1fffffff != 0x0c06d13a:
                raise ValueError(f'{state}: expected opening draw entry, got PC {pc:#x}')
            ram = entry_ram(state)
        next_pair, = struct.unpack('<I', read_ram(ram, NEXT_PAIR, 4))
        next_time, = struct.unpack('<H', read_ram(ram, CAMERA_TIME, 2))
        if (next_pair, next_time) != (TITLE_PAIRS_START + pair * PAIR_SIZE, time + 1):
            raise ValueError(f'{state}: clock does not match TA {ta}, pair {pair}, time {time}')
        samples = {}
        matrices = {}
        source = Path(log).read_text(encoding='utf-8-sig')
        for match in TITLE_POSE.finditer(source):
            if (int(match[1]), int(match[2])) == (pair, time):
                actor = int(match[3])
                samples[actor] = match.groups()[3:]
                joints = re.match(r'\r?\ntitle matrices actor=' + str(actor) + r' (.+)', source[match.end():])
                if joints:
                    matrices[actor] = tuple(map(float, joints[1].split()))
        if samples.keys() != {0, 1}:
            raise ValueError(f'{log}: missing actors for TA {ta}')
        for actor, address in enumerate(TITLE_ACTORS):
            base = address - RAM_BASE
            motion, frame = struct.unpack_from('<2H', ram, base + 0x3c)
            yaw, = struct.unpack_from('<H', ram, base + 0x1e)
            reference_health, = struct.unpack_from('<H', ram, base + 0x46)
            sample = samples[actor]
            observed = int(sample[0], 16), int(sample[1]), int(sample[2], 16)
            errors = {}
            for (point, offset), values in zip(TITLE_POINTS.items(), sample[3:]):
                actual = tuple(map(float, values.split(',')))
                original = struct.unpack_from('<3f', ram, base + offset)
                errors[point] = max(abs(a - b) for a, b in zip(actual, original))
            result = {'ta': ta, 'pair': pair, 'actor': actor, 'motion': f'{motion:04x}', 'frame': frame,
                      'yaw': f'{yaw:04x}', 'reference_health': reference_health,
                      'same_motion_frame_yaw': observed == (motion, frame, yaw),
                      'max_axis_error': errors}
            if args.joints:
                joints = matrices.get(actor, ())
                if len(joints) != TITLE_JOINTS * 16 or not all(map(math.isfinite, joints)):
                    raise ValueError(f'{log}: missing or invalid joint matrices for actor {actor}')
                rotations, translations = [], []
                for joint in range(TITLE_JOINTS):
                    original = TITLE_MATRIX.unpack_from(ram, base + 0x180 + joint * TITLE_MATRIX.size)
                    errors_by_word = [abs(value - joints[joint * 16 + word]) for word, value in enumerate(original)]
                    rotations.append(max(errors_by_word[word] for word in (0, 1, 2, 4, 5, 6, 8, 9, 10)))
                    translations.append(max(errors_by_word[12:15]))
                result['joint_rotation_errors'] = rotations
                result['joint_translation_errors'] = translations
            reports.append(result)
    max_error = max(max(row['max_axis_error'].values()) for row in reports)
    summary = {'max_axis_error': max_error}
    if args.joints:
        for field in ('joint_rotation_errors', 'joint_translation_errors'):
            summary['max_' + field.removesuffix('_errors') + '_error'] = max(max(row[field]) for row in reports)
    passed = max(summary.values()) <= args.epsilon and all(row['same_motion_frame_yaw'] for row in reports)
    print(json.dumps({'passed': passed, **summary, 'tolerance': args.epsilon, 'actors': reports},
                     indent=2, allow_nan=False))
    return 0 if passed else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='command', required=True)
    retail = commands.add_parser('retail', help='export original physics values from a motion-timeline capture')
    retail.add_argument('timeline', type=Path, help='motion_timeline.json from native_motion_timeline_probe.py')
    retail.add_argument('out', type=Path)
    retail.add_argument('--image', type=Path, default=ROOT / 'extract/exe/1ST_READ.unsc.bin')
    retail.add_argument('--native-input', type=Path, help='write the translated masks for vf3port --physics-input')
    retail.add_argument('--control-evidence', help='reference for a verified live human-vs-CPU round')
    retail.add_argument('--key', action='append', default=[], metavar='DREAMCAST_BIT:NATIVE_MASK')
    retail.add_argument('--input-lag', type=int, help='verified tick offset from KEYF event to sampled tick')
    arcade = commands.add_parser('arcade', help='validate control against a neutral Maple poll replay')
    arcade.add_argument('trace', type=Path)
    arcade.add_argument('neutral', type=Path)
    arcade.add_argument('out', type=Path)
    arcade.add_argument('--start', type=int, required=True, help='first port-A poll')
    arcade.add_argument('--end', type=int, required=True, help='last port-A poll, inclusive')
    arcade.add_argument('--key', action='append', default=[], metavar='DREAMCAST_BIT:NATIVE_MASK')
    arcade.add_argument('--native-input', type=Path)
    arcade.add_argument('--neutral-out', type=Path, help='export the aligned neutral trace')
    native = commands.add_parser('compare-native', help='compare two SDL replays tick by tick')
    native.add_argument('first', type=Path)
    native.add_argument('second', type=Path)
    native.add_argument('--require-event', action='append', default=[],
                        choices=('contact', 'blocked', 'counter', 'damage', 'ring_out', 'hitstop', 'escaped'))
    repertoire = commands.add_parser('repertoire-check', help='exercise a move table and verify each contact window')
    repertoire.add_argument('moves', type=Path)
    repertoire.add_argument('out', type=Path)
    repertoire.add_argument('scripts', type=Path, nargs='+')
    repertoire.add_argument('--stage', default='ST0C')
    repertoire.add_argument('--exe', type=Path, default=ROOT / 'build/vf3port.exe')
    repertoire.add_argument('--assets', type=Path, default=ROOT / 'build/vf3_assets.vfa')
    basic = commands.add_parser('basic-strikes-check', help='verify the four default SDL strikes on ST0C')
    basic.set_defaults(stage='ST0C')
    basic.add_argument('out', type=Path)
    basic.add_argument('--exe', type=Path, default=ROOT / 'build/vf3port.exe')
    basic.add_argument('--assets', type=Path, default=ROOT / 'build/vf3_assets.vfa')
    basic.add_argument('--retail-captures', type=Path, metavar='DIR',
                       help='also check motion IDs against retained Normal Mode captures in DIR')
    locomotion = commands.add_parser('locomotion-check', help='verify SDL directional movement on every selectable stage')
    locomotion.add_argument('out', type=Path)
    locomotion.add_argument('--exe', type=Path, default=ROOT / 'build/vf3port.exe')
    locomotion.add_argument('--assets', type=Path, default=ROOT / 'build/vf3_assets.vfa')
    throws = commands.add_parser('basic-throws-check', help='verify the default SDL throw preview on ST0C')
    throws.set_defaults(stage='ST0C')
    throws.add_argument('out', type=Path)
    throws.add_argument('--exe', type=Path, default=ROOT / 'build/vf3port.exe')
    throws.add_argument('--assets', type=Path, default=ROOT / 'build/vf3_assets.vfa')
    throws.add_argument('--retail-captures', type=Path, metavar='DIR',
                        help='also check the retained Normal Mode throw attempts in DIR')
    diff = commands.add_parser('compare', help='report first divergence and coverage as JSON')
    diff.add_argument('native', type=Path)
    diff.add_argument('reference', type=Path)
    diff.add_argument('--epsilon', type=float, default=0, help='optional world-unit tolerance')
    diff.add_argument('--native-neutral', type=Path)
    diff.add_argument('--reference-neutral', type=Path)
    check = commands.add_parser('arcade-check', help='run both SDL replays against captured Arcade rounds')
    check.add_argument('trace', type=Path)
    check.add_argument('neutral', type=Path)
    check.add_argument('out', type=Path)
    check.add_argument('--start', type=int, help='first Maple poll (default: first active Arcade poll)')
    check.add_argument('--ticks', type=int, required=True, help='number of physics updates after tick zero')
    check.add_argument('--poll-stride', type=int, default=1, help='Maple polls per gameplay sample, starting at --start')
    check.add_argument('--key', action='append', default=[], metavar='DREAMCAST_BIT:NATIVE_MASK')
    check.add_argument('--exe', type=Path, default=ROOT / 'build/vf3port.exe')
    check.add_argument('--assets', type=Path, default=ROOT / 'build/vf3_assets.vfa')
    check.add_argument('--epsilon', type=float, default=0, help='optional world-unit tolerance')
    intro = commands.add_parser('intro-check', help='verify both SDL actors against retail opening transforms')
    intro.add_argument('--checkpoint', nargs=3, action='append', default=[],
                       metavar=('TA', 'STATE', 'SDL_LOG'))
    intro.add_argument('--savestate', nargs=3, action='append', default=[], metavar=('TA', 'STATE', 'SDL_LOG'))
    intro.add_argument('--image', type=Path, default=ROOT / 'extract/gamedata/1ST_READ.BIN')
    intro.add_argument('--joints', action='store_true', help='also compare rotation and translation of all 18 joints')
    intro.add_argument('--epsilon', type=float, default=1e-5, help='maximum error on each world axis')
    root = commands.add_parser('root-writes', help='identify the writes leading to the first observed Arcade coordinate change')
    root.add_argument('trace', type=Path, help='arcade_polls.csv from the same interpreter run as the log')
    root.add_argument('log', type=Path, help='run.log with --reference-write-range')
    root_start = root.add_mutually_exclusive_group(required=True)
    root_start.add_argument('--press', type=int, help='first live Maple poll with the command')
    root_start.add_argument('--after-poll', type=int, help='start just after a chosen live poll')
    root.add_argument('--end', type=int, required=True, help='last Maple poll to search')
    root.add_argument('--actor', type=int, default=0, choices=(0, 1))
    root.add_argument('--actor-address', type=integer, required=True, help='retail actor base address')
    root.add_argument('--axis', default='x', choices=WORLD_AXES)
    life = commands.add_parser('life-writes', help='identify writes leading to the first retail loss of life after input')
    life.add_argument('trace', type=Path, help='arcade_polls.csv from the same run as the log')
    life.add_argument('log', type=Path, help='run.log with the actor life halfword watched')
    life.add_argument('--press', type=int, required=True, help='first live Maple poll with the command')
    life.add_argument('--end', type=int, required=True, help='last Maple poll to search')
    life.add_argument('--actor', type=int, default=1, choices=(0, 1))
    life.add_argument('--actor-address', type=integer, required=True, help='retail actor base address')
    reaction = commands.add_parser('reaction-timing', help='verify frame progression across a retail hit')
    reaction.add_argument('trace', type=Path, help='arcade_polls.csv with both live actors')
    reaction.add_argument('--start', type=int, required=True, help='first poll of the aligned window')
    reaction.add_argument('--ticks', type=int, required=True, help='number of gameplay samples to read')
    reaction.add_argument('--poll-stride', type=int, default=3, help='Maple polls per gameplay sample')
    reaction.add_argument('--attacker', type=int, default=0, choices=(0, 1))
    reaction.add_argument('--reaction', type=integer, required=True, help='expected retail reaction motion ID')
    throw = commands.add_parser('throw-timing', help='measure paired motions and life loss in a retail throw')
    throw.add_argument('trace', type=Path, help='arcade_polls.csv with both live actors')
    throw.add_argument('--neutral', type=Path, required=True, help='directory of the matching neutral capture')
    throw.add_argument('--start', type=int, required=True, help='first Maple poll delivering P+G')
    throw.add_argument('--ticks', type=int, required=True, help='gameplay samples including the end of the pair')
    throw.add_argument('--poll-stride', type=int, default=3, help='Maple polls per gameplay sample')
    training = commands.add_parser('training-check', help='verify declared commands in a cold Training replay')
    training.add_argument('trace', type=Path, help='arcade_polls.csv from the Dreamcast Training route')
    training.add_argument('cases', type=Path, help='JSON matchup and controller cases')
    for command in (diff, check):
        command.add_argument('--require-event', action='append', default=[], choices=EVENTS,
                             help='require an observed event of this type in the original case')
    args = parser.parse_args()
    try:
        if args.command in ('compare', 'arcade-check', 'intro-check'):
            if not math.isfinite(args.epsilon) or args.epsilon < 0:
                raise ValueError('epsilon must be finite and nonnegative')
        if args.command == 'arcade-check':
            if args.poll_stride < 1 or (args.poll_stride > 1 and args.start is None):
                raise ValueError('use a positive --poll-stride and specify --start for grouped polls')
            return arcade_check(args)
        if args.command == 'intro-check':
            return intro_check(args)
        if args.command == 'reaction-timing':
            print(json.dumps(reaction_timing(args), indent=2))
            return 0
        if args.command == 'throw-timing':
            print(json.dumps(throw_timing(args), indent=2))
            return 0
        if args.command == 'training-check':
            return training_check(args)
        if args.command in ('root-writes', 'life-writes'):
            print(json.dumps(actor_writes(args), indent=2, allow_nan=False))
            return 0
        if args.command == 'compare-native':
            result, code = compare_native_replays(args.first, args.second, args.require_event)
            print(json.dumps(result, indent=2, allow_nan=False))
            return code
        if args.command == 'repertoire-check':
            return repertoire_check(args)
        if args.command == 'basic-strikes-check':
            return basic_strikes_check(args)
        if args.command == 'locomotion-check':
            return locomotion_check(args)
        if args.command == 'basic-throws-check':
            return basic_throws_check(args)
        if args.command == 'compare':
            if bool(args.native_neutral) != bool(args.reference_neutral):
                raise ValueError('provide both neutral replays for response comparison')
            result = comparison(args)
            print(json.dumps(result, indent=2, allow_nan=False))
            return report_exit(result)
        if args.command == 'arcade':
            rows, controls = arcade_rows(args)
            if args.neutral_out:
                write_trace(args.neutral_out, controls)
        else:
            rows = list(retail_rows(args))
        if args.native_input:
            write_native_input(args.native_input, rows)
        write_trace(args.out, rows)
        print(f'{args.out}: {len(rows)} original actor samples')
        return 0
    except subprocess.CalledProcessError as error:
        parser.exit(3, f'physics_audit: SDL exited with code {error.returncode}\n{error.stderr}')
    except subprocess.TimeoutExpired as error:
        parser.exit(3, f'physics_audit: SDL did not finish its replay in {error.timeout:g} seconds\n')
    except (OSError, ValueError, KeyError, AttributeError, OverflowError, struct.error) as error:
        parser.exit(3, f'physics_audit: {error}\n')


if __name__ == '__main__':
    raise SystemExit(main())
