#!/usr/bin/env python3
"""Resolve the opening's observed head draws to tagged retail POL slots, and
its simulated cloth panels to the ROB_*.POL nodes that own their strips."""

import argparse
from collections import Counter, defaultdict
import math
from pathlib import Path
import struct

from pol_model_inventory import tagged_spans


# Costume byte at actor +0x60 for the six opening pairings.
COSTUMES = {
    0: "AKI", 1: "JAC", 4: "LAU", 10: "TOU", 11: "AIK", 12: "RIK",
    15: "SA2", 16: "KA2", 18: "JE2", 19: "PA2", 20: "WO2", 21: "SU2",
}
RECORD = struct.Struct("<IIII16f")
IDENTITY = struct.Struct("<II")
MAGIC = b"VF3HEAD1"
CLOTH_CAPTURE = struct.Struct("<6I16f")  # ta, costume, node, head, ROB base, vertices, XF
CLOTH_RECORD = struct.Struct("<5I")       # ta, costume, chain head, node, vertices
CLOTH_MAGIC = b"VF3CLTH1"
SHADOW_CAPTURE = struct.Struct("<II9I")  # ta, kind, header words or triangle
SHADOW_GROUP = struct.Struct("<II")      # ta, mode | triangles << 8
SHADOW_VERTEX = struct.Struct("<hhf")    # screen x, y in sixteenths, 1/w
SHADOW_MAGIC = b"VF3SHDW1"


BODY = 0x80000000  # capture offset bit: the model belongs to ROB_*.POL
BODY_SLOT = 0x8000  # track slot bit for the same
FIRST_BODY_ATTACHMENT = 63  # slots below are the skeleton, hands and feet


def model_slots(assets):
    result = {}
    for costume, suffix in COSTUMES.items():
        _, _, aliases = tagged_spans((assets / f"MKAO_{suffix}.POL").read_bytes())
        anchor = next(offset for offset, slots in aliases.items() if 3 in slots)
        result[costume] = {
            offset - anchor: min(slot for slot in slots if slot >= 17)
            for offset, slots in aliases.items()
            if offset > anchor and all(slot >= 17 for slot in slots)
        }
        _, _, aliases = tagged_spans((assets / f"ROB_{suffix}.POL").read_bytes())
        result[costume].update({
            BODY | offset: BODY_SLOT | min(slots)
            for offset, slots in aliases.items()
            if min(slots) >= FIRST_BODY_ATTACHMENT
        })
    return result


def export(capture, assets, output):
    lookups = model_slots(assets)
    stats, callers = defaultdict(Counter), Counter()
    previous = 0
    result = bytearray(MAGIC)
    for record in range(0, len(capture), RECORD.size):
        ta, costume, offset, caller, *matrix = RECORD.unpack_from(capture, record)
        if ta < previous:
            raise ValueError(f"out-of-order frame {ta}")
        previous = ta
        slot = lookups.get(costume, {}).get(offset)
        if slot is None:
            continue
        if not all(map(math.isfinite, matrix)) or matrix[3::4] != [0.0, 0.0, 0.0, 1.0]:
            raise ValueError(f"TA {ta}: invalid world matrix for costume {costume} slot {slot}")
        result.extend(IDENTITY.pack(ta, (costume << 16) | slot))
        result.extend(capture[record + 16:record + RECORD.size])
        stats[costume][slot] += 1
        callers[costume, caller] += 1
    if not stats or not {1, 18, 19, 20} <= stats.keys():
        raise ValueError("capture does not cover Jacky, Jeffry, Pai and Wolf")
    output.write_bytes(result)
    for costume, slots in sorted(stats.items()):
        pcs = ", ".join(f"{caller:08x}" for owner, caller in sorted(callers) if owner == costume)
        print(f"{COSTUMES[costume]} ({costume}): {sum(slots.values())} draws, "
              f"slots {','.join(f'body:{s - BODY_SLOT}' if s & BODY_SLOT else str(s) for s in sorted(slots))}; callers {pcs}")


def export_cloth(capture, assets, output):
    """Node offsets are ROB file offsets. A panel is a node, optionally followed
    by its +0x2c successor, whose strips reuse the first node's vertices."""
    packages, heads = {}, {}
    result, stats = bytearray(CLOTH_MAGIC), Counter()
    position, previous = 0, 0
    while position < len(capture):
        ta, costume, node, _, base, count, *matrix = CLOTH_CAPTURE.unpack_from(capture, position)
        position += CLOTH_CAPTURE.size
        vertices = capture[position:position + count * 24]
        position += count * 24
        if ta < previous or len(vertices) != count * 24:
            raise ValueError(f"TA {ta}: truncated or out-of-order cloth capture")
        previous = ta
        data = packages.get(costume)
        if data is None:
            data = packages[costume] = (assets / f"ROB_{COSTUMES[costume]}.POL").read_bytes()
        offset = node - base
        record = struct.unpack_from("<I", data, offset + 4)[0]
        if struct.unpack_from("<I", data, record + 8)[0] != count:
            raise ValueError(f"TA {ta}: costume {costume} node {offset:#x} is not a POL cloth node")
        if not all(map(math.isfinite, matrix)) or not all(
                map(math.isfinite, struct.unpack(f"<{count * 6}f", vertices))):
            raise ValueError(f"TA {ta}: non-finite cloth data for costume {costume}")
        successor = struct.unpack_from("<I", data, offset + 44)[0]
        if successor:
            heads[costume, successor] = offset
        head = heads.get((costume, offset), offset)
        result.extend(CLOTH_RECORD.pack(ta, costume, head, offset, count))
        result.extend(struct.pack("<16f", *matrix))
        result.extend(vertices)
        stats[costume, head] += 1
    if not stats:
        raise ValueError("capture has no cloth panels")
    output.write_bytes(result)
    for (costume, head), draws in sorted(stats.items()):
        print(f"{COSTUMES[costume]} ({costume}): cloth {head:#x}, {draws} node draws")


def export_shadow(capture, output):
    """Keep what the PVR would rasterize: one record per closed volume group
    (the last header's instruction is 1 include or 2 exclude), with the ISP
    culled and off-screen triangles removed."""
    result = bytearray(SHADOW_MAGIC)
    group, mode, cull, frame, groups, kept = [], 0, 0, 0, 0, 0

    def close():
        nonlocal groups, kept
        if group and mode in (1, 2):
            result.extend(SHADOW_GROUP.pack(frame, mode | len(group) << 8))
            result.extend(b"".join(group))
            groups += 1
            kept += len(group)
            group.clear()

    for offset in range(0, len(capture) - len(capture) % SHADOW_CAPTURE.size, SHADOW_CAPTURE.size):
        ta, kind, *words = SHADOW_CAPTURE.unpack_from(capture, offset)
        if ta < frame:
            raise ValueError(f"TA {ta}: out-of-order shadow capture")
        if kind == 0 or ta != frame:
            close()
        if ta != frame:
            group.clear()
            frame = ta
        if kind == 0:
            mode = words[1] >> 29
            cull = (words[1] >> 27 & 3) ^ 1
            continue
        values = struct.unpack("<9f", struct.pack("<9I", *words))
        if not all(map(math.isfinite, values)):
            raise ValueError(f"TA {ta}: non-finite shadow vertex")
        xs, ys = values[0::3], values[1::3]
        area = (xs[1] - xs[0]) * (ys[2] - ys[0]) - (ys[1] - ys[0]) * (xs[2] - xs[0])
        if (area == 0 or cull == 2 and area < 0 or cull == 3 and area > 0 or
                max(xs) < 0 or min(xs) > 640 or max(ys) < 0 or min(ys) > 480):
            continue
        group.append(b"".join(SHADOW_VERTEX.pack(
            max(-32768, min(32767, round(values[i] * 16))),
            max(-32768, min(32767, round(values[i + 1] * 16))), values[i + 2])
            for i in (0, 3, 6)))
    close()
    if not groups:
        raise ValueError("capture has no shadow volumes")
    output.write_bytes(result)
    print(f"shadows: {groups} volume groups, {kept} triangles")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--assets", type=Path, default=Path("extract/gamedata"))
    parser.add_argument("--cloth", nargs=2, type=Path, metavar=("CAPTURE", "OUTPUT"),
                        help="also convert reference_title_cloth.bin")
    parser.add_argument("--shadow", nargs=2, type=Path, metavar=("CAPTURE", "OUTPUT"),
                        help="also convert reference_title_shadow.bin")
    args = parser.parse_args()
    try:
        export(args.capture.read_bytes(), args.assets, args.output)
        if args.cloth:
            export_cloth(args.cloth[0].read_bytes(), args.assets, args.cloth[1])
        if args.shadow:
            export_shadow(args.shadow[0].read_bytes(), args.shadow[1])
    except (OSError, ValueError, StopIteration, struct.error) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
