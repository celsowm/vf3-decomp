#!/usr/bin/env python3
"""Resolve opening face draws to POL slots and export the local title-face track."""

import argparse
from collections import Counter
import hashlib
from pathlib import Path
import struct

from flycast_ram import load_state, locate_ram, read_ram
from title_head_parts import COSTUMES
from title_travel import (
    ACTOR_ORIGINS, CAMERA_TIME, CHECKPOINTS, MODEL_POINTERS, OPENING_HEADS, PAIR_SIZE,
    RETAIL_IMAGE_HASH, RETAIL_LOAD_ADDRESS, TITLE_PAIR_COUNT, TITLE_PAIRS_START,
    read_pair_clock, read_samples,
)


FACE_SELECTORS = tuple(origin - 0x10 + 0x2232 for origin in ACTOR_ORIGINS)
FACE_SLOTS = (1, 2, *range(4, 16))
DRAW_RETURN = 0x0C0B1B5C


def word(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def face_models(data):
    """Normal POL slots point to flags and geometry inline. For linked
    faces, the first word in the slot points to the submitted display node."""
    table = word(data, 0x10)
    return {
        slot: (raw & ~1) if raw & 1 else word(data, raw)
        for slot in FACE_SLOTS if (raw := word(data, table + slot * 4))
    }


def model_lookup(savestates, assets, image, clocks, selectors):
    costumes = {suffix: costume for costume, suffix in COSTUMES.items()}
    models = {}
    for pair, saved in enumerate(CHECKPOINTS):
        path = savestates / f"vf3_{saved}.state"
        _, ram, _ = locate_ram(load_state(str(path)), image, RETAIL_LOAD_ADDRESS, None)
        table = tuple(ptr & 0x1fffffff for (ptr,) in struct.iter_unpack(
            "<I", read_ram(ram, MODEL_POINTERS, 0x10a4 * 4)))
        counter, = struct.unpack("<H", read_ram(ram, CAMERA_TIME, 2))
        ta = clocks[pair][counter - 2]
        for actor, address in enumerate(FACE_SELECTORS):
            suffix = OPENING_HEADS[pair * 2 + actor]
            costume = costumes[suffix]
            data = (assets / f"MKAO_{suffix}.POL").read_bytes()
            slots = word(data, 0x10)
            eye, = struct.unpack("<H", read_ram(ram, 0x0C0FAA34 + costume * 2, 2))
            base = table[eye] - (word(data, slots + 16 * 4) & ~1)
            eye_zero, = struct.unpack("<H", read_ram(ram, 0x0C0FAA00 + costume * 2, 2))
            if base != table[eye_zero] - (word(data, slots) & ~1):
                raise ValueError(f"{path}: eye models disagree on the package base for {suffix}")
            for slot, node in face_models(data).items():
                try:
                    index = table.index(base + node)
                except ValueError as error:
                    raise ValueError(f"{path}: {suffix} slot {slot} absent from model table") from error
                model = costume, slot
                if models.setdefault(index, model) != model:
                    raise ValueError(f"{path}: ambiguous selector {index:#x}")
            reference, = struct.unpack("<H", read_ram(ram, address, 2))
            if selectors[actor][ta] != reference:
                raise ValueError(f"{path}: actor {actor} face at TA {ta} differs from the trace")
    return models


def verify_draws(path, selectors, models, assets):
    faces = {}
    for costume, suffix in COSTUMES.items():
        data = (assets / f"MKAO_{suffix}.POL").read_bytes()
        head = word(data, word(data, 0x10) + 3 * 4) & ~1
        faces[costume] = {slot: node - head for slot, node in face_models(data).items()}
    rows = [(int(ta), int(selector), int(node, 16), int(caller, 16), int(left), int(right))
            for ta, selector, node, caller, left, right, *_ in
            (line.split() for line in path.read_text().splitlines())]
    nodes = {(ta, selector): node for ta, selector, node, *_ in rows}
    compared = 0
    for ta, selector, node, caller, left, right in rows:
        if caller != DRAW_RETURN:
            continue
        actor = next((i for i in range(2) if selectors[i].get(ta) == selector), None)
        if selector not in models or actor is None:
            raise ValueError(f"{path}: unexpected face draw TA {ta}, selector {selector:#x}")
        costume, slot = models[selector]
        head = nodes.get((ta, (left, right)[actor]))
        if head is None or node - head != faces[costume][slot]:
            raise ValueError(f"{path}: wrong POL node for face draw TA {ta}, actor {actor}")
        compared += 1
    if not compared:
        raise ValueError(f"{path}: no face draws")
    return compared


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--clock", required=True, type=Path)
    parser.add_argument("--actors", required=True, type=Path, nargs=2)
    parser.add_argument("--savestates", required=True, type=Path)
    parser.add_argument("--draws", type=Path, action="append", default=[])
    parser.add_argument("--game-data", type=Path, default=Path("extract/gamedata"))
    parser.add_argument("--output", type=Path, default=Path("build/vf3_assets.vfa.title-face"))
    args = parser.parse_args()

    image = (args.game_data / "1ST_READ.BIN").read_bytes()
    if hashlib.sha256(image).digest() != RETAIL_IMAGE_HASH:
        parser.error("expected MK-51001 V1.002 retail image")
    start = TITLE_PAIRS_START - RETAIL_LOAD_ADDRESS
    durations = [word(image, start + PAIR_SIZE * pair) >> 16 for pair in range(TITLE_PAIR_COUNT)]
    markers, clocks = read_pair_clock(args.clock, durations)
    ticks = [ta for clock in clocks for ta in clock]
    if ticks != list(range(149, 149 + len(ticks))):
        parser.error("the opening camera clock is not contiguous at TA 149")
    selectors = [
        {ta: struct.unpack("<H", sample)[0] for ta, sample in
         read_samples(trace, address, 2, markers, set(ticks)).items()}
        for trace, address in zip(args.actors, FACE_SELECTORS)
    ]
    models = model_lookup(args.savestates, args.game_data, image, clocks, selectors)
    for draws in args.draws:
        print(f"{verify_draws(draws, selectors, models, args.game_data)} face draws verified from {draws}")
    output = bytearray(b"VF3FACE1")
    counts = Counter()
    last_costume = [None, None]
    for ta in ticks:
        for actor in range(2):
            selector = selectors[actor][ta]
            if selector == 0xffff and last_costume[actor] is not None:
                costume, slot = last_costume[actor], 255
            else:
                try:
                    costume, slot = models[selector]
                except KeyError as error:
                    raise ValueError(f"TA {ta}: unknown actor {actor} face {selector:#06x}") from error
            last_costume[actor] = costume
            output.extend((costume, slot))
            counts[costume, slot] += 1
    args.output.write_bytes(output)
    print(f"{len(ticks) * 2} actor samples matched to {len(models)} model selectors")
    for costume in sorted(COSTUMES):
        print(COSTUMES[costume], {slot: count for (owner, slot), count in sorted(counts.items())
                                 if owner == costume})


if __name__ == "__main__":
    main()
