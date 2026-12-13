#!/usr/bin/env python3
"""Locate the retail six-byte face-command streams behind the recorded blinks.

The opening director at 0x8c0673a8 walks records of

    u16 due; u8 opcode; u8 actor; u16 mode;

Opcode 10 selects a face through the actor's costume descriptor.  Modes
10..13 select eyelid slots 4..7 and mode 0 restores the default face.  This
scanner finds the authored close/open sequence in the retail image.  With
--states it also reads reference_state.bin.NNNNNN files made by the patched
Flycast observer at PC 0x8c06829c and prints the record that caused each
store.

    python tools/face_stream_evidence.py extract/exe/1ST_READ.unsc.bin
    python tools/face_stream_evidence.py extract/exe/1ST_READ.unsc.bin \
        --states extract/analysis/fight_face_states_v1

Capture reproduction (the observer advances PC before the instruction, so
0x8c06829c names the store at 0x8c06829a):

    VF3_DUMP_STATE=<out>/reference_state.bin
    VF3_DUMP_PC=0x8c06829c:1:0
"""

from __future__ import annotations

import argparse
import re
import struct
from pathlib import Path

BLINK_MODES = (10, 11, 12, 13, 12, 11, 10, 10, 0)
RECORD_SIZE = 6


def record(data: bytes, offset: int) -> tuple[int, int, int, int]:
    return struct.unpack_from("<HBBH", data, offset)


def blink_pattern() -> re.Pattern[bytes]:
    gap = b"(?:.{6}){0,3}?"
    parts = []
    for mode in BLINK_MODES:
        if parts:
            parts.append(gap)
        parts.append(b"..\\x0a[\\x00\\x01]" + struct.pack("<H", mode))
    return re.compile(b"(?s)" + b"".join(parts))


def scan_image(data: bytes, image_base: int) -> list[dict]:
    found = []
    for match in blink_pattern().finditer(data):
        segment = match.group()
        rows = []
        for offset in range(0, len(segment), RECORD_SIZE):
            due, opcode, actor, mode = record(segment, offset)
            rows.append((match.start() + offset, due, opcode, actor, mode))
        face_rows = [row for row in rows if row[2] == 10]
        actors = {row[3] for row in face_rows}
        dues = [row[1] for row in face_rows]
        if len(face_rows) != len(BLINK_MODES) or len(actors) != 1:
            continue
        if any(later < earlier for earlier, later in zip(dues, dues[1:])):
            continue
        found.append({"offset": match.start(), "actor": actors.pop(), "rows": rows,
                      "address": image_base + match.start()})
    return found


class ObserverState:
    """One vf3dump reference_state file (u64-expanded 32-bit RAM words)."""

    def __init__(self, path: Path):
        self.path = path
        data = path.read_bytes()
        if len(data) < 472:
            raise ValueError(f"{path}: truncated observer state")
        self.pr = struct.unpack_from("<Q", data, 8 + 16 * 8)[0] & 0xFFFFFFFF
        self.sp = struct.unpack_from("<Q", data, 8 + 15 * 8)[0] & 0xFFFFFFFF
        self.ram = data[472:]

    def read(self, address: int, size: int) -> bytes:
        physical = (address & 0x1FFFFFFF) - 0x0C000000
        if physical < 0:
            raise ValueError(f"{self.path}: non-RAM address {address:#x}")
        start = physical & ~3
        raw = self.ram[start * 2:(physical + size) * 2]
        words = b"".join(raw[index:index + 4] for index in range(0, len(raw), 8))
        result = words[physical - start:physical - start + size]
        if len(result) != size:
            raise ValueError(f"{self.path}: read outside RAM at {address:#x}")
        return result

    def u32(self, address: int) -> int:
        return struct.unpack("<I", self.read(address, 4))[0]


def print_states(directory: Path) -> int:
    blink_writes = 0
    for path in sorted(directory.glob("reference_state.bin.*")):
        state = ObserverState(path)
        stream = state.u32(state.sp + 0xB8)
        due, opcode, actor, mode = record(state.read(stream, RECORD_SIZE), 0)
        if opcode != 10 or mode not in (10, 11, 12, 13):
            continue
        blink_writes += 1
        print(f"  {path.name}: PR {state.pr:08x} record {stream:08x} "
              f"due {due} actor {actor} mode {mode} (slot {mode - 6})")
    return blink_writes


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path, help="retail 1ST_READ.unsc.bin")
    parser.add_argument("--image-base", type=lambda value: int(value, 0), default=0x8C010000)
    parser.add_argument("--states", type=Path, help="directory of observer RAM/register dumps")
    args = parser.parse_args(argv)

    scripts = scan_image(args.image.read_bytes(), args.image_base)
    print(f"{len(scripts)} authored blink streams in {args.image}")
    for script in scripts:
        print(f"stream {script['address']:08x}, actor {script['actor']}:")
        for offset, due, opcode, actor, mode in script["rows"]:
            address = args.image_base + offset
            if opcode == 10:
                face = f"face slot {mode - 6}" if 10 <= mode <= 13 else "default face"
            else:
                face = "non-face command"
            print(f"  {address:08x}: due {due:3d} opcode {opcode:2d} "
                  f"actor {actor} mode {mode:2d}  {face}")
    if args.states:
        writes = print_states(args.states)
        print(f"{writes} captured eyelid writes resolve to the stream records above")
    return 0 if scripts else 1


if __name__ == "__main__":
    raise SystemExit(main())
