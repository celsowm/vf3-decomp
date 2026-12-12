#!/usr/bin/env python3
"""Inspect title actor and camera records backed by the original executable image."""

import argparse
from pathlib import Path
import re
import struct

from flycast_ram import ADDRESS_MASK, DEFAULT_IMAGE_ADDRESS, load_state, locate_ram, read_ram
from mt_motion_find import SCENE_STATUS, TITLE_ACTOR_POINTERS
from pack_assets import TITLE_PAIRS_START, TITLE_PAIR_COUNT, TITLE_PLACEMENT_END, TITLE_PLACEMENT_START
from state_ram import entry_ram


COMMAND_CURSOR = 0x2020
COMMAND_DELAY = 0x2030
ACTOR_RECORD = struct.Struct("<III")
CAMERA_POINTER = 0x0C29BBA4
CAMERA_CURSOR = 0x938
CAMERA_RECORD = struct.Struct("<6fHBB")
NEXT_PAIR = 0x9A0
PAIR_RECORD = struct.Struct("<7I")
PLACEMENT_RECORD = struct.Struct("<BBHI3fI")
DIRECT_EYE_STORE = re.compile(
    r"\[vf3write\] TA (\d+) PC (0c06870a|0c06870e|0c068712) PR [0-9a-f]+ ([0-9a-f]+)/4 = ([0-9a-f]+)"
)


def verified_records(ram, image, address, size, label):
    image_offset = address - DEFAULT_IMAGE_ADDRESS
    if image_offset < 0 or image_offset + size > len(image):
        raise ValueError(f"{label} command range is outside the executable image")
    records = read_ram(ram, address, size)
    if records != image[image_offset:image_offset + size]:
        raise ValueError(f"{label} command range differs between RAM and the executable image")
    return records


def inspect_actor(ram, image, index, actor, count):
    cursor, = struct.unpack("<I", read_ram(ram, actor + COMMAND_CURSOR, 4))
    remaining, = struct.unpack("<h", read_ram(ram, actor + COMMAND_DELAY, 2))
    address = (cursor & ADDRESS_MASK) - 8
    print(f"actor={index} pointer=0x{actor:08x} cursor=0x{cursor:08x} delay_remaining={remaining}")
    records = verified_records(ram, image, address, count * ACTOR_RECORD.size, f"actor {index}")
    for row, (command, delay, operand) in enumerate(ACTOR_RECORD.iter_unpack(records)):
        print(f"  0x{address + row * ACTOR_RECORD.size:08x} command=0x{command:08x} "
              f"delay_word=0x{delay:08x} operand=0x{operand:08x}")


def coordinates(values):
    return ",".join(f"{value:.6f}" for value in values)


def verify_eye_stores(path, camera, address, records):
    stores = []
    words = {}
    active_ta = None
    with path.open(encoding="utf-8", errors="replace") as stream:
        for line in stream:
            match = DIRECT_EYE_STORE.search(line)
            if match:
                offset = int(match[3], 16) - (camera & ADDRESS_MASK) - 16
                if offset in (0, 4, 8):
                    ta = int(match[1])
                    if (words and ta != active_ta) or offset in words:
                        raise ValueError(f"incomplete camera position at TA {active_ta}")
                    active_ta = ta
                    words[offset] = int(match[4], 16)
                    if len(words) == 3:
                        stores.append((ta, struct.pack("<3I", words[0], words[4], words[8])))
                        words.clear()
    if words:
        raise ValueError(f"incomplete camera position at TA {active_ta}")
    if not stores:
        raise ValueError("no direct camera position writes in the supplied log")
    rows = {}
    for offset in range(0, len(records), CAMERA_RECORD.size):
        if records[offset + 26] == 0:
            rows.setdefault(records[offset:offset + 12], []).append(address + offset)
    for ta, position in stores:
        candidates = rows.get(position, [])
        if not candidates:
            raise ValueError(f"TA {ta} has no matching mode-0 position in the selected records")
        print(f"TA={ta} eye_words_match=" + ",".join(f"0x{value:08x}" for value in candidates))


def inspect_camera(ram, image, count, write_log):
    camera, = struct.unpack("<I", read_ram(ram, CAMERA_POINTER, 4))
    cursor, = struct.unpack("<I", read_ram(ram, camera + CAMERA_CURSOR, 4))
    counter, = struct.unpack("<H", read_ram(ram, camera + 6, 2))
    address = cursor & ADDRESS_MASK
    live_eye = struct.unpack("<3f", read_ram(ram, camera + 16, 12))
    live_target = struct.unpack("<3f", read_ram(ram, camera + 0x87c, 12))
    print(f"camera=0x{camera:08x} cursor=0x{cursor:08x} counter={counter}")
    print(f"live eye={coordinates(live_eye)} target={coordinates(live_target)}")
    records = verified_records(ram, image, address, count * CAMERA_RECORD.size, "camera")
    for row, fields in enumerate(CAMERA_RECORD.iter_unpack(records)):
        time, mode, extra = fields[6:]
        print(f"  0x{address + row * CAMERA_RECORD.size:08x} eye={coordinates(fields[:3])} "
              f"target={coordinates(fields[3:6])} time={time} mode={mode} byte27=0x{extra:02x}")
    if write_log:
        verify_eye_stores(write_log, camera, address, records)


def inspect_pair(ram, image):
    status, = struct.unpack("<I", read_ram(ram, SCENE_STATUS, 4))
    if (status & 0xff) != 3 or (status >> 24) != 5:
        raise ValueError("pair inspection requires an opening substate-5 checkpoint")
    camera, = struct.unpack("<I", read_ram(ram, CAMERA_POINTER, 4))
    next_pair, = struct.unpack("<I", read_ram(ram, camera + NEXT_PAIR, 4))
    address = (next_pair & ADDRESS_MASK) - PAIR_RECORD.size
    words = PAIR_RECORD.unpack(verified_records(ram, image, address, PAIR_RECORD.size, "pair"))
    actor0, actor1 = struct.unpack("<2I", read_ram(ram, TITLE_ACTOR_POINTERS, 8))
    print(f"pair=0x{address:08x} next=0x{next_pair:08x}")
    for label, field, start, stride in (
        ("actor0", actor0 + COMMAND_CURSOR, words[3], ACTOR_RECORD.size),
        ("actor1", actor1 + COMMAND_CURSOR, words[4], ACTOR_RECORD.size),
        ("camera", camera + CAMERA_CURSOR, words[5], CAMERA_RECORD.size),
    ):
        cursor, = struct.unpack("<I", read_ram(ram, field, 4))
        offset = (cursor & ADDRESS_MASK) - (start & ADDRESS_MASK)
        if offset < 0 or offset % stride:
            raise ValueError(f"{label} cursor is not a record stride from the pair's stored pointer")
        print(f"{label} start=0x{start:08x} cursor=0x{cursor:08x} offset={offset}")


def inspect_placements(image, ram=None):
    table_size = TITLE_PAIR_COUNT * PAIR_RECORD.size
    start = TITLE_PAIRS_START - DEFAULT_IMAGE_ADDRESS
    table = image[start:start + table_size]
    if len(table) != table_size:
        raise ValueError("opening pair descriptors are outside the image")
    if ram is not None:
        verified_records(ram, image, TITLE_PAIRS_START, table_size, "opening pair descriptors")
    pairs = list(PAIR_RECORD.iter_unpack(table))
    starts = [address for pair in pairs for address in pair[1:3]]
    if starts[0] != TITLE_PLACEMENT_START:
        raise ValueError("unexpected start of opening placements")
    ends = starts[1:] + [TITLE_PLACEMENT_END]
    for index, (address, end) in enumerate(zip(starts, ends)):
        pair, actor = divmod(index, 2)
        size = end - address
        if size <= 0 or size % PLACEMENT_RECORD.size or end > TITLE_PLACEMENT_END:
            raise ValueError(f"invalid placement bounds for pair {pair + 1}, actor {actor}")
        offset = address - DEFAULT_IMAGE_ADDRESS
        records = (image[offset:offset + size] if ram is None else
                   verified_records(ram, image, address, size, "opening placements"))
        print(f"pair={pair + 1} actor={actor} start=0x{address:08x} records={size // PLACEMENT_RECORD.size}")
        for row, (slot, costume, yaw, delay, x, y, z, motion) in enumerate(PLACEMENT_RECORD.iter_unpack(records)):
            if slot != actor:
                raise ValueError(f"unexpected slot {slot} for pair {pair + 1}, actor {actor}")
            print(f"  0x{address + row * PLACEMENT_RECORD.size:08x} costume={costume} yaw=0x{yaw:04x} "
                  f"delay_word={delay} position={coordinates((x, y, z))} motion_request=0x{motion:08x}")


def inspect_cast(ram, image):
    actors = struct.unpack("<2I", read_ram(ram, TITLE_ACTOR_POINTERS, 8))
    for index, actor in enumerate(actors):
        kind, = read_ram(ram, actor + 0x61, 1)
        motion_pointer, = struct.unpack("<I", read_ram(ram, actor + 0x58, 4))
        motion_pointer &= ADDRESS_MASK
        idle, = struct.unpack("<H", verified_records(ram, image, motion_pointer, 2, "initial motion"))
        bones = read_ram(ram, actor + 0xc0, 0xc0)
        bone_offset = image.find(bones)
        if bone_offset < 0:
            raise ValueError(f"actor {index} joint dimensions differ from the image")
        kind_address = 0x0c10d3c4 + kind * 0x6c
        verified_records(ram, image, kind_address, 0x6c, "pose kind")
        print(f"actor={index} kind={kind} descriptor={motion_pointer:#010x} "
              f"idle={idle:#05x} bones={bone_offset + DEFAULT_IMAGE_ADDRESS:#010x} "
              f"pose_kind={kind_address:#010x}")
        for side, chain in enumerate((0x20c8, 0x217c)):
            geometry, start, end = struct.unpack("<3I", read_ram(ram, actor + chain + 0xa8, 12))
            geometry &= ADDRESS_MASK
            start &= ADDRESS_MASK
            end &= ADDRESS_MASK
            verified_records(ram, image, geometry, 100, "hand geometry")
            verified_records(ram, image, start, 52, "first hand pose endpoint")
            verified_records(ram, image, end, 52, "second hand pose endpoint")
            print(f"  hand={side} geometry={geometry:#010x} pose_endpoints={start:#010x},{end:#010x}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("state", type=Path, nargs="?")
    parser.add_argument("--savestate", action="store_true", help="read a Flycast saved game state")
    parser.add_argument("--image", type=Path, default=Path("extract/exe/1ST_READ.unsc.bin"))
    view = parser.add_mutually_exclusive_group()
    view.add_argument("--camera", action="store_true", help="inspect the camera stream rather than the actors")
    view.add_argument("--pair", action="store_true", help="verify the active opening pair and its stream pointers")
    view.add_argument("--placements", action="store_true", help="inspect every pair's actor placements from the image")
    view.add_argument("--cast", action="store_true", help="verify the active actors' rig data and initial MT IDs")
    parser.add_argument("--camera-writes", type=Path,
                        help="verify direct mode-0 camera position writes against the selected records")
    parser.add_argument("--records", type=int, default=5,
                        help="number of raw records from the current cursor, including the current record")
    args = parser.parse_args()
    if not 1 <= args.records <= 64:
        parser.error("record count must be in 1..64")
    if args.camera_writes and not args.camera:
        parser.error("--camera-writes requires --camera")
    if args.state is None and (not args.placements or args.savestate):
        parser.error("a state is required unless inspecting placements from the image alone")
    try:
        image = args.image.read_bytes()
        if args.state is None:
            ram = None
        elif args.savestate:
            _, ram, _ = locate_ram(load_state(str(args.state)), image, DEFAULT_IMAGE_ADDRESS, None)
        else:
            ram = entry_ram(args.state)
        if args.placements:
            inspect_placements(image, ram)
        elif args.camera:
            inspect_camera(ram, image, args.records, args.camera_writes)
        elif args.pair:
            inspect_pair(ram, image)
        elif args.cast:
            inspect_cast(ram, image)
        else:
            actors = struct.unpack("<II", read_ram(ram, TITLE_ACTOR_POINTERS, 8))
            for index, actor in enumerate(actors):
                inspect_actor(ram, image, index, actor, args.records)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
