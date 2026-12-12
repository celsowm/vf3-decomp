#!/usr/bin/env python3
"""Find one-based runtime motion IDs in extracted MT*.BIN pairing packs.

Each runtime motion ID selects three consecutive slots from the 8,880-entry
table. This scanner reports the three source offsets together so incomplete
rows are visible. It identifies where a row exists, not what the row means.

Example:
  python tools/mt_motion_find.py 0x69f 0x41a --assets extract/gamedata
"""

from __future__ import annotations

import argparse
from pathlib import Path
import re
import struct
import subprocess
import sys

from flycast_ram import DEFAULT_IMAGE_ADDRESS, load_state, locate_ram, read_ram
from mtmap import SLOT_BYTES, parse as parse_slots
from state_ram import RAM_BASE, entry_ram

MAX_MOTION_ID = 8880 // 3
TITLE_ACTOR_POINTERS = 0x0C29BB94
ACTIVE_MT_POINTER = 0x0C29B9F8
SCENE_STATUS = 0x0C29B86C
STAGE_ID = 0x0C29B880
TITLE_MOTION_STORE = re.compile(
    r"\[vf3write\] TA (\d+) PC 0c0ad2be PR ([0-9a-f]+) (0c1ff020|0c2013c8)/2 = ([0-9a-f]+)"
)


def integer(text: str) -> int:
    try:
        return int(text, 0)
    except ValueError as exc:
        raise argparse.ArgumentTypeError(f"invalid integer: {text}") from exc


def asset_files(root: Path) -> list[Path]:
    if root.is_file():
        return [root]
    if root.is_dir():
        return sorted(root.glob("MT*.BIN"))
    raise FileNotFoundError(f"asset path does not exist: {root}")


def title_motion_rows(ram: bytes) -> list[tuple[int, int]]:
    """Read the two actor slots of a MK-51001 V1.002 demo checkpoint."""
    status, countdown = struct.unpack_from("<Ii", ram, SCENE_STATUS - RAM_BASE)
    stage = ram[STAGE_ID - RAM_BASE]
    print(f"scene={status & 0xff} substate={status >> 24} countdown={countdown} stage=0x{stage:02x}")
    actors = struct.unpack_from("<2I", ram, TITLE_ACTOR_POINTERS - RAM_BASE)
    motions = []
    for index, actor in enumerate(actors):
        offset = (actor & 0x1fffffff) - RAM_BASE
        if not 0 <= offset <= len(ram) - 0x1a02:
            raise ValueError(f"title actor slot {index} has invalid pointer 0x{actor:08x}")
        motion, = struct.unpack_from("<H", ram, offset + 0x3c)
        cycle, = struct.unpack_from("<H", ram, offset + 0x1a00)
        if not 1 <= motion <= MAX_MOTION_ID:
            raise ValueError(f"title actor slot {index} has no active MT row (0x{motion:x})")
        print(f"title actor={index} ptr=0x{actor:08x} motion=0x{motion:x} cycle={cycle}")
        motions.append((motion, cycle))
    return motions


def matching_motion_packs(ram: bytes, paths: list[Path]) -> list[Path]:
    pointer, = struct.unpack_from("<I", ram, ACTIVE_MT_POINTER - RAM_BASE)
    header = read_ram(ram, pointer, SLOT_BYTES)
    matches = []
    for path in paths:
        with path.open("rb") as stream:
            if stream.read(SLOT_BYTES) == header:
                matches.append(path)
    if not matches:
        raise ValueError(f"MT table at 0x{pointer:08x} does not match a supplied pairing pack")
    return matches


def motion_store_ids(path: Path, first: int, last: int | None) -> list[int]:
    ids = []
    with path.open(encoding="utf-8", errors="replace") as stream:
        for line in stream:
            match = TITLE_MOTION_STORE.search(line)
            if not match:
                continue
            ta = int(match[1])
            if ta < first or (last is not None and ta > last):
                continue
            motion = int(match[4], 16)
            if not 1 <= motion <= MAX_MOTION_ID:
                continue
            print(f"TA={ta} actor_motion=0x{match[3]} motion=0x{motion:x} caller=0x{match[2]}")
            ids.append(motion)
    if not ids:
        raise ValueError("no title actor motion writes in the selected TA range")
    return ids


def find_motion_rows(paths: list[Path], motion_ids: list[int]) -> tuple[list[str], list[str]]:
    output: list[str] = []
    errors: list[str] = []
    found: set[int] = set()
    for path in paths:
        try:
            offsets = {slot: offset for slot, offset, _size in parse_slots(path)}
        except (OSError, ValueError) as exc:
            errors.append(f"{path}: {exc}")
            continue
        for motion_id in motion_ids:
            first_slot = (motion_id - 1) * 3
            row = [offsets.get(first_slot + part) for part in range(3)]
            if not any(value is not None for value in row):
                continue
            found.add(motion_id)
            state = "complete" if all(value is not None for value in row) else "partial"
            rendered = ",".join("-" if value is None else f"0x{value:06x}" for value in row)
            output.append(
                f"motion=0x{motion_id:x} asset={path.name} state={state} offsets={rendered}"
            )
    for motion_id in motion_ids:
        if motion_id not in found:
            output.append(f"motion=0x{motion_id:x} state=absent packs={len(paths)}")
    return output, errors


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("motion_ids", nargs="*", type=integer,
                        help=f"one-based runtime motion IDs (1..{MAX_MOTION_ID})")
    parser.add_argument("--title-state", type=Path,
                        help="read both actors' motion IDs from an active MK-51001 V1.002 title checkpoint")
    parser.add_argument("--title-image", type=Path,
                        help="loaded executable image for locating RAM when --title-state is a Flycast savestate")
    parser.add_argument("--native-vfa", type=Path,
                        help="check that the native MT evaluator can sample both title motion rows")
    parser.add_argument("--native-dump", type=Path, default=Path("build/vf3mtmotiondump.exe"),
                        help="native MT evaluator executable for --native-vfa")
    parser.add_argument("--title-motion-log", type=Path,
                        help="find motion IDs in actor writes from a MK-51001 V1.002 title capture")
    parser.add_argument("--first-ta", type=int, default=0, help="first TA index for --title-motion-log")
    parser.add_argument("--last-ta", type=int, help="last TA index for --title-motion-log")
    parser.add_argument("--assets", type=Path, default=Path("extract/gamedata"),
                        help="an extracted asset directory or one MT file")
    args = parser.parse_args(argv)
    if sum(map(bool, (args.motion_ids, args.title_state, args.title_motion_log))) != 1:
        parser.error("supply motion IDs, --title-state, or --title-motion-log")
    if args.title_image and not args.title_state:
        parser.error("--title-image requires --title-state")
    if args.native_vfa and not args.title_state:
        parser.error("--native-vfa requires --title-state")
    if (args.first_ta or args.last_ta is not None) and not args.title_motion_log:
        parser.error("TA bounds require --title-motion-log")
    if args.first_ta < 0 or (args.last_ta is not None and args.last_ta < args.first_ta):
        parser.error("invalid TA range")
    invalid = [value for value in args.motion_ids if not 1 <= value <= MAX_MOTION_ID]
    if invalid:
        parser.error(f"motion IDs must be in 1..{MAX_MOTION_ID}: " +
                     ", ".join(hex(value) for value in invalid))
    try:
        paths = asset_files(args.assets)
        motion_ids = args.motion_ids
        if args.title_state:
            if args.title_image:
                _, ram, _ = locate_ram(load_state(str(args.title_state)), args.title_image.read_bytes(),
                                       DEFAULT_IMAGE_ADDRESS, None)
            else:
                ram = entry_ram(args.title_state)
            paths = matching_motion_packs(ram, paths)
            motions = title_motion_rows(ram)
            motion_ids = [motion for motion, _cycle in motions]
            if args.native_vfa:
                if len(paths) != 1:
                    raise ValueError("native evaluation needs a unique MT pack for the captured table")
                asset = paths[0].name
                for motion, cycle in motions:
                    command = [str(args.native_dump), str(args.native_vfa), asset,
                               hex(motion), str(cycle), "1", "1"]
                    result = subprocess.run(command, capture_output=True, text=True)
                    if result.returncode:
                        error = result.stderr.strip()
                        raise ValueError(f"native evaluation failed for {asset} motion {motion:#x}: {error}")
                    print(f"native frame 1 sampled: {asset} motion={motion:#x} cycle={cycle}")
        elif args.title_motion_log:
            motion_ids = motion_store_ids(args.title_motion_log, args.first_ta, args.last_ta)
    except (OSError, ValueError) as exc:
        print(f"mt_motion_find: {exc}", file=sys.stderr)
        return 1
    if not paths:
        print(f"mt_motion_find: no MT*.BIN files in {args.assets}", file=sys.stderr)
        return 1
    rows, errors = find_motion_rows(paths, list(dict.fromkeys(motion_ids)))
    for row in rows:
        print(row)
    for error in errors:
        print(f"mt_motion_find: {error}", file=sys.stderr)
    return 1 if errors else 0


if __name__ == "__main__":
    raise SystemExit(main())
