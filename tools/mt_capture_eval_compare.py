#!/usr/bin/env python3
"""Inspect native MT evaluation and the captured pose-field conversion.

The selected game routine samples the 63 MT channels at ``0x8c09d670`` and
then runs ``0x8c09f432`` over that output before the watched call returns. This
tool compares the native evaluator's raw 63 values with the capture's final
``actor+0x1d04`` block. Differences are expected where the wrapper transforms
channels; the count of unchanged channels is diagnostic only, not a pass/fail
gate. ``--pose-fields`` additionally compares the 42 floats at
``actor+0x1d58`` with their low-halfword FTRC results at ``actor+0x1f50``.
It also compares the native evaluator's packed suffix with the captured
halfwords. These comparisons are diagnostic; they do not assign semantic
names to channels or map that float span back to the MT evaluator output.

The native dump accepts Q8 phases (one unit is 1/256 frame), including the
exact fractional phase retained in a capture.

Use --raw-title-checkpoint for a state at a return from the sampler before
channel postprocessing. It checks all 63 channels against the tolerances.
With both tolerances at zero it checks the float32 words, including signed zero.

Example:
  python tools/mt_capture_eval_compare.py extract/analysis/fifth_leaf_dev_v6_cases \
      --entry 0x8c09f036 --case 1 --asset MTAKIJAC.BIN \
      --vfa build/vf3_assets.vfa --dump build/vf3mtmotiondump.exe --pose-fields

If a sparse capture omits actor+0x3c or the frame fields, pass the values
independently verified for that exact specimen with --motion-id and --frame.
"""

from __future__ import annotations

import argparse
import math
from pathlib import Path
import struct
import subprocess
import sys

from state_ram import RAM_BASE, entry_ram, entry_registers
from mt_motion_find import TITLE_ACTOR_POINTERS, asset_files, matching_motion_packs

ADDRESS_MASK = 0x1FFFFFFF
CHANNELS = 63
Q8 = 0x100


def number(text: str) -> int:
    try:
        return int(text, 0)
    except ValueError as exc:
        raise argparse.ArgumentTypeError(f"invalid integer: {text}") from exc


def register(text: str) -> int:
    value = text.lower()
    if not value.startswith("r") or not value[1:].isdigit():
        raise argparse.ArgumentTypeError("expected a GPR name such as r4")
    index = int(value[1:])
    if not 0 <= index < 16:
        raise argparse.ArgumentTypeError("GPR index must be in 0..15")
    return index


def case_data(directory: Path, entry: int, case_number: int):
    if case_number < 1:
        raise ValueError("case number must be one-based and positive")
    lines = (directory / f"f_{entry:08x}.cases").read_text().splitlines()
    if case_number > len(lines):
        raise ValueError(f"case {case_number} is outside the {len(lines)} cases in the corpus")
    fields = lines[case_number - 1].split()
    if len(fields) < 78:
        raise ValueError(f"case {case_number} is truncated")
    before_count = int(fields[75])
    after_index = 76 + 2 * before_count
    if len(fields) < after_index + 2:
        raise ValueError("case has a truncated output-window table")
    after_count = int(fields[after_index + 1])
    if len(fields) < after_index + 2 + 2 * after_count:
        raise ValueError("case has a truncated output-window map")
    before_windows = [(int(fields[76 + 2 * i], 16), int(fields[77 + 2 * i], 16))
                      for i in range(before_count)]
    after_windows = [(int(fields[after_index + 2 + 2 * i], 16),
                      int(fields[after_index + 3 + 2 * i], 16))
                     for i in range(after_count)]
    if before_windows != after_windows:
        raise ValueError("input/output RAM window maps differ")
    before = (directory / fields[74]).read_bytes()
    after = (directory / fields[after_index]).read_bytes()
    expected_size = sum(size for base, size in before_windows)
    if len(before) != expected_size or len(after) != expected_size:
        raise ValueError("RAM shadows do not match the window map")
    return fields, before, after, before_windows


def read_ram(blob: bytes, windows: list[tuple[int, int]], address: int,
             size: int) -> bytes:
    physical = address & ADDRESS_MASK
    file_offset = 0
    for base, length in windows:
        if base <= physical and size <= base + length - physical:
            start = file_offset + physical - base
            return blob[start:start + size]
        file_offset += length
    raise ValueError(f"address {address:#010x} ({size} bytes) is outside captured RAM windows")


def read_u16(blob: bytes, windows: list[tuple[int, int]], address: int) -> int:
    return struct.unpack("<H", read_ram(blob, windows, address, 2))[0]


def compare_pose_fields(blob: bytes, windows: list[tuple[int, int]], actor: int) -> None:
    """Compare the captured FTRC input span and low-halfword output fields."""
    source = struct.unpack(
        "<42f", read_ram(blob, windows, actor + 0x1D58, 42 * 4))
    stored = struct.unpack(
        "<42H", read_ram(blob, windows, actor + 0x1F50, 42 * 2))
    checked = 0
    mismatches: list[tuple[int, float, int, int]] = []
    invalid: list[tuple[int, float]] = []
    for index, (value, actual) in enumerate(zip(source, stored)):
        if not math.isfinite(value) or value < -2147483648.0 or value >= 2147483648.0:
            invalid.append((index, value))
            continue
        expected = math.trunc(value) & 0xFFFF
        checked += 1
        if actual != expected:
            mismatches.append((index, value, expected, actual))
    print(f"pose FTRC fields: {checked - len(mismatches)}/{checked} matched; "
          f"{len(invalid)} source values outside signed-32-bit FTRC range")
    for index, value, expected, actual in mismatches:
        print(f"  field{index:02d}: source={value:.9g} "
              f"expected=0x{expected:04x} captured=0x{actual:04x}")
    for index, value in invalid:
        print(f"  field{index:02d}: source={value!r}; FTRC result not compared")


def compare_native_pose_fields(native: list[int], blob: bytes,
                               windows: list[tuple[int, int]], actor: int) -> None:
    captured = struct.unpack(
        "<42H", read_ram(blob, windows, actor + 0x1F50, 42 * 2))
    matches = [((value & 0xFFFF) == actual)
               for value, actual in zip(native, captured)]
    print(f"native packed fields vs capture: {sum(matches)}/42 matched")
    for index, (value, actual, matched) in enumerate(zip(native, captured, matches)):
        if not matched:
            print(f"  field{index:02d}: native=0x{value & 0xFFFF:04x} "
                  f"capture=0x{actual:04x}")


def compute_phase(actor: int, blob: bytes, windows: list[tuple[int, int]]) -> tuple[int, int]:
    high = read_u16(blob, windows, actor + 0x3E)
    low = read_u16(blob, windows, actor + 0x40)
    cycle = read_u16(blob, windows, actor + 0x1A00)
    phase = struct.unpack("<i", struct.pack("<I", ((high << 16) | low) & 0xFFFFFFFF))[0] >> 8
    phase = max(Q8, min(phase, cycle * Q8))
    return phase, cycle


def verify_postprocessed(checkpoint, native_post, entry, before, windows, actor, phase, channels):
    pc, registers = entry_registers(checkpoint)
    if (pc & ADDRESS_MASK) != entry + 8 or registers[14] != actor or registers[12] != phase:
        raise ValueError(f"postprocessor return must immediately follow this actor's {entry:#010x} checkpoint")
    after = entry_ram(checkpoint)
    after_windows = [(RAM_BASE, len(after))]
    if read_u16(before, windows, actor + 0x3c) != read_u16(after, after_windows, actor + 0x3c):
        raise ValueError("motion ID differs between the sampler and postprocessor returns")
    state = [struct.unpack("<I", read_ram(before, windows, 0x0c29b864, 4))[0]]
    state.extend(read_u16(before, windows, actor + offset)
                 for offset in (0x3e, 0x1a00, 0x1fb0, 0x1fac))
    state.append(read_ram(before, windows, actor + 0x61, 1)[0])
    old_cache = read_ram(before, windows, actor + 0x233c, 12)
    new_cache = read_ram(after, after_windows, actor + 0x233c, 12)
    expected = read_ram(after, after_windows, actor + 0x1d04, CHANNELS * 4)
    words = (state + list(struct.unpack(f"<{CHANNELS}I", channels)) +
             list(struct.unpack("<6H", old_cache)) +
             list(struct.unpack(f"<{CHANNELS}I", expected)) +
             list(struct.unpack("<6H", new_cache)))
    result = subprocess.run([str(native_post), "--frame"],
                            input=" ".join(f"{word:x}" for word in words),
                            capture_output=True, text=True, check=False)
    if result.returncode != 0:
        raise ValueError("native pose postprocessor failed: " + result.stderr.strip())
    changed = sum(a != b for (a,), (b,) in zip(struct.iter_unpack("<I", channels),
                                              struct.iter_unpack("<I", expected)))
    changed_cache = sum(a != b for (a,), (b,) in zip(struct.iter_unpack("<H", old_cache),
                                                    struct.iter_unpack("<H", new_cache)))
    print(f"postprocessor: {CHANNELS}/{CHANNELS} channels and 6/6 cached turns match "
          f"({changed} channels, {changed_cache} cached turns changed)")


def load_checkpoint(directory, pc):
    path = directory / f"reference_state.bin.{pc:08x}"
    captured_pc, registers = entry_registers(path)
    if captured_pc & ADDRESS_MASK != pc:
        raise ValueError(f"{path.name}: unexpected checkpoint PC")
    return registers, entry_ram(path)


def verify_blends(directory, native_post, pre_reflection):
    def run(mode, words):
        result = subprocess.run([str(native_post), mode],
                                input=" ".join(f"{word:x}" for word in words),
                                capture_output=True, text=True, check=False)
        print(result.stdout, end="")
        if result.returncode:
            raise ValueError(f"{mode} differs from the capture: {result.stderr.strip()}")

    direct = directory / "reference_state.bin.0c09efa6"
    entry_pc = 0x0c09efa6 if direct.is_file() else 0x0c09ef94
    if not (directory / f"reference_state.bin.{entry_pc:08x}").is_file():
        entry_pc = 0x0c09ef92  # Older capture at the preceding branch.
    start_registers, start = load_checkpoint(directory, entry_pc)
    transition_registers, transition = load_checkpoint(directory, 0x0c09efac)
    loop_registers, loop = load_checkpoint(directory, 0x0c09efbc)
    packed_registers, packed = load_checkpoint(directory, 0x0c09efc2)
    phase, flags, actor = start_registers[12:15]
    if any(tuple(registers[12:15]) != (phase, flags, actor)
           for registers in (transition_registers, loop_registers, packed_registers)):
        raise ValueError("pose checkpoints refer to different actors or motion updates")
    if not (flags & 3) == 3:
        raise ValueError("pose checkpoint did not enable both blend helpers")
    if flags & 0x80 and entry_pc != 0x0c09efa6:
        raise ValueError("mirrored pose requires a checkpoint after reflection at 0x0c09efa4")

    def actor_words(ram, offset, fmt):
        return struct.unpack(fmt, read_ram(ram, [(RAM_BASE, len(ram))],
                                           actor + offset, struct.calcsize(fmt)))

    fmt = f"<{CHANNELS}I"
    postprocessed = None if entry_pc == 0x0c09efa6 and flags & 0x80 else start
    if pre_reflection is not None:
        pc, registers = entry_registers(pre_reflection)
        if not flags & 0x80 or pc & ADDRESS_MASK != 0x0c09ef92 or tuple(registers[12:15]) != (phase, flags, actor):
            raise ValueError("reflection input must match the actor at its 0x0c09ef90 return")
        postprocessed = entry_ram(pre_reflection)
        run("--reflect", actor_words(postprocessed, 0x1d04, fmt) + actor_words(start, 0x1d04, fmt))
    frame, fraction = actor_words(start, 0x3e, "<2H")
    end, _, begin = actor_words(start, 0x1fac, "<3H")
    transition_output = actor_words(transition, 0x1d04, fmt)
    loop_output = actor_words(loop, 0x1d04, fmt)
    previous = actor_words(start, 0x1e00, fmt)
    run("--transition", (frame, fraction, begin, end) + actor_words(start, 0x1d04, fmt) +
        previous + transition_output)
    loop_start, = actor_words(transition, 0x1fae, "<H")
    cycle, = actor_words(transition, 0x1a00, "<H")
    endpoint = actor_words(loop, 0x1e00, fmt)
    final_fields = actor_words(packed, 0x1f50, "<42H")
    run("--loop", (phase, loop_start, cycle, 0) + transition_output + endpoint + loop_output)
    if postprocessed is None:
        run("--pack-fields", loop_output + final_fields)
    else:
        run("--finish", (phase, flags, frame, fraction, begin, end, loop_start, cycle) +
            actor_words(postprocessed, 0x1d04, fmt) + previous + endpoint + loop_output + final_fields)


def read_seed_initialization(directory, image):
    registers, ram = load_checkpoint(directory, 0x0c09f150)
    actor = registers[14]
    windows = [(RAM_BASE, len(ram))]
    cycle = read_u16(ram, windows, actor + 0x1a00)
    descriptor_address, = struct.unpack("<I", read_ram(ram, windows, actor + 0x58, 4))
    descriptor = read_ram(ram, windows, descriptor_address, 84)
    offset = (descriptor_address & ADDRESS_MASK) - 0x0c010000
    with image.open("rb") as stream:
        if offset < 0:
            raise ValueError("actor motion descriptor is outside the retail image")
        stream.seek(offset)
        if stream.read(len(descriptor)) != descriptor:
            raise ValueError("actor motion descriptor differs from the retail image")
    cache_address, = struct.unpack("<I", read_ram(ram, windows, actor + 0x1d00, 4))
    expected = struct.unpack("<315I", read_ram(ram, windows, cache_address + 0x244, 5 * 63 * 4))
    return ram, cycle, descriptor, expected


def verify_seed_initialization(directory, native_post, assets, archive, image):
    ram, cycle, descriptor, expected = read_seed_initialization(directory, image)
    candidates = matching_motion_packs(ram, asset_files(assets))
    if len(candidates) != 1:
        raise ValueError("seed initializer does not identify a unique MT asset")
    payload = (cycle, *descriptor, *expected)
    result = subprocess.run([str(native_post), "--seed-cache", str(archive), candidates[0].name],
                            input=" ".join(f"{word:x}" for word in payload),
                            capture_output=True, text=True, check=False)
    print(result.stdout, end="")
    if result.returncode != 0:
        raise ValueError("native seed initializer failed: " + result.stderr.strip())
    print(f"MT={candidates[0].name} initialization cycle={cycle}")


def verify_loop_endpoint(directory, after_blend, native_post, assets, archive, seed_checkpoints, image):
    entry_registers, before = load_checkpoint(directory, 0x0c09fa58)
    copied_registers, copied = load_checkpoint(directory, 0x0c09fac6)
    adjusted_registers, adjusted = load_checkpoint(directory, 0x0c09fb2a)
    prepared_registers, prepared = load_checkpoint(directory, 0x0c09fb58)
    result_registers, blended = load_checkpoint(after_blend, 0x0c09efbc)
    packed_registers, packed = load_checkpoint(after_blend, 0x0c09efc2)
    actor = entry_registers[14]
    phase = entry_registers[5]
    if any(registers[14] != actor for registers in
           (copied_registers, adjusted_registers, prepared_registers, result_registers, packed_registers)) or (
            phase != result_registers[12] or phase != packed_registers[12]):
        raise ValueError("loop checkpoints refer to different actors or motion updates")

    def read(ram, address, fmt):
        return struct.unpack(fmt, read_ram(ram, [(RAM_BASE, len(ram))], address, struct.calcsize(fmt)))

    motion, = read(before, actor + 0x3c, "<H")
    cycle, = read(before, actor + 0x1a00, "<H")
    loop_start, = read(before, actor + 0x1fae, "<H")
    flags, = read(before, entry_registers[15] + 4, "<I")
    if flags & 0x80:
        raise ValueError("endpoint verification requires the unreflected loop path")
    block, = read(before, actor + 0x1d00, "<I")
    seed_kind, = read(before, actor + 0x1a1a, "<H")
    offsets = {0: 0x634, 3: 0x340, 0x80: 0x244, 0x83: 0x43c}
    if seed_kind not in offsets:
        raise ValueError(f"unsupported loop seed kind {seed_kind:#x}")
    seed_address = block + offsets[seed_kind]
    fmt = f"<{CHANNELS}I"
    seed = read(before, seed_address, fmt)
    cached_address = actor + 0x1e00
    if copied_registers[5] != seed_address + CHANNELS * 4 or seed != read(copied, cached_address, fmt):
        raise ValueError("loop seed address or content differs from its copied actor cache")
    if seed != read(adjusted, cached_address, fmt):
        raise ValueError("this capture requires the cache reflection or rotation step")
    candidates = matching_motion_packs(before, asset_files(assets))
    if len(candidates) != 1:
        raise ValueError("loop checkpoint does not identify a unique MT asset")

    endpoint = read(prepared, cached_address, fmt)
    words = ((motion, cycle, phase, loop_start) +
             read(before, actor + 0x1d04, fmt) + seed + endpoint +
             read(blended, actor + 0x1d04, fmt) + read(packed, actor + 0x1f50, "<42H"))
    mode = "--endpoint"
    if seed_checkpoints is not None:
        ram, seed_cycle, descriptor, _ = read_seed_initialization(seed_checkpoints, image)
        if matching_motion_packs(ram, candidates) != candidates:
            raise ValueError("seed initialization uses a different MT asset")
        words += (seed_kind, seed_cycle, *descriptor)
        mode = "--endpoint-from-cache"
    result = subprocess.run([str(native_post), mode, str(archive), candidates[0].name],
                            input=" ".join(f"{word:x}" for word in words),
                            capture_output=True, text=True, check=False)
    print(result.stdout, end="")
    if result.returncode:
        raise ValueError("native endpoint or loop blend failed: " + result.stderr.strip())
    print(f"motion={motion:#x} cycle={cycle} phase={phase:#x} MT={candidates[0].name}")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("corpus", type=Path, help="corpus directory or raw checkpoint path")
    parser.add_argument("--entry", type=number, help="entry PC")
    parser.add_argument("--case", type=int, help="one-based case number")
    parser.add_argument("--raw-title-checkpoint", action="store_true",
                        help="read a title checkpoint just after the native motion sampling call")
    parser.add_argument("--actor-register", default="r4", type=register,
                        help="GPR holding the actor pointer (default: r4)")
    parser.add_argument("--motion-id", type=number,
                        help="explicit motion ID if actor+0x3c is uncaptured")
    parser.add_argument("--frame", type=int,
                        help="explicit whole frame if actor phase fields are uncaptured")
    parser.add_argument("--phase-q8", type=number,
                        help="explicit phase in 1/256-frame units; overrides captured phase")
    asset = parser.add_mutually_exclusive_group()
    asset.add_argument("--asset", help="MT*.BIN asset name in the VFA")
    asset.add_argument("--detect-assets", type=Path, metavar="DIRECTORY",
                       help="match the resident MT table to extracted files in a raw title checkpoint")
    parser.add_argument("--vfa", type=Path, help="VFA asset archive")
    parser.add_argument("--dump", type=Path, default=Path("build/vf3mtmotiondump.exe"),
                        help="native MT evaluator executable")
    parser.add_argument("--abs-tolerance", type=float, default=1e-4)
    parser.add_argument("--rel-tolerance", type=float, default=1e-4)
    parser.add_argument("--pose-fields", action="store_true",
                        help="also compare actor+0x1D58 FTRC inputs with actor+0x1F50 halfwords")
    parser.add_argument("--verify-source-cycle", action="store_true",
                        help="require the MT descriptor's initial cycle to match the observed actor cycle")
    parser.add_argument("--postprocessed-checkpoint", type=Path,
                        help="also verify the native postprocessor against the matching 0x0c09ee68 or 0x0c09ef90 return")
    parser.add_argument("--native-post", type=Path, default=Path("build/vf3nativeposepost.exe"),
                        help="native pose postprocessor replay executable")
    parser.add_argument("--blend-checkpoints", action="store_true",
                        help="verify both blend steps and joint packing from a capture directory")
    parser.add_argument("--pre-reflection-checkpoint", type=Path,
                        help="also verify reflection from the matching 0x0c09ef90 return")
    parser.add_argument("--loop-endpoint-checkpoints", type=Path, metavar="BLEND_DIRECTORY",
                        help="verify endpoint construction from this capture and check the final blend")
    parser.add_argument("--verify-seed-cache", action="store_true",
                        help="verify all five initial cached poses against the recorded copy")
    parser.add_argument("--loop-seed-checkpoints", type=Path,
                        help="regenerate the endpoint's seed from the matching cache initialization")
    parser.add_argument("--image", type=Path, default=Path("extract/exe/1ST_READ.unsc.bin"),
                        help="retail image with the actor motion descriptor used by the seed initializer")
    args = parser.parse_args(argv)
    if args.verify_seed_cache:
        if args.vfa is None or args.detect_assets is None:
            parser.error("--verify-seed-cache requires --vfa and --detect-assets")
        try:
            verify_seed_initialization(args.corpus, args.native_post, args.detect_assets, args.vfa, args.image)
        except (OSError, ValueError, struct.error) as exc:
            print(f"mt_capture_eval_compare: {exc}", file=sys.stderr)
            return 1
        return 0
    if args.loop_endpoint_checkpoints is not None:
        if args.vfa is None or args.detect_assets is None:
            parser.error("--loop-endpoint-checkpoints requires --vfa and --detect-assets")
        try:
            verify_loop_endpoint(args.corpus, args.loop_endpoint_checkpoints, args.native_post,
                                 args.detect_assets, args.vfa, args.loop_seed_checkpoints, args.image)
        except (OSError, ValueError, struct.error) as exc:
            print(f"mt_capture_eval_compare: {exc}", file=sys.stderr)
            return 1
        return 0
    if args.blend_checkpoints:
        try:
            verify_blends(args.corpus, args.native_post, args.pre_reflection_checkpoint)
        except (OSError, ValueError, struct.error) as exc:
            print(f"mt_capture_eval_compare: {exc}", file=sys.stderr)
            return 1
        return 0
    if args.vfa is None or not (args.asset or args.detect_assets):
        parser.error("provide --vfa and either --asset or --detect-assets")
    if args.pre_reflection_checkpoint is not None:
        parser.error("--pre-reflection-checkpoint requires --blend-checkpoints")
    if args.raw_title_checkpoint:
        if any(value is not None for value in (args.entry, args.case, args.motion_id, args.frame, args.phase_q8)) or args.pose_fields:
            parser.error("a raw title checkpoint supplies its own PC, actor and sampling phase")
    elif args.entry is None or args.case is None:
        parser.error("a corpus comparison requires --entry and --case")
    if args.detect_assets is not None and not args.raw_title_checkpoint:
        parser.error("--detect-assets requires --raw-title-checkpoint")
    if args.postprocessed_checkpoint is not None and not args.raw_title_checkpoint:
        parser.error("--postprocessed-checkpoint requires --raw-title-checkpoint")
    if args.frame is not None and args.phase_q8 is not None:
        parser.error("--frame and --phase-q8 cannot be used together")
    try:
        asset_name = args.asset
        slot_label = ""
        if args.raw_title_checkpoint:
            pc, registers = entry_registers(args.corpus)
            if (pc & ADDRESS_MASK) not in (0x0c09ef8c, 0x0c09ee64):
                raise ValueError(f"unexpected raw title sampling checkpoint PC {pc:#010x}")
            actor = registers[14]
            entry = (pc - 2) & ADDRESS_MASK
            after = before = entry_ram(args.corpus)
            windows = [(RAM_BASE, len(before))]
            slots = struct.unpack("<2I", read_ram(before, windows, TITLE_ACTOR_POINTERS, 8))
            slot_label = next((f" slot={i}" for i, address in enumerate(slots)
                               if (address & ADDRESS_MASK) == (actor & ADDRESS_MASK)), " slot=other")
            if args.detect_assets is not None:
                candidates = matching_motion_packs(before, asset_files(args.detect_assets))
                if len(candidates) != 1:
                    raise ValueError("captured MT table matches multiple packs: " +
                                     ", ".join(path.name for path in candidates))
                asset_name = candidates[0].name
            phase = registers[12]
            cycle = read_u16(before, windows, actor + 0x1A00)
            phase_source = "r12"
            case_label = ""
        else:
            fields, before, after, windows = case_data(args.corpus, args.entry, args.case)
            actor = int(fields[args.actor_register], 16)
            entry = args.entry
            case_label = f" case={args.case}"
            if args.phase_q8 is not None:
                phase = args.phase_q8
                cycle = read_u16(before, windows, actor + 0x1A00)
                phase_source = "explicit"
            elif args.frame is not None:
                phase = args.frame * Q8
                cycle = read_u16(before, windows, actor + 0x1A00)
                phase_source = "explicit"
            else:
                phase, cycle = compute_phase(actor, before, windows)
                phase_source = "captured"
        motion_id = (args.motion_id if args.motion_id is not None else
                     read_u16(before, windows, actor + 0x3C))
        if not 0 <= phase <= 0x7FFFFFFF:
            raise ValueError("phase must fit a nonnegative signed 32-bit value")
        if args.motion_id is not None and args.motion_id <= 0:
            raise ValueError("motion ID must be positive")
        actual_raw = read_ram(after, windows, actor + 0x1D04, CHANNELS * 4)
        actual = struct.unpack(f"<{CHANNELS}f", actual_raw)

        command = [str(args.dump), str(args.vfa), asset_name, hex(motion_id),
                   str(cycle), str(phase // Q8), "1", "--phase-q8", str(phase)]
        if args.verify_source_cycle:
            command.append("--verify-source-cycle")
        if args.pose_fields:
            command.append("--pose-fields")
        result = subprocess.run(command, check=False, capture_output=True, text=True)
        if result.returncode != 0:
            raise ValueError("native MT dump failed: " + result.stderr.strip())
        lines = [line for line in result.stdout.splitlines() if line.startswith("frame=")]
        if len(lines) != 1:
            raise ValueError("native MT dump did not return exactly one frame")
        columns = lines[0].split()
        if len(columns) < CHANNELS + 2 or not columns[1].startswith("phase_q8="):
            raise ValueError("native MT dump returned an invalid phase/channel row")
        reported_phase = int(columns[1].split("=", 1)[1], 10)
        if reported_phase != phase:
            raise ValueError(f"native MT dump used phase {reported_phase}, expected {phase}")
        native = [float(value) for value in columns[2:2 + CHANNELS]]
        native_raw = struct.pack(f"<{CHANNELS}f", *native)
        native = struct.unpack(f"<{CHANNELS}f", native_raw)

        matches = []
        for index, (expected, observed) in enumerate(zip(native, actual)):
            if args.abs_tolerance == 0 and args.rel_tolerance == 0:
                at = index * 4
                matches.append(native_raw[at:at + 4] == actual_raw[at:at + 4])
            else:
                tolerance = args.abs_tolerance + args.rel_tolerance * max(abs(expected), abs(observed))
                matches.append(abs(expected - observed) <= tolerance)
        motion_source = "explicit" if args.motion_id is not None else "captured"
        print(f"entry=0x{entry:08x}{case_label} actor={actor:#010x}{slot_label} "
              f"asset={asset_name} motion=0x{motion_id:x} motion_source={motion_source} "
              f"cycle={cycle} phase={phase:#x} phase_source={phase_source}")
        print(f"channels within tolerance: {sum(matches)}/{CHANNELS} "
              f"(abs={args.abs_tolerance:g}, rel={args.rel_tolerance:g})")
        if args.raw_title_checkpoint:
            exact = sum(a == b for (a,), (b,) in zip(struct.iter_unpack("<I", native_raw),
                                                    struct.iter_unpack("<I", actual_raw)))
            print(f"bitwise float32 matches before postprocessing: {exact}/{CHANNELS}")
            print(f"largest absolute channel error: {max(abs(a - b) for a, b in zip(native, actual)):.9g}")
        if args.postprocessed_checkpoint is not None:
            verify_postprocessed(args.postprocessed_checkpoint, args.native_post, entry, before, windows,
                                 actor, phase, native_raw)
        for index, (expected, observed, equal) in enumerate(zip(native, actual, matches)):
            if not equal:
                print(f"  ch{index:02d}: native={expected:.9g} capture={observed:.9g} "
                      f"delta={observed - expected:.9g}")
        if args.pose_fields:
            marker = columns.index("pose_fields=") if "pose_fields=" in columns else -1
            if marker < 0 or len(columns) < marker + 1 + 42:
                raise ValueError("native MT dump omitted packed pose fields")
            native_fields = [int(value) & 0xFFFF
                             for value in columns[marker + 1:marker + 1 + 42]]
            compare_native_pose_fields(native_fields, after, windows, actor)
            compare_pose_fields(after, windows, actor)
        # The captured block is downstream of the game's channel postprocessor;
        # inequality is an observation, not evidence that native MT decoding failed.
        return int(args.raw_title_checkpoint and not all(matches))
    except (OSError, ValueError, struct.error) as exc:
        print(f"mt_capture_eval_compare: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
