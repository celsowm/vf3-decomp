#!/usr/bin/env python3
"""Resolve reference face-selector writes to costume POL slots.

A fight capture made with

    python tools/flycast_capture.py --state <state> --reference-frame N \
        --reference-write-range 0x0c201216 0x2400 --out <dir>

logs every SH-4 store as ``[vf3write] TA n PC ... addr/size = value``.  The
face selector lives at actor ``+0x2232`` and the game stores a *model index*
there, not a POL slot.  This tool reads the selector timeline out of the
capture, resolves each index through the loaded model table and each
costume's ``MKAO_*.POL`` slot table, and prints one row per change.

Example:
  python tools/fight_face_writes.py extract/analysis/fight_face_writes_probe `
      --state tools/emu/flycast-build/data/vf3_47.state `
      --image extract/exe/1ST_READ.unsc.bin `
      --actor 0x0c1fefe4 --actor 0x0c20138c
"""

from __future__ import annotations

import argparse
import re
import struct
from pathlib import Path

from flycast_ram import load_state, locate_ram, read_ram
from title_head_parts import COSTUMES
from title_travel import MODEL_POINTERS, RETAIL_LOAD_ADDRESS

ACTOR_FACE = 0x2232
FACE_SLOTS = (1, 2, *range(4, 16))
ROW = re.compile(r"\[vf3write\] TA (\d+) PC ([0-9a-f]+) PR ([0-9a-f]+) "
                 r"([0-9a-f]+)/(\d+) = ([0-9a-f]+)")


def model_index_slots(image, ram, assets):
    """Map every model-table index reachable from a costume face slot."""
    table = tuple(pointer & 0x1FFFFFFF for (pointer,) in struct.iter_unpack(
        "<I", read_ram(ram, MODEL_POINTERS, 0x10A4 * 4)))
    lookup = {}
    for costume, suffix in COSTUMES.items():
        pol = (assets / f"MKAO_{suffix}.POL").read_bytes()
        slots = struct.unpack_from("<I", pol, 0x10)[0]
        eye, = struct.unpack("<H", read_ram(ram, 0x0C0FAA34 + costume * 2, 2))
        base = table[eye] - (struct.unpack_from("<I", pol, slots + 16 * 4)[0] & ~1)
        for slot in FACE_SLOTS:
            raw = struct.unpack_from("<I", pol, slots + slot * 4)[0]
            if not raw:
                continue
            node = (raw & ~1) if raw & 1 else struct.unpack_from("<I", pol, raw)[0]
            try:
                index = table.index(base + node)
            except ValueError:
                continue
            lookup.setdefault(index, []).append((costume, suffix, slot))
    return lookup


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path, help="capture directory with run.log")
    parser.add_argument("--state", required=True, type=Path,
                        help="Flycast savestate the capture started from")
    parser.add_argument("--image", required=True, type=Path,
                        help="retail 1ST_READ image the state was loaded with")
    parser.add_argument("--actor", required=True, type=lambda value: int(value, 0),
                        action="append", help="actor base address; repeat for each fighter")
    parser.add_argument("--assets", type=Path, default=Path("extract/gamedata"),
                        help="extracted game data directory (MKAO_*.POL)")
    parser.add_argument("--all", action="store_true",
                        help="print every write instead of only value changes")
    args = parser.parse_args(argv)

    image = args.image.read_bytes()
    _, ram, _ = locate_ram(load_state(str(args.state)), image, RETAIL_LOAD_ADDRESS, None)
    lookup = model_index_slots(image, ram, args.assets)
    faces = {actor + ACTOR_FACE: actor for actor in args.actor}

    last = {}
    writes = 0
    for line in (args.capture / "run.log").read_text(encoding="utf-8", errors="replace").splitlines():
        match = ROW.match(line)
        if not match:
            continue
        ta, pc, pr, address, size, value = match.groups()
        address = int(address, 16)
        actor = faces.get(address) or faces.get(address - 1)
        if actor is None:
            continue
        writes += 1
        width = int(size)
        value = int(value, 16) & ((1 << (width * 8)) - 1)
        if not args.all and last.get(actor) == value:
            continue
        last[actor] = value
        names = lookup.get(value)
        if not names:
            label = f"index 0x{value:04x} (not a face slot)"
        else:
            label = ", ".join(f"{suffix} slot {slot}" for _, suffix, slot in names)
        print(f"TA {int(ta):5d} actor {args.actor.index(actor)} "
              f"PC {pc} PR {pr} index 0x{value:04x} -> {label}")
    print(f"{writes} face-selector writes over {len(args.actor)} actors")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
