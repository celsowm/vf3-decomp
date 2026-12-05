#!/usr/bin/env python3
"""Decode the arena object table and inspect live ST0B platform records."""

import argparse
import json
import struct
from pathlib import Path

from aica_state import load_state
from oracle.entry_patch_builder import build as build_entry_patch
from flycast_ram import DEFAULT_IMAGE_ADDRESS, locate_ram, read_ram


PLATFORM_INIT = 0x8c087cdc
PLATFORM_TICK = 0x0c087e04
PLATFORM_TICK_CAPSULE = PLATFORM_TICK | 0x80000000
PLATFORM_DRAW = 0x0c08814c
MODEL_DRAW = 0x0c0a7662
TERRAIN_HEIGHT = 0x0c068e0e
PLATFORM_END = 0xd4 + 8 * 0xb0
DISC_FILE_TABLE = 0x0c1068ac
DISC_FILE_COUNT = 0x19a
MODEL_TABLE = 0x0c2a1c3c
REGISTER_MODELS = 0x0c0c7900
POL_PROBE_BASE = 0x0c400000


def read_image(image, address, fmt):
    return struct.unpack_from(fmt, image, address - DEFAULT_IMAGE_ADDRESS)


def disc_file(image, index):
    # Both 0x8C0A7F5A and the queued file loader use this filename table.
    if not 0 <= index < DISC_FILE_COUNT:
        raise ValueError(f"invalid retail disc file index {index:#x}")
    pointer, = read_image(image, DISC_FILE_TABLE + index * 4, "<I")
    start = pointer - DEFAULT_IMAGE_ADDRESS
    if not 0 <= start < len(image):
        raise ValueError(f"invalid filename pointer for disc file {index:#x}")
    return image[start:image.index(0, start)].decode("ascii")


def stage_packages(image, stage):
    # 0x8C0C7A74 queues the collision, environment and floor file IDs.
    # 0x8C0C78D0 and 0x8C0C7A00 register their slots in order from the
    # respective base model IDs. The same loops exist in 0x8C0C76C0.
    collision, = read_image(image, 0x0c0eaf20 + stage * 4, "<i")
    packages = {"collision": None if collision < 0 else disc_file(image, collision)}
    for name, table, base_literal in (("environment", 0x0c1108c0, 0x0c0c79b0),
                                     ("floor", 0x0c110840, 0x0c0c7b2a)):
        pol, tex = read_image(image, table + stage * 8, "<2i")
        base, = read_image(image, base_literal, "<H")
        if (pol < 0) != (tex < 0):
            raise ValueError(f"stage {stage:#x} has an incomplete {name} package pair")
        packages[name] = None if pol < 0 else {"pol": disc_file(image, pol),
                                               "tex": disc_file(image, tex),
                                               "file_ids": [hex(pol), hex(tex)],
                                               "model_base": hex(base)}
    return packages


def platform_slots(platforms, package, pol_data):
    from pol_model_inventory import parse_models

    models = {model.slot: model for model in parse_models(pol_data)}
    base = int(package["model_base"], 16)
    for platform in platforms:
        slot = int(platform["model"], 16) - base
        if slot not in models:
            raise ValueError(f"{platform['model']} does not index a tagged model in {package['pol']}")
        model = models[slot]
        yield {"model": platform["model"], "pol_slot": slot,
               "pol_offset": hex(model.start), "meshes": len(model.meshes)}


def pol_slots(data):
    count, table_offset = struct.unpack_from("<H2xI", data, 0x0c)
    slots = struct.unpack_from(f"<{count}I", data, table_offset)
    if not slots:
        raise ValueError("the POL has no model slots")
    return table_offset, slots


def live_environment(ram, stage, package, pol_data):
    def word(address):
        return struct.unpack("<I", read_ram(ram, address, 4))[0]

    scene = 0x0c29b864
    if word(scene + 0x1c) & 15 != stage:
        raise ValueError("the capture does not belong to the requested stage")
    pol_base = word(scene + 0x16c)
    if not pol_base:
        raise ValueError("the capture has no loaded environment package")
    table_offset, slots = pol_slots(pol_data)
    if read_ram(ram, pol_base + 4, 12) != pol_data[4:16]:
        raise ValueError("the live POL header does not match the environment package on disc")
    if word(pol_base + 0x10) != pol_base + table_offset:
        raise ValueError("the live POL slot table has not been relocated")
    start_id = int(package["model_base"], 16)
    for slot, raw in enumerate(slots):
        if raw & 1:
            model = start_id + slot
            pointer = pol_base + (raw & ~1)
            if word(MODEL_TABLE + model * 4) != pointer:
                raise ValueError(f"live model {model:#x} does not resolve to POL slot {slot}")
            yield {"model": hex(model), "pol_slot": slot, "pointer": hex(pointer)}


def make_registration_fixture(image, package, pol_data):
    table_offset, slots = pol_slots(pol_data)
    base = POL_PROBE_BASE
    model_base = int(package["model_base"], 16)
    register_helper, = read_image(image, 0x0c0c79ec, "<I")
    memory = {base + 0x0c: struct.unpack_from("<I", pol_data, 0x0c)[0],
              base + 0x10: base + table_offset}
    # The preceding retail relocation loop clears the slot-pointer tag and
    # copies it to bit 0 in the model header. Seed those inputs directly so
    # this specimen exercises registration without PVR uploads.
    for slot, raw in enumerate(slots):
        if not raw & 1:
            raise ValueError(f"expected a tagged ST0B model in slot {slot}")
        pointer = base + (raw & ~1)
        flags, = struct.unpack_from("<I", pol_data, (raw & ~1) + 4)
        memory[base + table_offset + slot * 4] = pointer
        memory[pointer + 4] = flags | 1
        memory[MODEL_TABLE + (model_base + slot) * 4] = 0
    return build_entry_patch({
        "trigger_pc": 0x8c0b0524, "target_pc": REGISTER_MODELS,
        "variants": [{"target_pc": REGISTER_MODELS, "memory": memory,
                      "registers": {"r8": register_helper, "r10": model_base, "r12": base}}],
    })


def validate_registration(directory, package, pol_data):
    from mt_pose_capture_compare import load_case

    entry = REGISTER_MODELS | 0x80000000
    _, registers, before, after, windows = load_case(directory, entry, 1)
    model_base, base = registers[10], registers[12]
    if model_base != int(package["model_base"], 16) or base != POL_PROBE_BASE:
        raise ValueError("the registration capture has unexpected entry registers")
    _, slots = pol_slots(pol_data)
    for slot, raw in enumerate(slots):
        address = MODEL_TABLE + (model_base + slot) * 4
        empty, = captured_field(before, windows, address, "<I")
        pointer, = captured_field(after, windows, address, "<I")
        if empty or pointer != base + (raw & ~1):
            raise ValueError(f"model {model_base + slot:#x} did not register POL slot {slot}")
    return len(slots)


def stage_objects(image, stage):
    # 0x8C08B4DE walks zero-terminated ID lists. 0x8C08B430 looks
    # up (ID - 1) in the callback table and advances by the record size.
    cursor = 0x0c0f7454 - DEFAULT_IMAGE_ADDRESS
    for _ in range(stage):
        cursor = image.index(0, cursor) + 1
    memory_offset = 0xe0
    for object_id in image[cursor:image.index(0, cursor)]:
        dispatch = 0x0c0f71d0 + 28 * (object_id - 1)
        release, init, reset, tick, draw, size, flags = read_image(image, dispatch, "<6IH")
        yield {"id": object_id, "offset": hex(memory_offset), "size": size,
               "flags": hex(flags), "callbacks": {"release": hex(release), "init": hex(init),
               "reset": hex(reset), "tick": hex(tick), "draw": hex(draw)}}
        memory_offset += size


def initial_platforms(image):
    for index in range(8):
        x, y, z, width, depth, param90, param94, model = read_image(
            image, 0x0c0f5f88 + 32 * index, "<7fH")
        yield {"model": hex(model), "origin": [x, y, z], "size_xz": [width, depth],
               "words_at_90_and_94": [param90, param94]}


def platform_records(platform_object, field):
    for index in range(8):
        record = platform_object + 0xd4 + 0xb0 * index
        yield {"region": hex(record), "model": hex(field(record + 0xac, "<H")[0]),
               "origin": field(record + 0xa0, "<3f"), "size_xz": field(record + 0x98, "<2f"),
               "matrix": field(record, "<16f"), "second_matrix": field(record + 0x40, "<16f")}


def live_platforms(ram):
    def field(address, fmt):
        return struct.unpack(fmt, read_ram(ram, address, struct.calcsize(fmt)))

    stage_object, = field(0x0c29bbc8, "<I")
    if field(stage_object + 0x10, "<B")[0] & 15 != 11:
        raise ValueError("the loaded arena object does not belong to ST0B")
    platform_object, = field(stage_object + 0x94, "<I")
    return list(platform_records(platform_object, field))


def captured_field(shadow, windows, address, fmt):
    from mt_pose_capture_compare import read_ram as read_window

    data = read_window(shadow, windows, address, struct.calcsize(fmt))
    if data is None:
        raise ValueError(f"the capture did not include {address:#010x}")
    return struct.unpack(fmt, data)


def captured_platforms(shadow, windows, platform_object):
    return list(platform_records(platform_object,
                                 lambda address, fmt: captured_field(shadow, windows, address, fmt)))


def updated_platforms(directory):
    from mt_pose_capture_compare import load_case

    case_path = directory / f"f_{PLATFORM_TICK_CAPSULE:08x}.cases"
    case_count = len(case_path.read_text().splitlines())
    entry_pcs = case_path.with_suffix(".entrypc.bin").read_bytes()
    if not case_count or entry_pcs != struct.pack("<I", PLATFORM_TICK) * case_count:
        raise ValueError("expected captures at the ST0B dispatcher table's execution address")
    for case_number in range(1, case_count + 1):
        _, registers, before, after, windows = load_case(directory, PLATFORM_TICK_CAPSULE, case_number)
        phase = [captured_field(shadow, windows, registers[4] + 0xd0, "<i")[0]
                 for shadow in (before, after)]
        step, = captured_field(before, windows, registers[4] + 0xcc, "<i")
        previous = captured_platforms(before, windows, registers[4])
        current = captured_platforms(after, windows, registers[4])
        if phase[1] != phase[0] + step or not all(
                a["model"] == b["model"] and a["matrix"] != b["matrix"] and
                a["second_matrix"] != b["second_matrix"] for a, b in zip(previous, current)):
            raise ValueError(f"case {case_number} did not update all eight platform regions")
        yield {"case": case_number, "phase": phase, "before": previous, "after": current}


def make_tick_fixture(directory, ram):
    from mt_pose_capture_compare import load_case, read_ram as read_window

    _, registers, _, after, windows = load_case(directory, PLATFORM_INIT, 1)
    address = registers[4] & 0x1fffffff
    data = read_window(after, windows, address + 0xc0, PLATFORM_END - 0xc0)
    if data is None:
        raise ValueError("the constructor capture did not include the complete platform records")

    def word(field):
        return struct.unpack("<I", read_ram(ram, field, 4))[0]

    stage = word(0x0c29bbc8) & 0x1fffffff
    if not 0x0c010000 <= stage <= 0x0cffff68:
        raise ValueError("the seed state has no live stage object")
    memory = {address + 0xc0 + 4 * i: value
              for i, (value,) in enumerate(struct.iter_unpack("<I", data))}
    # The platform tick skips its work if either of these scene bits is set.
    memory[0x0c29bcc0] = word(0x0c29bcc0) & ~0x80001
    memory[stage + 0x94] = address
    return build_entry_patch({
        "trigger_pc": 0x8c0b0524, "target_pc": PLATFORM_TICK,
        "variants": [
            {"target_pc": PLATFORM_TICK, "registers": {"r4": address, "pr": 0x0c0b0528},
             "memory": {**memory, address + 0xd0: phase}}
            for phase in (memory[address + 0xd0], 100)
        ],
    })


def make_draw_fixture(directory):
    from mt_pose_capture_compare import load_case, read_ram as read_window

    _, registers, _, after, windows = load_case(directory, PLATFORM_TICK_CAPSULE, 1)
    base = registers[4] & 0x1fffffff
    records = read_window(after, windows, base + 0xd4, PLATFORM_END - 0xd4)
    if records is None:
        raise ValueError("the tick capture does not contain the platform regions")
    memory = {base + 0xd4 + i * 4: word
              for i, (word,) in enumerate(struct.iter_unpack("<I", records))}
    # Isolate the draw callback's model IDs and XF matrices. Empty descriptors
    # return after capturing the arguments at 0x0C0A7662, before any TA writes.
    for record in captured_platforms(after, windows, base):
        memory[MODEL_TABLE + int(record["model"], 16) * 4] = 0
    return build_entry_patch({
        "trigger_pc": 0x8c0b0524, "target_pc": PLATFORM_DRAW,
        "variants": [{"target_pc": PLATFORM_DRAW, "memory": memory,
                      "registers": {"r4": base, "pr": 0x0c0b0528}}],
    })


def export_draw_inputs(tick_cases, draw_cases, out):
    from mt_pose_capture_compare import load_case

    tick = next(updated_platforms(tick_cases))
    entry = MODEL_DRAW | 0x80000000
    xfin = (draw_cases / f"f_{entry:08x}.xfin.bin").read_bytes()
    expected_count = len(tick["after"])
    if len(xfin) != expected_count * 64:
        raise ValueError("the draw capture must include all eight XF banks")
    entries = (draw_cases / f"f_{entry:08x}.entrypc.bin").read_bytes()
    if entries != struct.pack("<I", MODEL_DRAW) * expected_count:
        raise ValueError("unexpected retail draw entry address")
    output = bytearray()
    for index, (record, draw_matrix) in enumerate(zip(tick["after"], struct.iter_unpack("<16I", xfin))):
        _, registers, _, _, _ = load_case(draw_cases, entry, index + 1)
        model = registers[4]
        if model != int(record["model"], 16):
            raise ValueError(f"draw dispatched model {model:#x} in region {index}")
        region = struct.pack("<16f", *record["matrix"])
        expected = list(struct.unpack("<16I", region))
        expected[14] ^= 0x80000000
        if tuple(expected) != draw_matrix:
            raise ValueError(f"model {model:#x} retail draw matrix differs")
        output.extend(struct.pack("<I", model) + region + struct.pack("<16I", *draw_matrix))
    out.write_bytes(output)


def make_height_fixture(tick_cases, state, cli, out):
    from mt_pose_capture_compare import load_case, read_ram as read_window

    # The retail loader takes its height grid from CLI header word 1.
    grid_offset, = struct.unpack_from("<I", cli, 4)
    grid = struct.unpack_from("<16384I", cli, grid_offset)
    grid_base = 0x0c410000
    owner, = struct.unpack("<I", read_ram(state, 0x0c29bbc8, 4))
    scene, = struct.unpack("<I", read_ram(state, 0x0c29b880, 4))
    variants = []
    for case in updated_platforms(tick_cases):
        _, registers, _, after, windows = load_case(tick_cases, PLATFORM_TICK_CAPSULE, case["case"])
        base = registers[4] & 0x1fffffff
        records = read_window(after, windows, base + 0xd4, PLATFORM_END - 0xd4)
        if records is None:
            raise ValueError("the tick capture does not contain the platform regions")
        common = {base + 0xd4 + i * 4: value
                  for i, (value,) in enumerate(struct.iter_unpack("<I", records))}
        common.update({(owner & 0x1fffffff) + 0x94: base,
                       0x0c29b880: (scene & ~15) | 11, 0x0c1b9610: grid_base})
        points = [(p["origin"][0], p["origin"][2]) for p in case["after"]]
        first = case["after"][0]
        x, _, z = first["origin"]
        edge = x + first["size_xz"][0] * 0.5
        points.extend(((x + 0.25, z + 0.25), (edge, z), (edge + 0.02, z), (12.5, -12.5)))
        for x, z in points:
            ix, iz = [int(5 * max(-12.0, min(12.0, axis)) + 64) for axis in (x, z)]
            # Include the neighboring cells in case guest rounding changes
            # the integer grid coordinate at an exact boundary.
            cells = {}
            for row in range(max(0, iz - 1), min(128, iz + 3)):
                for col in range(max(0, ix - 1), min(128, ix + 3)):
                    i = row * 128 + col
                    cells[grid_base + i * 4] = grid[i]
            fr4, fr5 = struct.unpack("<2I", struct.pack("<2f", x, z))
            # The draw-time trigger can have FPSCR.SZ set. Terrain calls
            # use single-width memory transfers (FPSCR from the tick cases).
            variants.append({"target_pc": TERRAIN_HEIGHT,
                             "memory": {**common, **cells},
                             "registers": {"fpscr": 0x240001, "fr4": fr4, "fr5": fr5,
                                           "pr": 0x0c04a3c6}})
    out.write_text(build_entry_patch({"trigger_pc": 0x8c04a3c2, "target_pc": TERRAIN_HEIGHT,
                                     "variants": variants}), encoding="ascii")


def export_height_inputs(directory, out):
    from mt_pose_capture_compare import load_case

    entry = TERRAIN_HEIGHT | 0x80000000
    cases = (directory / f"f_{entry:08x}.cases").read_text().splitlines()
    entry_pcs = (directory / f"f_{entry:08x}.entrypc.bin").read_bytes()
    if len(cases) != 24 or entry_pcs != struct.pack("<I", TERRAIN_HEIGHT) * len(cases):
        raise ValueError("expected all 24 retail ST0B height queries")
    output = bytearray()
    for index in range(1, len(cases) + 1):
        fields, _, before, _, windows = load_case(directory, entry, index)
        if int(fields[18], 16) != 0x240001:
            raise ValueError(f"case {index} does not use the terrain call's FPSCR")
        owner, = captured_field(before, windows, 0x0c29bbc8, "<I")
        obj, = captured_field(before, windows, owner + 0x94, "<I")
        # FR4, FR5 at entry and FR0 at exit. Keep exact float words.
        output.extend(struct.pack("<3I", *(int(fields[i], 16) for i in (25, 26, 58))))
        for record in captured_platforms(before, windows, obj):
            output.extend(struct.pack("<21f", *record["matrix"], *record["origin"], *record["size_xz"]))
    out.write_bytes(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", type=Path, default=Path("extract/exe/1ST_READ.unsc.bin"))
    parser.add_argument("--stage", type=lambda value: int(value, 16), default=11)
    parser.add_argument("--gamedata", type=Path, help="validate ST0B slots against the extracted POL")
    parser.add_argument("--loader-state", type=Path, help="verify environment model registration in Flycast RAM")
    captures = parser.add_mutually_exclusive_group()
    captures.add_argument("--state", type=Path, help="read the active ST0B platform object from a Flycast state")
    captures.add_argument("--init-cases", type=Path, help="compare a Flycast constructor replay with the image")
    captures.add_argument("--tick-fixture", nargs=3, type=Path, metavar=("INIT_CASES", "SEED_STATE", "OUT"),
                          help="seed a platform tick from captured constructor output")
    captures.add_argument("--tick-cases", type=Path, help="report before/after platform transforms")
    captures.add_argument("--registration-fixture", type=Path, help="seed the retail ST0B model registration loop")
    captures.add_argument("--registration-cases", type=Path, help="verify captured ST0B model table writes")
    captures.add_argument("--draw-fixture", nargs=2, type=Path, metavar=("TICK_CASES", "OUT"),
                          help="seed the ST0B draw callback using captured tick output")
    captures.add_argument("--draw-inputs", nargs=3, type=Path, metavar=("TICK_CASES", "DRAW_CASES", "OUT"),
                          help="compare retail draw matrices and export SDL replay inputs")
    captures.add_argument("--height-fixture", nargs=4, type=Path,
                          metavar=("TICK_CASES", "SEED_STATE", "CLI", "OUT"),
                          help="probe the retail terrain lookup from captured ST0B platform transforms")
    captures.add_argument("--height-inputs", nargs=2, type=Path, metavar=("HEIGHT_CASES", "OUT"),
                          help="export captured ST0B terrain queries and expected heights")
    args = parser.parse_args()
    if not 0 <= args.stage <= 15 or (args.stage != 11 and
                                     any((args.state, args.init_cases, args.tick_fixture,
                                          args.tick_cases, args.draw_fixture, args.draw_inputs,
                                          args.height_fixture, args.height_inputs))):
        parser.error("--stage must be 0 through 0f, and platform captures require 0b")
    if args.loader_state and not args.gamedata:
        parser.error("--loader-state requires --gamedata")
    if (args.registration_fixture or args.registration_cases) and (args.stage != 11 or not args.gamedata):
        parser.error("registration captures require --stage 0b and --gamedata")
    try:
        image = args.image.read_bytes()
        if args.height_inputs:
            export_height_inputs(*args.height_inputs)
            return
        if args.height_fixture:
            directory, state, cli, out = args.height_fixture
            _, ram, _ = locate_ram(load_state(str(state)), image, DEFAULT_IMAGE_ADDRESS, None)
            make_height_fixture(directory, ram, cli.read_bytes(), out)
            return
        if args.draw_fixture:
            directory, out = args.draw_fixture
            out.write_text(make_draw_fixture(directory), encoding="ascii")
            return
        if args.draw_inputs:
            export_draw_inputs(*args.draw_inputs)
            return
        if args.tick_fixture:
            directory, state, out = args.tick_fixture
            _, ram, _ = locate_ram(load_state(str(state)), image, DEFAULT_IMAGE_ADDRESS, None)
            out.write_text(make_tick_fixture(directory, ram), encoding="ascii")
            return
        packages = stage_packages(image, args.stage)
        result = {"stage": f"ST{args.stage:02X}", "packages": packages,
                  "objects": list(stage_objects(image, args.stage))}
        if args.gamedata and (args.stage == 11 or args.loader_state):
            environment = packages["environment"]
            if environment is None:
                raise ValueError("this stage does not have an environment package")
            pol_data = (args.gamedata / environment["pol"]).read_bytes()
            if args.registration_fixture:
                fixture = make_registration_fixture(image, environment, pol_data)
                args.registration_fixture.write_text(fixture, encoding="ascii")
                return
        if args.stage == 11:
            result["platforms"] = list(initial_platforms(image))
            if args.gamedata:
                result["platform_slots"] = list(platform_slots(result["platforms"], environment, pol_data))
        if args.loader_state:
            _, ram, _ = locate_ram(load_state(str(args.loader_state)), image, DEFAULT_IMAGE_ADDRESS, None)
            result["live_environment"] = list(live_environment(ram, args.stage, environment, pol_data))
        if args.registration_cases:
            result["registered_slots"] = validate_registration(args.registration_cases, environment, pol_data)
        if args.state:
            _, ram, _ = locate_ram(load_state(str(args.state)), image, DEFAULT_IMAGE_ADDRESS, None)
            result["live_platforms"] = live_platforms(ram)
        if args.init_cases:
            from mt_pose_capture_compare import load_case

            _, registers, _, after, windows = load_case(args.init_cases, PLATFORM_INIT, 1)
            captured = captured_platforms(after, windows, registers[4])
            identity = tuple(float(i % 5 == 0) for i in range(16))
            for expected, observed in zip(result["platforms"], captured):
                translated = identity[:12] + tuple(expected["origin"]) + identity[-1:]
                if (expected["model"] != observed["model"] or
                    expected["origin"] != list(observed["origin"]) or
                    expected["size_xz"] != list(observed["size_xz"]) or
                    translated != observed["matrix"] or identity != observed["second_matrix"]):
                    raise ValueError(f"platform constructor differs for model {expected['model']}")
            result["initialized_platforms"] = captured
        if args.tick_cases:
            result["platform_ticks"] = list(updated_platforms(args.tick_cases))
        print(json.dumps(result, indent=2, allow_nan=False))
    except (ValueError, OSError, struct.error) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
