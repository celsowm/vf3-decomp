#!/usr/bin/env python3
"""Build the local opening position, yaw and gaze sidecar from aligned cold Flycast traces."""

import argparse
import hashlib
import math
import os
from pathlib import Path
import re
import struct
import tempfile

from flycast_ram import load_state, locate_ram, read_ram
from pack_assets import RETAIL_IMAGE_HASH, RETAIL_LOAD_ADDRESS, TITLE_PAIR_COUNT, TITLE_PAIRS_START
from pol_model_inventory import tagged_spans
from state_ram import entry_ram


WRITE = re.compile(
    r"\[vf3write\] TA (\d+) PC ([0-9a-f]+) PR ([0-9a-f]+) ([0-9a-f]+)/(\d+) = ([0-9a-f]+)"
)
MARKER = re.compile(r"\[vf3title\] TA (\d+) cycle (\d+) state (\d+) next \d+ sub (\d+)")
ACTOR_ORIGINS = (0x0C1FEFF4, 0x0C20139C)
ACTOR_YAWS = tuple(origin + 0x0E for origin in ACTOR_ORIGINS)
EYE_TURNS = (0x0C201028, 0x0C2033D0)
EYE_WRITES = (0x0C08DFCA, 0x0C08DFD0, 0x0C08DFD6, 0x0C08DFDC, 0x0C08DFE2, 0x0C08DFEC)
EYE_SELECTORS = (0x0C0FAA00, 0x0C0FAA34)
MODEL_POINTERS = 0x0C2A1C3C
OPENING_HEADS = ("AKI", "WO2", "LAU", "SA2", "AIK", "KA2", "JAC", "SU2", "RIK", "PA2", "TOU", "JE2")
EYE_SAMPLE = struct.Struct("<4HH")
NEXT_PAIR = 0x0C21BE58
CAMERA_TIME = 0x0C21B4BE
PAIR_SIZE = 28
VECTOR = struct.Struct("<3f")
POSE_CHANNELS = struct.Struct("<63f")
POSE_OFFSETS = struct.Struct("<15f")
POSE_CORRECTIONS = (0x22E4, 0x22E8, 0x22EA)
HAND_TURNS = (0x2130, 0x21E4)
HAND_BYTES = 50
POSE_BYTES = 8 + POSE_CHANNELS.size + POSE_OFFSETS.size + 2 * len(POSE_CORRECTIONS) + 2 * HAND_BYTES
POSE_CAPTURE_HEADER = struct.Struct("<IQ")
POSE_CAPTURE_ACTOR = VECTOR.size + 2 + POSE_BYTES
POSE_CONTEXT_BYTES = 16
CHECKPOINTS = (5, 10, 12, 15, 18, 22)


def read_trace(path, first, length):
    """Keep writes to the requested byte span and the title clock markers."""
    markers, writes = {}, {}
    with path.open(encoding="utf-8", errors="replace") as log:
        for line in log:
            if match := MARKER.search(line):
                ta, cycle, scene, substate = map(int, match.groups())
                if ta in markers:
                    raise ValueError(f"{path}: duplicate TA marker {ta}")
                markers[ta] = cycle, scene, substate
            elif match := WRITE.search(line):
                ta = int(match[1])
                pc, caller, address = (int(field, 16) for field in match.groups()[1:4])
                size, bits = int(match[5]), int(match[6], 16)
                if address < first + length and address + size > first:
                    writes.setdefault(ta, []).append((pc, caller, address, size, bits))
    return markers, writes


def read_pair_clock(path, durations):
    markers, writes = read_trace(path, CAMERA_TIME, NEXT_PAIR + 4 - CAMERA_TIME)
    end = min((ta for ta, (_, scene, substate) in markers.items() if (scene, substate) == (3, 6)),
              default=None)
    if end is None:
        raise ValueError("clock trace did not reach the end of the opening")
    clocks = [[] for _ in durations]
    pair = None
    for ta, frame in sorted(writes.items()):
        if ta >= end:
            break
        if ta + 1 not in markers:
            continue
        for pc, caller, address, size, bits in frame:
            if (pc, address, size) == (0x0C066E9C, NEXT_PAIR, 4):
                pair, remainder = divmod(bits - TITLE_PAIRS_START, PAIR_SIZE)
                if remainder or not 1 <= pair <= len(durations):
                    raise ValueError(f"TA {ta}: unexpected next-pair pointer 0x{bits:08x}")
                pair -= 1
            if (pc, caller, address, size) == (0x0C06869C, 0x0C066F74, CAMERA_TIME, 2):
                if pair is None:
                    raise ValueError(f"TA {ta}: camera update before pair installation")
                # The draw uses the camera time evaluated by this call. Its
                # store advances the counter to the following step.
                if bits != len(clocks[pair]) + 2:
                    raise ValueError(f"TA {ta}: unexpected camera counter {bits} for pair {pair + 1}")
                clocks[pair].append(ta)
    for pair, (clock, duration) in enumerate(zip(clocks, durations), 1):
        if len(clock) != duration + 1:
            raise ValueError(f"pair {pair}: expected {duration + 1} camera updates, found {len(clock)}")
    return markers, clocks


def read_samples(path, start, length, markers, wanted, trace=None):
    actor_markers, writes = trace if trace is not None else read_trace(path, start, length)
    samples, values = {}, bytearray(length)
    initialized = 0
    for ta in range(min(writes, default=0), max(wanted) + 1):
        for _, _, address, size, bits in writes.get(ta, ()):
            raw = bits.to_bytes(size, "little")
            for offset, value in enumerate(raw, address - start):
                if 0 <= offset < length:
                    values[offset] = value
                    initialized |= 1 << offset
        if ta not in wanted:
            continue
        if any(actor_markers.get(index) != markers[index] for index in (ta, ta + 1)):
            raise ValueError(f"{path}: trace is out of sync at TA {ta}")
        if initialized != (1 << length) - 1:
            raise ValueError(f"{path}: uninitialized sample at TA {ta}")
        samples[ta] = bytes(values)
    if samples.keys() != wanted:
        raise ValueError(f"{path}: missing tracked samples")
    return samples


def read_actor(path, origin, markers, wanted):
    positions = read_samples(path, origin, VECTOR.size, markers, wanted)
    for ta, sample in positions.items():
        if not all(map(math.isfinite, VECTOR.unpack(sample))):
            raise ValueError(f"{path}: invalid world origin at TA {ta}")
    return positions


def read_eyes(path, address, markers, wanted):
    eye_markers, writes = read_trace(path, address, 12)
    eyes = {}
    turns = (0, 0, 0, 0)
    for ta in sorted(wanted):
        if any(eye_markers.get(index) != markers[index] for index in (ta, ta + 1)):
            raise ValueError(f"{path}: eye trace is out of sync at TA {ta}")
        words = {}
        for pc, _, target, size, bits in writes.get(ta, ()):
            if pc in EYE_WRITES and size == 2 and address <= target < address + 12:
                if target != address + EYE_WRITES.index(pc) * 2 or target in words:
                    raise ValueError(f"{path}: unexpected eye write at TA {ta}, {target:#x}")
                words[target] = bits
        if words:
            if len(words) != len(EYE_WRITES):
                raise ValueError(f"{path}: incomplete eye turns at TA {ta}: {len(words)} of 6")
            turns = tuple(words[address + offset] for offset in (4, 6, 8, 10))
        eyes[ta] = EYE_SAMPLE.pack(*turns, bool(words))
    return eyes


def read_poses(pose_logs, channel_logs, aim_logs, markers, clock):
    wanted = set(clock)
    tracks = []
    for origin, pose_log, channel_log, aim_log in zip(ACTOR_ORIGINS, pose_logs, channel_logs, aim_logs):
        base = origin - 0x10
        trace = read_trace(pose_log, base, 0x50)
        flags = read_samples(pose_log, base, 4, markers, wanted, trace)
        motion = read_samples(pose_log, base + 0x3c, 4, markers, wanted, trace)
        channels = read_samples(channel_log, base + 0x1d04, POSE_CHANNELS.size, markers, wanted)
        aim = read_trace(aim_log, base + 0x208c, 0x260)
        offsets = read_samples(aim_log, base + 0x208c, POSE_OFFSETS.size, markers, wanted, aim)
        corrections = [read_samples(aim_log, base + offset, 2, markers, wanted, aim)
                       for offset in POSE_CORRECTIONS]
        hands = [read_samples(aim_log, base + offset, HAND_BYTES, markers, wanted, aim)
                 for offset in HAND_TURNS]
        poses = {}
        for ta in clock:
            if not all(map(math.isfinite, (*POSE_CHANNELS.unpack(channels[ta]),
                                           *POSE_OFFSETS.unpack(offsets[ta])))):
                raise ValueError(f"invalid motion channels or pose offsets at TA {ta}")
            poses[ta] = (flags[ta] + motion[ta] + channels[ta] + offsets[ta] +
                         b"".join(track[ta] for track in (*corrections, *hands)))
        tracks.append(poses)
    return tracks


def read_pose_capture(path, markers, clocks, actors, yaws):
    rows = range(len(ACTOR_ORIGINS))
    poses = [{} for _ in rows]
    headings = [{} for _ in rows]
    wanted = {ta for clock in clocks for ta in clock}
    stride = POSE_CAPTURE_HEADER.size + len(rows) * POSE_CAPTURE_ACTOR
    with path.open('rb') as stream:
        for ta in sorted(wanted):
            stream.seek(ta * stride)
            row = stream.read(stride)
            if len(row) != stride:
                raise ValueError(f"{path}: missing pose sample at TA {ta}")
            if POSE_CAPTURE_HEADER.unpack_from(row) != (ta, markers[ta + 1][0]):
                raise ValueError(f"{path}: pose capture is out of sync at TA {ta}")
            for actor in rows:
                start = POSE_CAPTURE_HEADER.size + actor * POSE_CAPTURE_ACTOR
                pos = row[start:start + VECTOR.size]
                yaw = row[start + VECTOR.size:start + VECTOR.size + 2]
                pose = row[start + VECTOR.size + 2:start + POSE_CAPTURE_ACTOR]
                if pos != actors[actor][ta] or (yaws and ta in yaws[actor] and yaw != yaws[actor][ta]):
                    raise ValueError(f"{path}: actor {actor} position or yaw mismatch at TA {ta}")
                if not all(map(math.isfinite, struct.unpack_from("<78f", pose, 8))):
                    raise ValueError(f"{path}: non-finite actor {actor} pose at TA {ta}")
                poses[actor][ta], headings[actor][ta] = pose, yaw
    return poses, headings


def verify_draw_checkpoint(path, ta, actors, yaws, poses):
    ram = entry_ram(path)
    for actor, origin in enumerate(ACTOR_ORIGINS):
        base = origin - 0x10
        pose = poses[actor][ta]
        fields = [(0x00, pose[:4]), (0x10, actors[actor][ta]),
                  (0x1e, yaws[actor][ta]), (0x3c, pose[4:8])]
        index = 8
        for offset, size in ((0x1d04, POSE_CHANNELS.size), (0x208c, POSE_OFFSETS.size),
                             *((offset, 2) for offset in POSE_CORRECTIONS)):
            fields.append((offset, pose[index:index + size]))
            index += size
        # The entry hook is before 0x0c091e40, which updates the angles for
        # this draw. At entry the hand still holds the previous draw's turns.
        previous = poses[actor].get(ta - 1)
        if previous is not None:
            for offset in HAND_TURNS:
                fields.append((offset, previous[index:index + HAND_BYTES]))
                index += HAND_BYTES
        for offset, sample in fields:
            if sample != read_ram(ram, base + offset, len(sample)):
                raise ValueError(f"{path}: actor {actor} field +{offset:#x} differs at TA {ta}")
    print(f"TA {ta}: both recorded poses match the independent draw checkpoint bit for bit.")


def read_pose_context(path, markers, clock):
    stride = POSE_CAPTURE_HEADER.size + 2 * POSE_CONTEXT_BYTES
    rows = []
    with path.open('rb') as stream:
        for ta in clock:
            stream.seek(ta * stride)
            row = stream.read(stride)
            if len(row) != stride or POSE_CAPTURE_HEADER.unpack_from(row) != (ta, markers[ta + 1][0]):
                raise ValueError(f"{path}: pose context is missing or out of sync at TA {ta}")
            rows.append(row[POSE_CAPTURE_HEADER.size:])
    return rows


def verify_eye_slots(ram, costume, path):
    _, _, aliases = tagged_spans(path.read_bytes())
    bases = []
    for selector_table, slot in zip(EYE_SELECTORS, (0, 16)):
        selector, = struct.unpack("<H", read_ram(ram, selector_table + costume * 2, 2))
        pointer, = struct.unpack("<I", read_ram(ram, MODEL_POINTERS + selector * 4, 4))
        start = next((offset for offset, slots in aliases.items() if slot in slots), None)
        if start is None or not pointer:
            raise ValueError(f"{path}: missing retail eye model for slot {slot}")
        bases.append((pointer & 0x1FFFFFFF) - start)
    if bases[0] != bases[1]:
        raise ValueError(f"{path}: live eye selectors resolve to different POL bases")


def verify_checkpoints(directory, game_data, image, clocks, actors, eyes, yaws):
    for pair, (slot, clock) in enumerate(zip(CHECKPOINTS, clocks)):
        path = directory / f"vf3_{slot}.state"
        _, ram, _ = locate_ram(load_state(str(path)), image, RETAIL_LOAD_ADDRESS, None)
        counter, = struct.unpack("<H", read_ram(ram, CAMERA_TIME, 2))
        if not 2 <= counter <= len(clock) + 1:
            raise ValueError(f"{path}: camera counter {counter} is outside the recorded pair")
        ta = clock[counter - 2]
        for origin, actor in zip(ACTOR_ORIGINS, actors):
            if actor[ta] != read_ram(ram, origin, VECTOR.size):
                raise ValueError(f"{path}: actor origin at 0x{origin:08x} differs at TA {ta}")
        for address, yaw in zip(ACTOR_YAWS, yaws):
            if ta in yaw and yaw[ta] != read_ram(ram, address, 2):
                raise ValueError(f"{path}: actor yaw at 0x{address:08x} differs at TA {ta}")
        for actor, (address, eye) in enumerate(zip(EYE_TURNS, eyes)):
            if eye[ta][:8] != read_ram(ram, address + 4, 8):
                raise ValueError(f"{path}: eye turns at 0x{address:08x} differ at TA {ta}")
            if game_data:
                costume = read_ram(ram, ACTOR_ORIGINS[actor] + 0x50, 1)[0]
                head = OPENING_HEADS[pair * 2 + actor]
                verify_eye_slots(ram, costume, game_data / f"MKAO_{head}.POL")
    print("All 12 origins match the six independent Flycast savestates bit for bit.")
    if eyes:
        print("All 24 pairs of eye turns match the six independent Flycast savestates bit for bit.")
        if game_data:
            print("Both retail eye selectors resolve to slots 0 and 16 of all 12 opening heads.")
    if yaws:
        print("Actor yaw matches the independent savestates for the covered pairs.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", type=Path, default=Path("extract/exe/1ST_READ.unsc.bin"))
    parser.add_argument("--clock", type=Path, required=True)
    parser.add_argument("--actor0", type=Path, required=True)
    parser.add_argument("--actor1", type=Path, required=True)
    parser.add_argument("--eyes", type=Path, nargs=2, metavar=("ACTOR0_LOG", "ACTOR1_LOG"),
                        help="add the recorded Y and Z turns for both eyes of each actor")
    parser.add_argument("--yaw", type=Path, nargs=2, metavar=("ACTOR0_LOG", "ACTOR1_LOG"),
                        help="add the recorded actor heading for the opening pairs covered by these logs")
    parser.add_argument("--yaw-pairs", type=int,
                        help="require this many consecutive pairs from --yaw (default: all complete pairs)")
    parser.add_argument("--pose", type=Path, nargs=6, metavar="LOG",
                        help="add the first pairing from both actors' state, channel and aim logs, in that order")
    parser.add_argument("--pose-capture", type=Path, help="add every pair from a compact retail capture")
    parser.add_argument("--pose-context", type=Path, help="add support flags, basis turns and facing results")
    parser.add_argument("--pose-check", nargs=2, action="append", default=[], metavar=("TA", "STATE"),
                        help="verify both recorded poses against a separate draw-entry checkpoint")
    parser.add_argument("--savestates", type=Path,
                        help="also verify one independent savestate per opening pair")
    parser.add_argument("--game-data", type=Path,
                        help="with --eyes and --savestates, verify eye model selectors against the POL files")
    parser.add_argument("--output", type=Path, default=Path("build/vf3_assets.vfa.title-travel"))
    args = parser.parse_args()
    try:
        if args.output.resolve() in {path.resolve() for path in
                                     (args.image, args.clock, args.actor0, args.actor1,
                                      *(args.eyes or ()), *(args.yaw or ()), *(args.pose or ()),
                                      *(Path(path) for _, path in args.pose_check),
                                      *(path for path in (args.pose_capture, args.pose_context) if path))}:
            raise ValueError("output would overwrite a capture input")
        if args.yaw_pairs is not None and (not args.yaw or not 1 <= args.yaw_pairs <= TITLE_PAIR_COUNT):
            raise ValueError("--yaw-pairs requires --yaw and a count within the opening")
        if (args.pose and not args.yaw) or (args.pose_check and not (args.pose or args.pose_capture)):
            raise ValueError("--pose requires --yaw and --pose-check requires pose data")
        if args.pose_context and not args.pose_capture:
            raise ValueError("--pose-context requires --pose-capture")
        image = args.image.read_bytes()
        if hashlib.sha256(image).digest() != RETAIL_IMAGE_HASH:
            raise ValueError("expected the MK-51001 V1.002 identity image")
        start = TITLE_PAIRS_START - RETAIL_LOAD_ADDRESS
        durations = [struct.unpack_from("<I", image, start + PAIR_SIZE * pair)[0] >> 16
                     for pair in range(TITLE_PAIR_COUNT)]
        markers, clocks = read_pair_clock(args.clock, durations)
        wanted = {ta for clock in clocks for ta in clock}
        actors = [read_actor(path, origin, markers, wanted)
                  for path, origin in zip((args.actor0, args.actor1), ACTOR_ORIGINS)]
        eyes = [read_eyes(path, address, markers, wanted)
                for path, address in zip(args.eyes or (), EYE_TURNS)]
        yaw_pairs, yaw_clock, yaws = 0, [], []
        if args.yaw:
            yaw_traces = [read_trace(path, address, 2) for path, address in zip(args.yaw, ACTOR_YAWS)]
            last_marker = min(max(trace_markers, default=-1) for trace_markers, _ in yaw_traces)
            yaw_pairs = args.yaw_pairs or sum(clock[-1] < last_marker for clock in clocks)
            if not yaw_pairs or clocks[yaw_pairs - 1][-1] >= last_marker:
                raise ValueError("yaw logs do not reach the end of the requested pair coverage")
            yaw_clock = [ta for clock in clocks[:yaw_pairs] for ta in clock]
            yaw_wanted = set(yaw_clock)
            yaws = [read_samples(path, address, 2, markers, yaw_wanted, trace)
                    for path, address, trace in zip(args.yaw, ACTOR_YAWS, yaw_traces)]
        poses = read_poses(args.pose[:2], args.pose[2:4], args.pose[4:], markers, clocks[0]) if args.pose else []
        pose_clock = clocks[0] if poses else []
        if args.pose_capture:
            captured, yaws = read_pose_capture(args.pose_capture, markers, clocks, actors, yaws)
            if poses and any(captured[actor][ta] != poses[actor][ta]
                             for actor in range(len(poses)) for ta in pose_clock):
                raise ValueError("compact capture differs from the first pair's write traces")
            poses = captured
            pose_clock = yaw_clock = [ta for clock in clocks for ta in clock]
            yaw_pairs = len(clocks)
        if args.savestates:
            verify_checkpoints(args.savestates, args.game_data, image, clocks, actors, eyes, yaws)
        for ta, path in args.pose_check:
            ta = int(ta, 0)
            if ta not in pose_clock:
                raise ValueError(f"TA {ta} is outside the pose capture")
            verify_draw_checkpoint(Path(path), ta, actors, yaws, poses)
        context = read_pose_context(args.pose_context, markers, pose_clock) if args.pose_context else []
        args.output.parent.mkdir(parents=True, exist_ok=True)
        temporary = None
        try:
            with tempfile.NamedTemporaryFile(dir=args.output.parent, delete=False) as output:
                temporary = Path(output.name)
                version = (b"VF3TRVL6" if context else b"VF3TRVL5" if args.pose_capture else
                           b"VF3TRVL4" if poses else b"VF3TRVL3" if yaws else
                           b"VF3TRVL2" if eyes else b"VF3TRVL1")
                output.write(struct.pack("<8sI", version, len(clocks)))
                output.write(struct.pack(f"<{len(clocks)}I", *(len(clock) for clock in clocks)))
                if yaws:
                    output.write(struct.pack("<I", (int(bool(eyes)) << 31) | len(yaw_clock)))
                if args.pose_capture:
                    output.write(struct.pack("<I", len(pose_clock)))
                for clock in clocks:
                    for ta in clock:
                        for actor in actors:
                            output.write(actor[ta])
                for clock in clocks:
                    for ta in clock:
                        for eye in eyes:
                            output.write(eye[ta])
                for ta in yaw_clock:
                    for yaw in yaws:
                        output.write(yaw[ta])
                if poses:
                    for ta in pose_clock:
                        for actor in poses:
                            output.write(actor[ta])
                output.writelines(context)
            os.replace(temporary, args.output)
        finally:
            if temporary:
                temporary.unlink(missing_ok=True)
        for pair, clock in enumerate(clocks, 1):
            distances = []
            for actor in actors:
                points = [VECTOR.unpack(actor[ta]) for ta in clock]
                distances.append(sum(math.dist(a, b) for a, b in zip(points, points[1:])))
            print(f"pair {pair}: {len(clock)} steps (TA {clock[0]}..{clock[-1]}), "
                  f"travel {distances[0]:.3f} / {distances[1]:.3f} world units")
        if eyes:
            draws = sum(sample[8] for eye in eyes for sample in eye.values())
            print(f"Recorded {draws} eye submissions across both actors and all six pairs.")
        if yaws:
            print(f"Recorded both actor headings for {len(yaw_clock)} updates over {yaw_pairs} pair(s).")
        if poses:
            print(f"Recorded both actor poses for {len(pose_clock)} updates.")
    except (OSError, ValueError) as error:
        parser.error(str(error))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
