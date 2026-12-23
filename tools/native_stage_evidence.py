"""Compare the arena presentation constants in vf3port with the retail image."""

import argparse
from math import atan, sin, tau
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
from contextlib import contextmanager

from flycast_camera_state import sky_tiles
from pol_model_inventory import tagged_spans
from stage_objects import disc_file, initial_platforms, read_image, stage_objects, stage_packages
from state_ram import entry_ram, entry_registers

ST05_MAX_LEAVES = 400


def check(actual, expected, label):
    if actual != expected:
        raise ValueError(f"{label}: got {actual!r}, expected {expected!r}")


def check_st0b_water_capture(directory, assets, exe):
    checkpoint = directory / "reference_state.bin"
    pc, registers = entry_registers(checkpoint)
    check(pc, 0x0c088dbe, "ST0B water draw entry")
    ram = entry_ram(checkpoint)
    water = registers[4] & 0xffffff
    phase, hold = struct.unpack_from("<BB", ram, water + 2)
    fast, slow = struct.unpack_from("<HH", ram, water + 12)
    ticks = [tick for tick in range(1, 769)
             if (tick * 0x400 & 0xffff) == fast and (tick * 0x100 & 0xffff) == slow
             and ((tick + 2) // 3 & 31) == phase and (3 - tick % 3) % 3 == hold]
    if len(ticks) != 1:
        raise ValueError("could not resolve the ST0B update phase from captured RAM")

    _, _, aliases = tagged_spans((assets / "ST0B_E.POL").read_bytes())
    offsets = {slot: offset for offset, slots in aliases.items() for slot in slots}
    frames, bases = {}, set()
    with (directory / "reference_draws.txt").open() as stream:
        for line in stream:
            frame, model, address, caller, _, _, *words = line.split()
            if caller not in {"0c088e2e", "0c088e6e", "0c0a7766", "0c088ea4"}:
                continue
            slot = int(model) - 0xf20
            bases.add(int(address, 16) - offsets[slot])
            matrix = struct.unpack(">16f", bytes.fromhex("".join(words)))
            frames.setdefault(int(frame), []).append((slot, matrix))
    check(len(bases), 1, "ST0B water POL relocation")
    ordered = sorted(frames)
    check(ordered, list(range(ordered[0], ordered[-1] + 1)), "ST0B consecutive water frames")
    with tempfile.TemporaryDirectory() as temp:
        replay = Path(temp) / "st0b-water.txt"
        with replay.open("w") as target:
            print(ticks[0], len(ordered), file=target)
            for frame in ordered:
                check(len(frames[frame]), 42, f"ST0B water draws at TA {frame}")
                for slot, matrix in frames[frame]:
                    print(slot, *matrix, file=target)
        subprocess.run([str(exe.resolve()), "--st0b-water", str(replay)], check=True)


def check_st05_leaves_capture(directory, assets, exe, archive):
    checkpoint = directory / "reference_state.bin"
    pc, registers = entry_registers(checkpoint)
    check(pc, 0x0c08886a, "ST05 leaf draw entry")
    ram = entry_ram(checkpoint)
    leaf_object = registers[4] & 0xffffff
    actors = struct.unpack_from("<2I", ram, 0x29bb94)
    kinds = [ram[(pointer & 0xffffff) + 0x60] for pointer in actors]
    count, = struct.unpack_from("<I", ram, leaf_object + 40)
    _, _, aliases = tagged_spans((assets / "ST05_E.POL").read_bytes())
    offsets = {slot: offset for offset, slots in aliases.items() for slot in slots}
    first_frame, draws, bases = None, [], set()
    with (directory / "reference_draws.txt").open() as stream:
        for line in stream:
            frame, model, address, caller, _, _, *words = line.split()
            if caller not in {"0c0888be", "0c0888e8"}:
                continue
            if first_frame is None:
                first_frame = frame
            if frame != first_frame:
                break
            slot = int(model) - 0xf20
            bases.add(int(address, 16) - offsets[slot])
            draws.append((slot, struct.unpack(">16f", bytes.fromhex("".join(words)))))
    check(len(bases), 1, "ST05 leaf POL relocation")
    check(len(draws), count, "ST05 draw count")
    resting = [index for index in range(count) if ram[leaf_object + 512 + 36 * index + 35] & 2]
    with tempfile.TemporaryDirectory() as temp:
        replay = Path(temp) / "st05-leaves.txt"
        with replay.open("w") as target:
            print(*kinds, count, len(resting), file=target)
            for index in resting:
                slot, matrix = draws[index]
                print(index, slot, *matrix, file=target)
        subprocess.run([str(exe.resolve()), "--st05-leaves", str(replay), str(archive.resolve())], check=True)


def summarize_st05_leaf_series(directory, first_ta, ta_step, entry_pc=0x0c088868):
    checkpoints = sorted(directory.glob("reference_state.bin.[0-9][0-9][0-9][0-9][0-9][0-9]"))
    checkpoints += sorted(directory.glob("reference_state.bin.[0-9][0-9][0-9][0-9][0-9][0-9].zst"))
    checkpoints.sort()
    if not checkpoints and (directory / "reference_state.bin").is_file():
        checkpoints = [directory / "reference_state.bin"]
    if not checkpoints:
        raise ValueError(f"no ST05 leaf checkpoints in {directory}")
    draws = {}
    draw_path = directory / "reference_draws.txt"
    if draw_path.is_file():
        for line in draw_path.read_text().splitlines():
            fields = line.split()
            if len(fields) < 6 or fields[3] not in {"0c0888be", "0c0888e8"}:
                continue
            ta = int(fields[0])
            callers = draws.setdefault(ta, {"0c0888be": 0, "0c0888e8": 0})
            callers[fields[3]] += 1

    for index, path in enumerate(checkpoints):
        with raw_state_checkpoint(path) as checkpoint:
            pc, registers = entry_registers(checkpoint)
            check(pc, entry_pc + 2, f"ST05 leaf entry in {path.name}")
            ram = entry_ram(checkpoint)
        leaf_object = registers[4] & 0x00ffffff
        count, = struct.unpack_from("<I", ram, leaf_object + 40)
        if not 0 < count <= ST05_MAX_LEAVES:
            raise ValueError(f"{path}: invalid ST05 leaf count {count}")
        frame, = struct.unpack_from("<I", ram, 0x1fd7c8)
        flags = [ram[leaf_object + 512 + 36 * leaf + 35] for leaf in range(count)]
        histogram = {flag: flags.count(flag) for flag in sorted(set(flags))}
        moving = []
        for leaf, flag in enumerate(flags):
            if flag & 2:
                continue
            record = leaf_object + 512 + 36 * leaf
            position = struct.unpack_from("<3f", ram, record)
            pose = (ram[record + 32], ram[record + 33])
            moving.append((leaf, tuple(round(value, 7) for value in position), pose, flag))
        ta = first_ta + index * ta_step
        print(f"TA {ta}: game_frame={frame}, count={count}, flags={histogram}, "
              f"draws={draws.get(ta, {})}, moving={moving}")


def summarize_st05_leaf_checkpoint(path):
    pc, registers = entry_registers(path)
    if pc not in (0x0c0884d2, 0x0c0885c6, 0x0c08886a, 0x0c088842, 0x0c088844):
        raise ValueError(f"ST05 leaf update/activation entry: got 0x{pc:08x}")
    ram = entry_ram(path)
    leaf_object = (registers[13] if pc == 0x0c0885c6 else registers[4]) & 0x00ffffff
    count, = struct.unpack_from("<I", ram, leaf_object + 40)
    if not 0 < count <= ST05_MAX_LEAVES:
        raise ValueError(f"{path}: invalid ST05 leaf count {count}")

    def record(address):
        values = struct.unpack_from("<8f4B", ram, address)
        return (tuple(round(value, 7) for value in values[:3]),
                tuple(round(value, 7) for value in values[3:6]),
                tuple(round(value, 7) for value in values[6:8]), tuple(values[8:]))

    print(f"entry=0x{pc:08x} object=0x{leaf_object | 0x0c000000:08x} "
          f"toggle={ram[leaf_object]} cooldown={ram[leaf_object + 1]} "
          f"seed={struct.unpack_from('<I', ram, leaf_object + 4)[0]} count={count}")
    print(f"manager floats +0x008..+0x024: "
          f"{tuple(round(v, 7) for v in struct.unpack_from('<8f', ram, leaf_object + 8))}")
    print(f"activation registers r4-r7: "
          f"{tuple(hex(registers[i]) for i in range(4, 8))}; "
          f"r15={registers[15]:#010x}")
    for slot in (0x100, 0x124):
        print(f"query +0x{slot:03x}: {record(leaf_object + slot)}")

    for actor_slot in (0x10, 0x14):
        actor, = struct.unpack_from("<I", ram, 0x29bb84 + actor_slot)
        actor_offset = actor & 0x00ffffff
        if not actor or actor_offset + 0x5f0 + 12 > len(ram):
            print(f"actor pointer +0x{actor_slot:02x}: {actor:#010x} (outside captured RAM)")
            continue
        anchors = [struct.unpack_from("<3f", ram, actor_offset + off)
                   for off in (0x530, 0x5f0, 0x1f0)]
        print(f"actor +0x{actor_slot:02x}=0x{actor:08x} anchors="
              f"{[tuple(round(v, 7) for v in row) for row in anchors]}")

    for index in range(count):
        address = leaf_object + 0x200 + 36 * index
        if ram[address + 35] == 2 and index >= 3:
            continue
        print(f"leaf {index}: {record(address)}")


@contextmanager
def raw_state_checkpoint(path):
    if path.suffix != ".zst":
        yield path
        return
    zstd = shutil.which("zstd") or r"C:\msys64\ucrt64\bin\zstd.exe"
    with tempfile.TemporaryDirectory(prefix="vf3_st05_state_") as directory:
        raw = Path(directory) / "reference_state.bin"
        subprocess.run([zstd, "-q", "-d", "-f", str(path), "-o", str(raw)], check=True)
        yield raw


def compare_st05_leaf_checkpoints(before_path, after_path):
    with raw_state_checkpoint(before_path) as before_file, raw_state_checkpoint(after_path) as after_file:
        before_pc, before_regs = entry_registers(before_file)
        after_pc, after_regs = entry_registers(after_file)
        if before_pc not in (0x0c088842, 0x0c088844):
            raise ValueError(f"ST05 pre-update checkpoint has unexpected PC 0x{before_pc:08x}")
        if after_pc not in (0x0c088842, 0x0c088844, 0x0c08886a):
            raise ValueError(f"ST05 post-update checkpoint has unexpected PC 0x{after_pc:08x}")
        before, after = entry_ram(before_file), entry_ram(after_file)
        before_object = before_regs[4] & 0x00ffffff
        after_object = after_regs[4] & 0x00ffffff
        check(after_object, before_object, "ST05 leaf object pointer")
        count, = struct.unpack_from("<I", before, before_object + 40)
        after_count, = struct.unpack_from("<I", after, after_object + 40)
        check(after_count, count, "ST05 leaf count")
        print(f"object=0x{before_object | 0x0c000000:08x}, leaves={count}")
        for offset, size in ((0, 2), (4, 4), (8, 32), (0x100, 36), (0x124, 36)):
            old = before[before_object + offset:before_object + offset + size]
            new = after[after_object + offset:after_object + offset + size]
            if old != new:
                print(f"object +0x{offset:03x}: {old.hex()} -> {new.hex()}")
        for index in range(count):
            offset = before_object + 0x200 + 36 * index
            old = before[offset:offset + 36]
            new = after[offset:offset + 36]
            if old != new:
                print(f"leaf {index}: {old.hex()} -> {new.hex()}")


def check_st05_activation_pair(before_path, after_path):
    with raw_state_checkpoint(before_path) as before_file, raw_state_checkpoint(after_path) as after_file:
        before_pc, before_regs = entry_registers(before_file)
        after_pc, after_regs = entry_registers(after_file)
        check(before_pc, 0x0c0884d2, "ST05 activation helper entry")
        check(after_pc, 0x0c0885c6, "ST05 settle helper entry after activation")
        before = entry_ram(before_file)
        after = entry_ram(after_file)
        obj = before_regs[4] & 0x00ffffff
        leaf = before_regs[5] & 0x00ffffff
        check(after_regs[13] & 0x00ffffff, obj, "ST05 activation object pointer")
        check(after_regs[14] & 0x00ffffff, leaf, "ST05 activated leaf pointer")

        raw_regs = struct.unpack_from("<38Q", before_file.read_bytes())
        fpscr_fr4 = raw_regs[26] & 0xffffffff
        height_limit, = struct.unpack("<f", struct.pack("<I", fpscr_fr4))
        caller_sp = before_regs[15] & 0x00ffffff
        local, = struct.unpack_from("<I", before, caller_sp)
        local &= 0x00ffffff
        direction_x, amplitude, direction_z = struct.unpack_from("<3f", before, local)
        center_x, _, center_z = struct.unpack_from("<3f", before, before_regs[7] & 0x00ffffff)
        record = struct.unpack_from("<8f4B", before, leaf)
        x, y, z = record[:3]
        distance = ((x - center_x) ** 2 + (z + center_z) ** 2) ** 0.5
        radius = 0.5 - distance
        vertical = height_limit + 1.0 - y
        if vertical <= 0.0 or radius <= 0.0:
            raise ValueError("captured leaf is outside the ST05 activation bounds")
        vertical = min(vertical, 1.0)
        falloff = max(0.1, radius)
        twice_falloff = falloff * 2.0

        seed, = struct.unpack_from("<I", before, obj + 4)
        next_seed = (seed * 0x41c64e6d + 0x3039) & 0xffffffff
        random_byte = (next_seed >> 16) & 0xff
        impulse = amplitude * vertical * (random_byte * 0.0002 + 0.03 * twice_falloff)
        expected = (direction_x * twice_falloff,
                    min(0.03, record[4] + impulse),
                    direction_z * twice_falloff)
        actual = struct.unpack_from("<3f", after, leaf + 12)
        flags = after[leaf + 35]
        actual_seed, = struct.unpack_from("<I", after, obj + 4)
        errors = tuple(abs(a - e) for a, e in zip(actual, expected))
        check(actual_seed, next_seed, "ST05 activation LCG state")
        check(flags, (record[11] | 1) & 0xfd, "ST05 activated leaf flags")
        if max(errors) > 2e-7:
            raise ValueError(f"ST05 activation velocity mismatch: {actual} vs {expected}")
        print(f"leaf={(leaf - obj - 0x200) // 36}, planar_distance={distance:.8f}, "
              f"falloff={falloff:.8f}, rng_byte={random_byte}, seed=0x{next_seed:08x}")
        print(f"activation velocity expected={tuple(round(v, 10) for v in expected)} "
              f"actual={tuple(round(v, 10) for v in actual)}, max_error={max(errors):.2g}")


def check_st05_settle_pair(before_path, after_path):
    with raw_state_checkpoint(before_path) as before_file, raw_state_checkpoint(after_path) as after_file:
        before_pc, before_regs = entry_registers(before_file)
        after_pc, after_regs = entry_registers(after_file)
        check(before_pc, 0x0c0885c6, "ST05 settle helper entry")
        if after_pc not in (0x0c088842, 0x0c088844):
            raise ValueError(f"ST05 post-settle checkpoint has unexpected PC 0x{after_pc:08x}")
        before, after = entry_ram(before_file), entry_ram(after_file)
        before_object = before_regs[13] & 0x00ffffff
        after_object = after_regs[4] & 0x00ffffff
        check(after_object, before_object, "ST05 settle object pointer")
        before_leaf = before_regs[14] & 0x00ffffff
        count, = struct.unpack_from("<I", before, before_object + 40)
        index = (before_leaf - before_object - 0x200) // 36
        if not 0 <= index < count or before_leaf != before_object + 0x200 + 36 * index:
            raise ValueError("ST05 settle checkpoint does not point at a leaf record")
        after_leaf = after_object + 0x200 + 36 * index
        old_position = struct.unpack_from("<3f", before, before_leaf)
        old_velocity = struct.unpack_from("<3f", before, before_leaf + 12)
        actual_position = struct.unpack_from("<3f", after, after_leaf)
        actual_velocity = struct.unpack_from("<3f", after, after_leaf + 12)
        expected_position = (old_position[0] + old_velocity[0],
                             old_position[1] + old_velocity[1] - 0.002,
                             old_position[2] - old_velocity[2])
        expected_velocity = (old_velocity[0] * 0.92,
                             old_velocity[1] - 0.002,
                             old_velocity[2] * 0.92)
        errors = tuple(abs(a - e) for a, e in zip((*actual_position, *actual_velocity),
                                                  (*expected_position, *expected_velocity)))
        if max(errors) > 2e-6:
            raise ValueError("ST05 one-tick settling mismatch: "
                             f"position {actual_position} vs {expected_position}; "
                             f"velocity {actual_velocity} vs {expected_velocity}")
        print(f"leaf={index}, position expected={tuple(round(v, 9) for v in expected_position)} "
              f"actual={tuple(round(v, 9) for v in actual_position)}")
        print(f"velocity expected={tuple(round(v, 9) for v in expected_velocity)} "
              f"actual={tuple(round(v, 9) for v in actual_velocity)}, max_error={max(errors):.2g}")


def check_st05_activation_sweep(before_path, after_path):
    with raw_state_checkpoint(before_path) as before_file, raw_state_checkpoint(after_path) as after_file:
        before_pc, before_regs = entry_registers(before_file)
        after_pc, after_regs = entry_registers(after_file)
        check(before_pc, 0x0c0884d2, "ST05 leaf-loop checkpoint")
        if after_pc not in (0x0c088842, 0x0c088844):
            raise ValueError(f"ST05 post-update checkpoint has unexpected PC 0x{after_pc:08x}")
        before = entry_ram(before_file)
        after = entry_ram(after_file)
        obj = before_regs[4] & 0x00ffffff
        check(after_regs[4] & 0x00ffffff, obj, "ST05 activation-sweep object pointer")
        raw_regs = struct.unpack_from("<38Q", before_file.read_bytes())
        height_limit, = struct.unpack("<f", struct.pack("<I", raw_regs[26] & 0xffffffff))
        local, = struct.unpack_from("<I", before, before_regs[15] & 0x00ffffff)
        local &= 0x00ffffff
        direction_x, amplitude, direction_z = struct.unpack_from("<3f", before, local)
        center_x, _, center_z = struct.unpack_from("<3f", before, before_regs[7] & 0x00ffffff)
        count, = struct.unpack_from("<I", before, obj + 40)
        seed, = struct.unpack_from("<I", before, obj + 4)
        expected = {}
        for index in range(count):
            leaf = obj + 0x200 + 36 * index
            record = struct.unpack_from("<8f4B", before, leaf)
            x, y, z = record[:3]
            vertical = height_limit + 1.0 - y
            distance = ((x - center_x) ** 2 + (z + center_z) ** 2) ** 0.5
            falloff = 0.5 - distance
            if vertical <= 0.0 or falloff <= 0.0:
                continue
            falloff = max(0.1, falloff)
            vertical = min(1.0, vertical)
            seed = (seed * 0x41c64e6d + 0x3039) & 0xffffffff
            random_byte = (seed >> 16) & 0xff
            impulse = amplitude * vertical * (random_byte * 0.0002 + 0.03 * (2.0 * falloff))
            velocity = (direction_x * (2.0 * falloff),
                        min(0.03, record[4] + impulse),
                        direction_z * (2.0 * falloff))
            position = (x + velocity[0], y + velocity[1] - 0.002, z - velocity[2])
            settled_velocity = (velocity[0] * 0.92, velocity[1] - 0.002, velocity[2] * 0.92)
            expected[index] = (position, settled_velocity, (record[11] | 1) & 0xfd)

        active_after = set()
        max_error = 0.0
        for index in range(count):
            leaf = obj + 0x200 + 36 * index
            flags = after[leaf + 35]
            if (flags & 1) and not (flags & 2):
                active_after.add(index)
        check(active_after, set(expected), "ST05 activated leaf set")
        for index, (position, velocity, flags) in expected.items():
            leaf = obj + 0x200 + 36 * index
            actual_position = struct.unpack_from("<3f", after, leaf)
            actual_velocity = struct.unpack_from("<3f", after, leaf + 12)
            check(after[leaf + 35], flags, f"ST05 leaf {index} active flags")
            max_error = max(max_error, *(abs(a - e) for a, e in
                                         zip((*actual_position, *actual_velocity),
                                             (*position, *velocity))))
        final_seed, = struct.unpack_from("<I", after, obj + 4)
        check(final_seed, seed, "ST05 activation-sweep LCG state")
        print(f"query=({center_x:.7f},{center_z:.7f}), activated={sorted(expected)}, "
              f"final_seed=0x{seed:08x}, max_state_error={max_error:.2g}")


def check_st0f_swimmers_capture(directory, assets, image, exe):
    checkpoint = directory / "reference_state.bin"
    pc, registers = entry_registers(checkpoint)
    check(pc, 0x0c089f90, "ST0F swimmer draw entry")
    ram = entry_ram(checkpoint)
    swimmer_object = registers[4] & 0xffffff
    seed, = struct.unpack_from("<I", ram, 0xea4e0)
    _, _, aliases = tagged_spans((assets / "ST0F_E.POL").read_bytes())
    offsets = {slot: offset for offset, slots in aliases.items() for slot in slots}
    frames, bases = {}, set()
    with (directory / "reference_draws.txt").open() as stream:
        for line in stream:
            frame, model, address, caller, _, _, *words = line.split()
            if caller != "0c08a020":
                continue
            slot = int(model) - 0xf20
            bases.add(int(address, 16) - offsets[slot])
            matrix = struct.unpack(">16f", bytes.fromhex("".join(words)))
            frames.setdefault(int(frame), []).append((slot, matrix))
    check(len(bases), 1, "ST0F swimmer POL relocation")
    ordered = sorted(frames)
    check(ordered, list(range(ordered[0], ordered[-1] + 1)), "ST0F consecutive swimmer frames")
    with tempfile.TemporaryDirectory() as temp:
        replay = Path(temp) / "st0f-swimmers.txt"
        with replay.open("w") as target:
            print(seed, len(ordered), file=target)
            for index in range(2):
                row = struct.unpack_from("<10fHh2H4B4H", ram, swimmer_object + 20 + 60 * index)
                print(*row[3:9], row[0], row[9], row[10], row[18], row[19], row[11],
                      row[14], row[12], row[15], file=target)
            for frame in ordered:
                check(len(frames[frame]), 2, f"ST0F swimmers at TA {frame}")
                for slot, matrix in frames[frame]:
                    print(slot, *matrix, file=target)
            for pointer in read_image(image, 0x0c0f6f64, "<8I"):
                print(*(model - 0xf20 for model in read_image(image, pointer, "<64H")), file=target)
        subprocess.run([str(exe.resolve()), "--st0f-swimmers", str(replay)], check=True)


def check_st0f_particle_captures(state_1800, state_2934, draws_1800, draws_2934):
    for directory, label in ((state_1800, "TA 1800"), (state_2934, "TA 2934")):
        checkpoint = directory / "reference_state.bin.000000"
        pc, registers = entry_registers(checkpoint)
        check(pc, 0x0c085252, f"ST0F particle callback at {label}")
        ram = entry_ram(checkpoint)
        object_offset = registers[4] & 0x00ffffff
        count, = struct.unpack_from("<H", ram, object_offset)
        check(count, 0, f"ST0F pending particle count at {label}")

    ranges = ((draws_1800, list(range(1800, 1806))),
              (draws_2934, list(range(2934, 2940))))
    callbacks = 0
    for directory, expected_frames in ranges:
        frames, particle_draws = set(), 0
        with (directory / "reference_draws.txt").open() as stream:
            for line in stream:
                frame, model, _, caller, *_ = line.split()
                if caller == "0c085250" and int(model) >= 0xf20:
                    particle_draws += 1
                if int(model) >= 0xf20:
                    frames.add(int(frame))
        check(sorted(frames), expected_frames, "ST0F observed draw frames")
        check(particle_draws, 0, "ST0F particle callback submissions")
        samples = sorted(directory.glob("reference_state.bin.[0-9][0-9][0-9][0-9][0-9][0-9]"))
        for sample in samples:
            pc, _ = entry_registers(sample)
            check(pc, 0x0c085252, "ST0F particle callback sample")
        callbacks += len(samples)
    print(f"ST0F particle queue is empty at TA 1800 and 2934; "
          f"{callbacks} callback samples, no particle draws in either window")


def check_st01_water_phase_capture(directory, image):
    checkpoints = sorted(directory.glob("reference_state.bin.[0-9][0-9][0-9][0-9][0-9][0-9]"))
    check(len(checkpoints), 20, "ST01 water phase checkpoints")
    phases = []
    for checkpoint in checkpoints:
        pc, registers = entry_registers(checkpoint)
        check(pc, 0x0c08b39c, "ST01 water counter load checkpoint")
        phases.append(registers[4] & 0xffff)
    expected_phases = [9, *(value for phase in range(10, 19) for value in (phase, phase)), 19]
    check(phases, expected_phases, "ST01 counter across the TA 9/10 boundary")

    slots = []
    with (directory / "reference_draws.txt").open() as stream:
        for line in stream:
            frame, model, _, caller, *_ = line.split()
            if int(frame) == 10 and caller == "0c0a7766" and int(model) >= 0xf20:
                slots.append(int(model) - 0xf20)
    check(sorted(slots), [76, 196, 315, 321], "ST01 retail water draw at TA 10")
    check(read_image(image, 0x0c0d43d0 + 2 * 10, "<H"), (0x0f20 + 76,),
          "ST01 first water band at phase 10")
    check(read_image(image, 0x0c0d44ce + 2 * 10, "<H"), (0x0f20 + 196,),
          "ST01 second water band at phase 10")
    check(read_image(image, 0x0c0d45cc + 2 * 2, "<H"), (0x0f20 + 321,),
          "ST01 horizon at phase 10")
    check(read_image(image, 0x0c0d45d4 + 2 * 10, "<H"), (0x0f20 + 315,),
          "ST01 edge at phase 10")
    print(f"ST01 water counter {phases[0]} to {phases[-1]} over {len(phases)} callbacks; "
          f"TA 10 draws slots {sorted(slots)} from retail phase 10")


def check_st01_water_update_capture(pair_dir):
    base = pair_dir / "f_0c08b338"
    expected_windows = ((0x0c29bbc8, 0x80), (0x0c20b9cc, 0x80), (0x0c20eb74, 0x40))
    windows = tuple(tuple(int(word, 16) for word in line.split())
                    for line in base.with_suffix(".ram0.meta").read_text().splitlines())
    check(windows, expected_windows, "ST01 update capture windows")
    before = base.with_suffix(".ram0.bin").read_bytes()
    after = base.with_suffix(".exitram0.bin").read_bytes()
    check((len(before), len(after)), (0x140, 0x140), "ST01 update capture size")
    before_phase, = struct.unpack_from("<H", before, 0x80 + 84)
    after_phase, = struct.unpack_from("<H", after, 0x80 + 84)
    before_stage = struct.unpack_from("<3H", before, 0x100 + 12)
    after_stage = struct.unpack_from("<3H", after, 0x100 + 12)
    check((before_phase, after_phase), (4, 5), "ST01 global water counter update")
    check((before_stage, after_stage), ((8, 0, 4), (9, 1, 5)),
          "ST01 stage counter update")
    print(f"ST01 update: water {before_phase}->{after_phase}, "
          f"stage {before_stage}->{after_stage}")


def check_st06_water_capture(directory, assets, exe):
    checkpoint = directory / "reference_state.bin"
    pc, registers = entry_registers(checkpoint)
    check(pc, 0x0c0893c2, "ST06 water draw entry")
    ram = entry_ram(checkpoint)
    tick, = struct.unpack_from("<I", ram, (registers[4] & 0xffffff) + 20)
    _, _, aliases = tagged_spans((assets / "ST06_E.POL").read_bytes())
    offsets = {slot: offset for offset, slots in aliases.items() for slot in slots}
    frames, bases = {}, set()
    with (directory / "reference_draws.txt").open() as stream:
        for line in stream:
            frame, model, address, caller, _, _, *words = line.split()
            slot = int(model) - 0xf20
            if caller != "0c0a7766" or not 66 <= slot < 258:
                continue
            bases.add(int(address, 16) - offsets[slot])
            matrix = struct.unpack(">16f", bytes.fromhex("".join(words)))
            frames.setdefault(int(frame), []).append((slot, matrix))
    check(len(bases), 1, "ST06 water POL relocation")
    ordered = sorted(frames)
    check(ordered, list(range(ordered[0], ordered[-1] + 1)), "ST06 consecutive water frames")
    with tempfile.TemporaryDirectory() as temp:
        replay = Path(temp) / "st06-water.txt"
        with replay.open("w") as target:
            print(tick, len(ordered), file=target)
            for frame in ordered:
                check(len(frames[frame]), 2, f"ST06 water at TA {frame}")
                for slot, matrix in frames[frame]:
                    print(slot, *matrix, file=target)
        subprocess.run([str(exe.resolve()), "--st06-water", str(replay)], check=True)


def check_st06_spray_capture(directories, assets, exe):
    _, _, aliases = tagged_spans((assets / "ST06_E.POL").read_bytes())
    offsets = {slot: offset for offset, slots in aliases.items() for slot in slots}
    bases, frames = set(), {}
    first = directories[0]
    with (first / "reference_draws.txt").open() as stream:
        for line in stream:
            frame, model, address, caller, _, _, *words = line.split()
            if caller in {"0c08aaa6", "0c08939c"}:
                slot = int(model) - 0xf20
                bases.add(int(address, 16) - offsets[slot])
                frames.setdefault(int(frame), []).append(
                    (slot, struct.unpack(">16f", bytes.fromhex("".join(words)))))
    check(len(bases), 1, "ST06 spray POL relocation")

    def capture(directory):
        checkpoint = directory / "reference_state.bin"
        pc, regs = entry_registers(checkpoint)
        check(pc, 0x0c0893c2, "ST06 spray draw entry")
        return entry_ram(checkpoint), regs[4] & 0xffffff

    def address(ram, offset):
        return struct.unpack_from("<I", ram, offset)[0] & 0xffffff

    ram, splashes = capture(first)
    droplets = address(ram, 0x29bbc8) + 0x1a8
    kinds = [ram[address(ram, offset) + 0x60] for offset in (0x29bb94, 0x29bb98)]
    count, next_drift = struct.unpack_from("<2H", ram, droplets)
    seed, = struct.unpack_from("<I", ram, 0xea4e0)
    first_slots = [2, 26, 22, 14, 18]
    with tempfile.TemporaryDirectory() as temp:
        replay = Path(temp) / "st06-spray.txt"
        with replay.open("w") as target:
            print(*kinds, seed, count, next_drift, len(directories), file=target)
            for i in range(10):
                print(struct.unpack_from("<H", ram, droplets + 64 + i * 16)[0], file=target)
            for i in range(count):
                x, y, z, _, drift = struct.unpack_from("<3f2H", ram, droplets + 256 + i * 16)
                print(x, y, z, drift, file=target)
            for i, first_slot in enumerate(first_slots):
                group = address(ram, splashes + i * 4)
                spawn_age, burst_age = struct.unpack_from("<2H", ram, group + 8)
                angle, angle_step, wait = struct.unpack_from("<HHB", ram, group + 46)
                node, = struct.unpack_from("<I", ram, group)
                particles = []
                while node != 0xffffffff:
                    node &= 0xffffff
                    frame_wait, _, model, *row = struct.unpack_from("<BBH6fHB", ram, node + 8)
                    long_spray = row[-1] == 0x88
                    slot = model - 0xf20
                    particles.append((*row[:7], slot - (6 if long_spray else first_slot),
                                      frame_wait, int(long_spray)))
                    node, = struct.unpack_from("<I", ram, node)
                print(len(particles), burst_age, angle, angle_step, wait, spawn_age, file=target)
                for particle in particles:
                    print(*particle, file=target)
            for i, directory in enumerate(directories):
                state, obj = capture(directory) if i else (ram, splashes)
                camera = address(state, 0x29bba4)
                yaw, = struct.unpack_from("<H", state, camera + 30)
                eye = struct.unpack_from("<3f", state, camera + 16)
                wind_x, _, wind_z = struct.unpack_from("<3f", state, 0x29bea8)
                tick, = struct.unpack_from("<I", state, obj + 20)
                check(tick, struct.unpack_from("<I", ram, splashes + 20)[0] + i,
                      "ST06 consecutive spray ticks")
                draws = frames[min(frames) + i]
                print(yaw, *eye, wind_x, wind_z, len(draws), file=target)
                for slot, matrix in draws:
                    print(slot, *matrix, file=target)
        subprocess.run([str(exe.resolve()), "--st06-spray", str(replay)], check=True)


def check_st04_fire_capture(directory, assets, image, exe):
    checkpoint = directory / "reference_state.bin"
    pc, registers = entry_registers(checkpoint)
    check(pc, 0x0c084c4a, "ST04 fire draw entry")
    ram = entry_ram(checkpoint)
    fire = registers[4] & 0xffffff
    seed, = struct.unpack_from("<I", ram, 0xea4e0)
    camera, = struct.unpack_from("<I", ram, 0x29bba4)
    eye = struct.unpack_from("<3f", ram, (camera & 0xffffff) + 16)
    spawn, wait, wrap, _, flame = struct.unpack_from("<4HI", ram, fire)
    _, _, aliases = tagged_spans((assets / "ST04_E.POL").read_bytes())
    offsets = {slot: offset for offset, slots in aliases.items() for slot in slots}
    frames, bases = {}, set()
    with (directory / "reference_draws.txt").open() as stream:
        for line in stream:
            frame, model, address, caller, _, _, *words = line.split()
            if caller not in {"0c084d58", "0c084d9e"}:
                continue
            slot = int(model) - 0xf20
            bases.add(int(address, 16) - offsets[slot])
            matrix = struct.unpack(">16f", bytes.fromhex("".join(words)))
            frames.setdefault(int(frame), []).append((slot, matrix))
    check(len(bases), 1, "ST04 fire POL relocation")
    ordered = sorted(frames)
    check(ordered, list(range(ordered[0], ordered[-1] + 1)), "ST04 consecutive fire frames")
    check(len({draws[-1][1] for draws in frames.values()}), 1, "ST04 fixed flame and camera yaw")

    # Verify the compact reconstruction of the retail quantized atan table.
    entries = read_image(image, 0x0c0eaf60, "<15001H")
    corrections = [value - round(atan(i / 15000) * 65536 / tau)
                   for i, value in enumerate(entries)]
    check(set(corrections), {0, 1}, "ST04 billboard yaw corrections")
    expected_adjustment = [i for i, correction in enumerate(corrections) if correction]
    source = Path("src/native/stage_view.c").read_text()
    adjustment = source.split("adjustment[] = {", 1)[1].split("};", 1)[0]
    check([int(value) for value in adjustment.split(",")], expected_adjustment, "ST04 billboard yaw table")

    with tempfile.TemporaryDirectory() as temp:
        replay = Path(temp) / "st04-fire.txt"
        with replay.open("w") as target:
            print(seed, spawn, wait, wrap, flame, len(ordered), *eye, file=target)
            for index in range(10):
                print(*struct.unpack_from("<9f2H2h", ram, fire + 20 + index * 44), file=target)
            for frame in ordered:
                print(len(frames[frame]), file=target)
                for slot, matrix in frames[frame]:
                    print(slot, *matrix, file=target)
        subprocess.run([str(exe.resolve()), "--st04-fire", str(replay)], check=True)


def check_st0d_capture(directory, assets, image, stage_source):
    ram = entry_ram(directory / "reference_state.bin.0c0c5ba2")
    stage_pointer, = struct.unpack_from("<I", ram, 0x29bbc8)
    stage = stage_pointer & 0xffffff
    check(ram[stage + 0x10] & 15, 13, "stage of the sand capture")
    sand_object = next(item for item in stage_objects(image, 13) if item["id"] == 13)
    sand_offset = int(sand_object["offset"], 16)
    model_base = 0xf20
    _, _, aliases = tagged_spans((assets / "ST0D_E.POL").read_bytes())
    slot_offsets = {slot: offset for offset, slots in aliases.items() for slot in slots}
    base_addresses = set()
    submissions = []
    phase = []
    stock = stage_source.split("} st0d_sand_regions[VF3_ST0D_SAND_COUNT] = {", 1)[1].split("};", 1)[0]
    native_rows = re.findall(r"\{([^{}]+)\}", stock)
    check(len(native_rows), 13, "sand instance count")
    for index, row in enumerate(native_rows):
        values = [value.strip().removesuffix("f") for value in row.split(",")]
        x, y, z, age, model, _, yaw, poses = struct.unpack_from(
            "<3f4HI", ram, stage + sand_offset + 24 * index)
        dx, dz, min_x, min_z, reset_x, reset_z, age_mask = read_image(
            image, 0x0c0f55c4 + 32 * index, "<6fI")
        native_travel = tuple(float.fromhex(value) if "0x" in value else float(value)
                              for value in values[:6])
        check(native_travel, (dx, dz, min_x, min_z, reset_x, reset_z), f"sand travel {index}")
        check(int(values[6]), age_mask, f"sand age mask {index}")
        initial, = read_image(image, 0x0c0f558c + index * 4, "<I")
        check(values[7], "true" if initial == 0x0c0f5450 else "false",
              f"sand banks {index}")
        check(read_image(image, poses + 2 * age, "<H")[0], model, f"sand pose {index}")
        phase.append(yaw)
        if model != 0xffff:
            submissions.append((model, (x, y, -z)))

    captured = []
    for line in (directory / "reference_draws.txt").read_text().splitlines():
        frame, model, address, caller, _, _, *words = line.split()
        if frame != "1638" or caller != "0c0855f8":
            continue
        model = int(model)
        base_addresses.add(int(address, 16) - slot_offsets[model - model_base])
        xyz = tuple(struct.unpack(">f", bytes.fromhex(word))[0] for word in words[12:15])
        captured.append((model, xyz))
    check(len(base_addresses), 1, "ST0D_E POL relocation")
    check(submissions, captured, "ST0D sand submission positions and model slots")
    check(set(phase), {24540}, "ST0D sand billboard angle at TA 1638")

    waveform = struct.unpack_from("<160f", ram, 0x29feb0)
    error = max(abs(value - 3.5 * sin((0x332 * i + int(8000 * sin(0x996 * i * tau / 65536)))
                                    * tau / 65536)) for i, value in enumerate(waveform, 1))
    start, end = struct.unpack_from("<2I", ram, 0x2a014c)
    sky_tick, = struct.unpack_from("<I", ram, 0x2a0130)
    steps = [8] * 384
    for i in range(end - start):
        angle = (sky_tick // 2 + i) % 160 + 1
        wave = 3.5 * sin((0x332 * angle + int(8000 * sin(0x996 * angle * tau / 65536)))
                        * tau / 65536)
        steps[start + i] += int(wave * (160 - end + start + i) / 160 * 1.29)
    check(tuple(steps), struct.unpack_from("<384H", ram, 0x29f3ac), "ST0D sky displacement table")
    print(f"ST0D TA 1638: {len(captured)} visible sand submissions, 384 sky displacements, "
          f"maximum waveform difference {error:.3g}")


def replay_st0d_sand(start, directories, assets, exe):
    _, _, aliases = tagged_spans((assets / "ST0D_E.POL").read_bytes())
    offsets = {slot: offset for offset, slots in aliases.items() for slot in slots}
    draws, bases = {}, set()
    for directory in directories:
        for line in (directory / "reference_draws.txt").read_text().splitlines():
            frame, model, address, caller, _, _, *words = line.split()
            if caller == "0c0855f8":
                slot = int(model) - 0xf20
                bases.add(int(address, 16) - offsets[slot])
                draws.setdefault((directory, int(frame)), []).append(
                    (slot, struct.unpack(">16f", bytes.fromhex("".join(words)))))
    check(len(bases), 1, "ST0D sand POL relocation")

    with tempfile.TemporaryDirectory() as temp:
        replay = Path(temp) / "st0d-sand.txt"
        with replay.open("w") as target:
            print(len(directories), file=target)
            for index, directory in enumerate(directories):
                checkpoint = directory / "reference_state.bin"
                if not checkpoint.exists():
                    checkpoint = directory / "reference_state.bin.0c0c5ba2"
                pc, regs = entry_registers(checkpoint)
                ram = entry_ram(checkpoint)
                stage = struct.unpack_from("<I", ram, 0x29bbc8)[0] & 0xffffff
                obj = stage + 0x61a8
                if pc != 0x0c0c5ba2:
                    check((pc, regs[4] & 0xffffff), (0x0c085582, obj),
                          "ST0D sand draw entry")
                check(ram[stage + 16] & 15, 13, "stage of the sand replay")
                camera = struct.unpack_from("<I", ram, 0x29bba4)[0] & 0xffffff
                cx, _, cz, _, yaw = struct.unpack_from("<3f2h", ram, camera + 16)
                phase, = struct.unpack_from("<i", ram, 0x1fd760)
                print(cx, cz, yaw, int(phase > 11000), file=target)
                expected_slots = []
                for i in range(13):
                    x, _, z, age, model, ticks, angle, bank = struct.unpack_from(
                        "<3f4HI", ram, obj + 24 * i)
                    slot = -1 if model == 0xffff else model - 0xf20
                    check(bank in {0x0c0f53d0, 0x0c0f5450, 0x0c0f54d2}, True, "ST0D bank")
                    print(x, z, age, ticks, angle, slot, int(bank == 0x0c0f5450), file=target)
                    if slot >= 0:
                        expected_slots.append(slot)
                actual = draws[(directory, start + index)]
                check([slot for slot, _ in actual], expected_slots, f"ST0D TA {start + index}")
                for slot, matrix in actual:
                    print(slot, *matrix, file=target)
        subprocess.run([str(exe.resolve()), "--st0d-sand", str(replay),
                        str((assets / "ST0D.CLI").resolve())], check=True)


def replay_st0d_sand_init(directory, exe):
    entry = directory / "reference_state.bin.0c08538e"
    end = directory / "reference_state.bin.0c0853d2"
    pc, registers = entry_registers(entry)
    check(pc, 0x0c08538e, "ST0D constructor entry")
    check(entry_registers(end)[0], 0x0c0853d2, "ST0D constructor exit")
    obj = registers[4] & 0xffffff
    seed, = struct.unpack_from("<I", entry_ram(entry), 0xea4e0)
    ram = entry_ram(end)
    with tempfile.TemporaryDirectory() as temp:
        replay = Path(temp) / "st0d-sand-init.txt"
        with replay.open("w") as target:
            print(seed, file=target)
            for i in range(13):
                x, y, z, age, model, ticks, yaw, bank = struct.unpack_from("<3f4HI", ram, obj + i * 24)
                check((y, model, ticks, yaw), (0, 0, 0, 0), f"initial cloud {i}")
                print(x, z, age, int(bank == 0x0c0f5450), file=target)
        subprocess.run([str(exe.resolve()), "--st0d-sand-init", str(replay)], check=True)


def replay_st0d_dust(start, directories, assets, exe):
    _, _, aliases = tagged_spans((assets / "ST0D_E.POL").read_bytes())
    offsets = {slot: offset for offset, slots in aliases.items() for slot in slots}
    bases = set()
    with tempfile.TemporaryDirectory() as temp:
        replay = Path(temp) / "st0d-dust.txt"
        with replay.open("w") as target:
            for index, directory in enumerate(directories):
                ta = start + index
                state = directory / "reference_state.bin"
                pc, regs = entry_registers(state)
                ram = entry_ram(state)

                def address(offset):
                    return struct.unpack_from("<I", ram, offset)[0] & 0xffffff

                stage = address(0x29bbc8)
                check(ram[stage + 16] & 15, 13, f"ST0D dust stage at TA {ta}")
                dust = stage + 0x31a8
                if pc != 0x0c085582:
                    check((pc, regs[4] & 0xffffff), (0x0c08617a, dust), "ST0D dust draw checkpoint")
                actors = [address(0x29bb94), address(0x29bb98)]
                capacity, = struct.unpack_from("<I", ram, dust + 16)
                check(address(dust + 20), dust + 512 + capacity * 20, "ST0D dust pool end")
                if index == 0:
                    print(len(directories), *(ram[a + 0x60] for a in actors), capacity, file=target)
                    for actor in range(2):
                        record = dust + 256 + 48 * actor
                        for shoe in range(2):
                            x, y, z = struct.unpack_from("<3f", ram, record + shoe * 16 + 4)
                            print(x, y, -z, file=target)
                        print(ram[record + 32] & 1, file=target)
                delay, _, seed = struct.unpack_from("<HHI", ram, dust)
                print(seed, delay, file=target)
                for actor in actors:
                    for joint in (0x530, 0x5f0, 0x470):
                        print(*struct.unpack_from("<3f", ram, actor + joint), file=target)
                live = 0
                for slot in range(capacity):
                    x, y, z, life, flags = struct.unpack_from("<4fI", ram, dust + 512 + slot * 20)
                    live += bool(flags & 1)
                    if flags:
                        print(flags, x, y, z, life, file=target)
                    else:
                        print(0, file=target)
                draws = []
                with (directory / "reference_draws.txt").open() as stream:
                    for line in stream:
                        frame, model, addr, caller, _, _, *words = line.split()
                        if int(frame) == ta and caller == "0c0861f4":
                            slot = int(model) - 0xf20
                            bases.add(int(addr, 16) - offsets[slot])
                            draws.append((slot, struct.unpack(">16f", bytes.fromhex("".join(words)))))
                check(len(draws), live, f"ST0D dust draws at TA {ta}")
                for slot, matrix in draws:
                    print(slot, *matrix, file=target)
        check(len(bases), 1, "ST0D dust POL relocation")
        subprocess.run([str(exe.resolve()), "--st0d-dust", str(replay),
                        str((assets / "ST0D.CLI").resolve())], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--assets", type=Path, default=Path("extract/gamedata"))
    parser.add_argument("--st0d-capture", type=Path, help="check retail Training TA 1638 for ST0D")
    parser.add_argument("--st0d-sand-captures", nargs="+", metavar="TA_OR_PATH",
                        help="first TA and the consecutive sand draw checkpoints")
    parser.add_argument("--st0d-sand-init", type=Path, help="compare the retail sand constructor")
    parser.add_argument("--st0d-dust-captures", nargs="+", metavar="TA_OR_PATH",
                        help="first TA and the consecutive combat dust draw checkpoints")
    parser.add_argument("--st0b-water-capture", type=Path, help="compare consecutive retail water draws")
    parser.add_argument("--st01-water-phase-capture", type=Path,
                        help="check ST01 counter cadence and TA 10 water selectors")
    parser.add_argument("--st01-water-update-capture", type=Path,
                        help="check the ST01 water and edge counters before/after one update")
    parser.add_argument("--st05-leaves-capture", type=Path, help="compare resting leaves on the retail floor")
    parser.add_argument("--st05-leaf-series", nargs=3, metavar=("DIR", "FIRST_TA", "TA_STEP"),
                        help="summarize consecutive retail leaf-state checkpoints")
    parser.add_argument("--st05-leaf-update-series", nargs=3,
                        metavar=("DIR", "FIRST_TA", "TA_STEP"),
                        help="summarize checkpoints taken at the ST05 leaf update entry")
    parser.add_argument("--st05-leaf-detail", type=Path,
                        help="dump actor query records and moving leaves from an ST05 update checkpoint")
    parser.add_argument("--st05-leaf-diff", type=Path, nargs=2, metavar=("BEFORE", "AFTER"),
                        help="compare two ST05 update checkpoints or an update and following draw")
    parser.add_argument("--st05-activation-pair", type=Path, nargs=2, metavar=("BEFORE", "AFTER"),
                        help="check one retail ST05 activation and its generated velocity")
    parser.add_argument("--st05-settle-pair", type=Path, nargs=2, metavar=("BEFORE", "AFTER"),
                        help="check one ST05 leaf's first settling update")
    parser.add_argument("--st05-activation-sweep", type=Path, nargs=2,
                        metavar=("BEFORE", "AFTER"),
                        help="check the complete ST05 leaf activation set and first update")
    parser.add_argument("--st0f-swimmers-capture", type=Path, help="compare consecutive retail swimmer draws")
    parser.add_argument("--st0f-particle-captures", nargs=4, type=Path,
                        metavar=("STATE_1800", "STATE_2934", "DRAWS_1800", "DRAWS_2934"),
                        help="confirm the ST0F particle queue and submissions in two Aoi windows")
    parser.add_argument("--st06-water-capture", type=Path, help="compare the two retail water bands")
    parser.add_argument("--st06-spray-captures", type=Path, nargs="+",
                        help="compare droplets and splashes using consecutive retail draw checkpoints")
    parser.add_argument("--st04-fire-capture", type=Path, help="compare the retail fire and sparks")
    parser.add_argument("--exe", type=Path, default=Path("build/play/vf3nativeviewtest.exe"))
    parser.add_argument("--archive", type=Path, default=Path("build/play/vf3_assets.vfa"))
    args = parser.parse_args()
    image = (args.assets / "1ST_READ.BIN").read_bytes()
    stage_source = Path("src/native/stage_view.c").read_text()
    terrain_source = Path("src/native/terrain_height.c").read_text()
    skies = {}
    for stage, file, yaw, pitch, width, height in re.findall(
            r'\[(0x[\da-f]+)\] = \{"(CP_SKY\w+\.BIN)",\s*(-?\d+),\s*(-?\d+),\s*(\d+),\s*(\d+)\}',
            stage_source):
        skies[int(stage, 16)] = file, int(yaw), int(pitch), int(width), int(height)
    expected_skies = {}
    expected_walls = {}
    playable = 0
    for stage in range(16):
        if not stage_packages(image, stage)["collision"]:
            continue
        playable += 1
        tile, pitch = read_image(image, 0x0c110b88 + stage * 64 + 52, "<Hh")
        if tile != 0xffff:
            yaw, = read_image(image, 0x0c111788 + stage * 52 + 12, "<h")
            atlas, = sky_tiles(image, tile, 1)
            file_id, = read_image(image, 0x0c0f3dd8 + atlas["texture"] - 37, "<B")
            file = disc_file(image, file_id)
            check((args.assets / file).stat().st_size, 264192 * (2 if stage == 1 else 1), file)
            expected_skies[stage] = file, yaw, pitch, atlas["width"], atlas["height"]
        count, models = read_image(image, 0x0c0f7048 + 8 * stage, "<II")
        if count:
            check(read_image(image, models, f"<{count}I"), (0x0f20, 0x0f21), f"ST{stage:02X} walls")
            expected_walls[stage] = read_image(image, 0x0c0f70c8 + 16 * stage, "<4f")
    check(skies, expected_skies, "sky assets and projection parameters")
    wall_table = stage_source.split("stage_wall_boundaries[16][2][2] = {", 1)[1].split("};", 1)[0]
    walls = {}
    for stage, values in re.findall(r"\[(0x[\da-f]+)\] = (.+),", wall_table):
        words = re.findall(r"-?0x[\da-f.]+p[+-]?\d+f|(?<!\w)0(?=[,}])", values)
        walls[int(stage, 16)] = tuple(float.fromhex(word.removesuffix("f")) for word in words)
    check(walls, expected_walls, "wall planes")

    for start, base in ((0x0c0d43d0, 66), (0x0c0d44ce, 186)):
        slots = tuple(base + i - (0 if i < 57 else 1 + (i - 57) // 11) for i in range(127))
        check(slots, tuple(model - 0x0f20 for model in read_image(image, start, "<127H")),
              "ST01 water animation table")
    for address, slots in ((0x0c0d45cc, (321, 322, 321, 323)),
                           (0x0c0d45d4, (306, *range(306, 321)))):
        check(slots, tuple(model - 0x0f20 for model in read_image(image, address, f"<{len(slots)}H")),
              "ST01 water border")

    panel_table = stage_source.split("} panels[] = {", 1)[1].split("};", 1)[0]
    panels = [(int(slot), float.fromhex(x.strip().removesuffix("f")), float.fromhex(z.removesuffix("f")))
              for slot, x, z in re.findall(r"\{\s*(\d+),([^,]+),\s*([^}]+?)\s*\}", panel_table)]
    expected_panels = []
    for index in range(14):
        model, broken = read_image(image, 0x0c0f6188 + 4 * index, "<2H")
        x, y, z = read_image(image, 0x0c0f60c0 + 12 * index, "<3f")
        check(y, float.fromhex("0x1.40ccccp+3"), "ST07 panel Y")
        check(broken, model + 1, f"ST07 panel {index} broken frame")
        expected_panels.append((model - 0x0f20, x, -z))
    check(panels, expected_panels, "ST07 panel placement")
    check(read_image(image, 0x0c0f61c0, "<17H"), tuple(range(0x0f20 + 14, 0x0f20 + 31)),
          "ST07 glass pose selectors")
    check(read_image(image, 0x0c088a54, "<f"), (0.5,), "ST07 impact radius squared")

    host_source = Path("src/host/native_port_sdl3.c").read_text()
    weights = host_source.split("static const float weight[] = {", 1)[1].split("};", 1)[0]
    weights = tuple(float(value) for value in weights.split(","))
    pointers = read_image(image, 0x0c11d8e8, f"<{len(weights)}I")
    check(weights, tuple(read_image(image, pointer + 28, "<f")[0] for pointer in pointers),
          "ST0B fighter weights")
    check(read_image(image, 0x0c087be4, "<f"), (float.fromhex("-0x1.61e4f6p-9"),),
          "ST0B fighter weight multiplier")

    region_table = terrain_source.split("regions[VF3_ST0B_PLATFORM_COUNT] = {", 1)[1].split("};", 1)[0]
    regions = [tuple(float.fromhex(word.removesuffix("f")) for word in
                     re.findall(r"-?0x[\da-f.]+p[+-]?\d+f|(?<!\w)[01](?=[,}])", line))
               for line in region_table.splitlines() if "{" in line]
    check(regions, [tuple(p["origin"] + p["size_xz"]) for p in initial_platforms(image)],
          "ST0B platform placement")
    prop_table = stage_source.split("} props[] = {", 1)[1].split("};", 1)[0]
    props = [(int(slot), int(offset), slow == "true", *(float.fromhex(word.strip().removesuffix("f"))
             for word in position.split(","))) for slot, offset, slow, position in
             re.findall(r"\{\s*(\d+),\s*(\d+),\s*(true|false)\s*,([^}]+)\}", prop_table)]
    expected_props = []
    for index in range(10):
        x, z, model, variant, table = read_image(image, 0x0c0f62e0 + 20 * index, "<ffIII")
        expected_props.append((model - 0x0f20, (table - 0x0c0f61e8) // 4, bool(variant), x, -z))
    check(props, expected_props, "ST0B prop placement")
    print(f"{playable} arenas, {len(skies)} skies, {2 * len(walls)} wall planes, "
          f"274 ST01 water selectors, {len(panels)} ST07 panel pairs, 17 glass poses, "
          f"{len(regions)} ST0B platforms and {len(props)} ST0B props")
    if args.st0d_capture:
        check_st0d_capture(args.st0d_capture, args.assets, image, stage_source)
    if args.st0d_sand_captures:
        start, *directories = args.st0d_sand_captures
        if len(directories) < 2:
            parser.error("--st0d-sand-captures requires the first TA and at least two directories")
        replay_st0d_sand(int(start), list(map(Path, directories)), args.assets, args.exe)
    if args.st0d_sand_init:
        replay_st0d_sand_init(args.st0d_sand_init, args.exe)
    if args.st0d_dust_captures:
        start, *directories = args.st0d_dust_captures
        if len(directories) < 2:
            parser.error("--st0d-dust-captures requires the first TA and at least two directories")
        replay_st0d_dust(int(start), list(map(Path, directories)), args.assets, args.exe)
    if args.st0b_water_capture:
        check_st0b_water_capture(args.st0b_water_capture, args.assets, args.exe)
    if args.st05_leaves_capture:
        check_st05_leaves_capture(args.st05_leaves_capture, args.assets, args.exe, args.archive)
    if args.st05_leaf_series:
        directory, first_ta, ta_step = args.st05_leaf_series
        summarize_st05_leaf_series(Path(directory), int(first_ta), int(ta_step))
    if args.st05_leaf_update_series:
        directory, first_ta, ta_step = args.st05_leaf_update_series
        summarize_st05_leaf_series(Path(directory), int(first_ta), int(ta_step), 0x0c088840)
    if args.st05_leaf_detail:
        with raw_state_checkpoint(args.st05_leaf_detail) as detail:
            summarize_st05_leaf_checkpoint(detail)
    if args.st05_leaf_diff:
        compare_st05_leaf_checkpoints(*args.st05_leaf_diff)
    if args.st05_activation_pair:
        check_st05_activation_pair(*args.st05_activation_pair)
    if args.st05_settle_pair:
        check_st05_settle_pair(*args.st05_settle_pair)
    if args.st05_activation_sweep:
        check_st05_activation_sweep(*args.st05_activation_sweep)
    if args.st0f_swimmers_capture:
        check_st0f_swimmers_capture(args.st0f_swimmers_capture, args.assets, image, args.exe)
    if args.st0f_particle_captures:
        check_st0f_particle_captures(*args.st0f_particle_captures)
    if args.st01_water_phase_capture:
        check_st01_water_phase_capture(args.st01_water_phase_capture, image)
    if args.st01_water_update_capture:
        check_st01_water_update_capture(args.st01_water_update_capture)
    if args.st06_water_capture:
        check_st06_water_capture(args.st06_water_capture, args.assets, args.exe)
    if args.st06_spray_captures:
        check_st06_spray_capture(args.st06_spray_captures, args.assets, args.exe)
    if args.st04_fire_capture:
        check_st04_fire_capture(args.st04_fire_capture, args.assets, image, args.exe)


if __name__ == "__main__":
    main()
