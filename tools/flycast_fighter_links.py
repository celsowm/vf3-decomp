#!/usr/bin/env python3
"""Inspect the fighter's first display pass (retail 0x8c0b1550)."""

import argparse
from pathlib import Path
import re
import struct
import subprocess

from aica_state import load_state
from flycast_pol_node_match import DESCRIPTOR_TABLE, address, checked, read_u32
from flycast_ram import ADDRESS_MASK, DEFAULT_IMAGE_ADDRESS, locate_ram, read_ram
from mothead_inspect import parse as mothead_records
from state_ram import entry_ram, entry_registers

# 0x8c0b1828–0x8c0b1880. These rows use separate model selectors.
DIRECT_ROWS = frozenset((1, 5, 9, 14, 17))
POP_ROWS = frozenset((2, 6, 10, 15))
PUSH_BEFORE = frozenset((2, 6))
PUSH_AFTER = frozenset((0, 11))
WRITE_EVENT = re.compile(r"\[vf3write\] TA (\d+) PC ([0-9a-f]+) PR ([0-9a-f]+) "
                         r"([0-9a-f]+)/(\d+) = ([0-9a-f]+)")


def fighter_links(ram, actor):
    mode = read_ram(ram, actor + 0x60, 1)[0]
    model = read_u32(ram, 0x0c10f6d0 + 4 * mode)
    node = read_u32(ram, 0x0c2a1c3c + 4 * model)
    cursor = node
    for row in range(18):
        words = struct.unpack("<13I", read_ram(ram, node, 52)) if node else (0,) * 13
        yield row, node, 0 if row in DIRECT_ROWS else words[1]
        if row in (1, 5, 9):
            if row in (5, 9):
                node = cursor
                words = struct.unpack("<13I", read_ram(ram, node, 52))
            cursor = words[12]
        elif row == 11 and node:
            node = words[11]
            cursor = read_u32(ram, node + 48)
        elif row == 13:
            node = cursor
        elif row not in (14, 16, 17) and node:
            node = words[11]


def indexed_strips(data, start, report=None):
    """Read the first-pass fighter's signed indexed strips."""
    cursor = start
    while True:
        opcode, parameter = struct.unpack_from("<Hh", data, cursor)
        if report:
            report(cursor, opcode, parameter)
        if opcode & 0x8000:
            return
        if opcode == 0:
            cursor += 2
        elif opcode == 0x02:
            cursor += 20
        elif opcode == 0x0e:
            cursor += 16
        elif opcode in (0x08, 0x09, 0x0b):
            cursor += 4
        elif opcode == 0x1b:
            if parameter < 0 or cursor + 4 + parameter > len(data):
                raise ValueError("invalid skip command size")
            cursor += 4 + parameter
        elif opcode in (0x11, 0x13, 0x15):
            cursor += 4
            count, = struct.unpack_from("<H", data, cursor)
            cursor += 2
            stride = 6 if opcode == 0x11 else 2
            for _ in range(count):
                length, = struct.unpack_from("<h", data, cursor)
                cursor += 2
                corners = list(struct.iter_unpack("<3h" if stride == 6 else "<h",
                                                   data[cursor:cursor + abs(length) * stride]))
                if len(corners) != abs(length):
                    raise ValueError("truncated indexed strip")
                cursor += abs(length) * stride
                yield opcode, length, corners
        else:
            raise ValueError(f"command {opcode:04x} at {cursor:#x}, parameter {parameter:#x}")


def verify_native_nodes(ram, pol, links, base, asset, native, archive):
    result = subprocess.run([str(native), "--fighter-links", asset, str(archive)],
                            capture_output=True, text=True, check=True)
    rows = re.findall(r"^row=(\d+) offset=0x([0-9a-f]+) queue=0x([0-9a-f]+)$",
                      result.stdout, flags=re.MULTILINE)
    expected = [(row, node, record) for row, node, record in links if row not in DIRECT_ROWS]
    if len(rows) != len(expected):
        raise ValueError(f"expected {len(expected)} native link rows, got {len(rows)}")
    source_count = 0
    queue = []
    vertex_count = triangle_count = 0
    for (row, node, record), (native_row, offset, flags) in zip(expected, rows):
        offset, flags = int(offset, 16), int(flags, 16)
        queue_flags = (row in POP_ROWS) | ((row in PUSH_BEFORE) << 1) | ((row in PUSH_AFTER) << 2)
        if row != int(native_row) or (node & ADDRESS_MASK) != base + offset or flags != queue_flags:
            raise ValueError(f"attachment {row}: native node or queue flags differ")
        file_record = struct.unpack_from("<I", pol, offset + 4)[0]
        if (record & ADDRESS_MASK) != base + file_record:
            raise ValueError(f"attachment {row}: POL record does not match live address")
        _, vertices, count, commands = struct.unpack_from("<4I", pol, file_record)
        if struct.unpack("<3I", read_ram(ram, record + 4, 12)) != (base + vertices, count, base + commands):
            raise ValueError(f"attachment {row}: vertex and command bounds differ")
        if read_ram(ram, base + vertices, 24 * count) != pol[vertices:vertices + 24 * count]:
            raise ValueError(f"attachment {row}: source vertex words differ")
        command_data = pol[commands:vertices]
        live_commands = read_ram(ram, base + commands, vertices - commands)
        strips = list(indexed_strips(command_data, 0))
        if strips != list(indexed_strips(live_commands, 0)):
            raise ValueError(f"attachment {row}: indexed strips differ")
        if row in POP_ROWS:
            source_count = queue.pop()
        if row in PUSH_BEFORE:
            queue.append(source_count)
        for _, length, corners in strips:
            if any(not -source_count <= corner[0] < count for corner in corners):
                raise ValueError(f"attachment {row}: strip points outside the queue")
            triangle_count += max(0, abs(length) - 2)
        source_count += count
        if row in PUSH_AFTER:
            queue.append(source_count)
        vertex_count += count
    print(f"{asset}: {len(rows)} nodes, {vertex_count} source vertices, {triangle_count} strip triangles verified")


def reference_xf(entry, entry_pc):
    with entry.open("rb") as stream:
        stream.seek(38 * 8)
        marker, *values = struct.unpack("<17Q", stream.read(17 * 8))
    if marker != ((entry_pc << 16) | 0xfa70) or any(value & 0xffff for value in values):
        raise ValueError("missing reference XF matrix")
    return struct.unpack("<16f", struct.pack("<16I", *(value >> 16 for value in values)))


def verify_normal_uv(entry, exit_state, native):
    entry_pc, regs = entry_registers(entry)
    exit_pc, tail_regs = entry_registers(exit_state)
    if (entry_pc & ADDRESS_MASK, exit_pc & ADDRESS_MASK) != (0x0c057062, 0x0c0570a0):
        raise ValueError("expected checkpoints at the projected-normal UV routine's entry and return")
    matrix = reference_xf(entry, entry_pc)
    before = entry_ram(entry)
    after = entry_ram(exit_state)
    source, count = regs[4], regs[6]
    scale, = struct.unpack("<f", read_ram(before, 0x0c16b8a8, 4))
    target = read_u32(before, 0x0c16b8b8)
    if not 0 < count <= 4096 or tail_regs[3] != target + 8 * count:
        raise ValueError("normal UV checkpoints have inconsistent output bounds")

    packed_uvs = read_ram(after, target, 8 * count)
    vertices = read_ram(before, source, 24 * count)
    lines = [f"{scale:.9g} {count}", " ".join(f"{value:.9g}" for value in matrix)]
    for index, (*_, nx, ny, nz) in enumerate(struct.iter_unpack("<6f", vertices)):
        packed, = struct.unpack_from("<I", packed_uvs, 8 * index)
        lines.append(f"{nx:.9g} {ny:.9g} {nz:.9g} {packed:08x}")
    result = subprocess.run([str(native), "--normal-uv"], capture_output=True, text=True,
                            input="\n".join(lines) + "\n", check=True)
    print(result.stdout.strip())


def verify_hand_pose(capture, native):
    def checkpoint(pc, index):
        path = capture / f"reference_state.bin.{pc:08x}.{index:06d}"
        actual_pc, regs = entry_registers(path)
        if (actual_pc & ADDRESS_MASK) != pc:
            raise ValueError(f"unexpected PC at {path}")
        return path, actual_pc, regs

    def floats(values):
        return " ".join(f"{value:.9g}" for value in values)

    for index in range(4):
        entry, _, regs = checkpoint(0x0c091c22, index)
        ram = entry_ram(entry)
        actor, hand, wrist, mirror_flag = regs[4:8]
        selectors = struct.unpack("<16H", read_ram(ram, read_u32(ram, hand + 0xa4), 32))
        geometry = struct.unpack("<25f", read_ram(ram, read_u32(ram, hand + 0xa8), 100))
        turns = struct.unpack("<25h", read_ram(ram, hand + 0x68, 50))
        lines = [str(int(mirror_flag == 0)), floats(struct.unpack("<16f", read_ram(ram, wrist, 64)))]
        for finger in range(5):
            origin = geometry[3 * finger:3 * finger + 3]
            lengths = geometry[15 + 2 * finger:17 + 2 * finger]
            angles = turns[5 * finger:5 * finger + 5]
            lines.append(floats(origin + lengths) + " " + " ".join(map(str, angles)))

        sites = [(0x0c091c74, index)] + [
            (pc, index * 5 + finger) for finger in range(5)
            for pc in (0x0c091cf6, 0x0c091d14, 0x0c091d32)]
        for selector, (pc, hit) in zip(selectors, sites):
            state, actual_pc, draw_regs = checkpoint(pc, hit)
            if (draw_regs[4] & 0xffff) != selector or draw_regs[15] != regs[15] - 76:
                raise ValueError(f"draw checkpoint {state} is outside the captured hand")
            lines.append(floats(reference_xf(state, actual_pc)))
        result = subprocess.run([str(native), "--hand-matrices"], capture_output=True, text=True,
                                input="\n".join(lines) + "\n", check=False)
        print(f"actor {actor:#010x}, wrist {wrist - actor:#x}: {result.stdout.strip()}")
        result.check_returncode()


def verify_hand_turns(capture, native):
    entry = capture / "reference_state.bin"
    pc, regs = entry_registers(entry)
    if (pc & ADDRESS_MASK) != 0x0c091de8:
        raise ValueError("hand turn checkpoint must be at the update entry")
    hand = regs[4] & ADDRESS_MASK
    record = bytearray(read_ram(entry_ram(entry), hand, 164))
    cases = []
    pending = None
    for match in WRITE_EVENT.finditer((capture / "run.log").read_text(encoding="utf-8", errors="replace")):
        pc, pr, address = (int(match[i], 16) & ADDRESS_MASK for i in range(2, 5))
        width, value = int(match[5]), int(match[6], 16)
        offset = address - hand
        checked(offset, width, len(record), "hand write")
        if (pc, pr, offset, width) == (0x0c091e08, 0x0c091dd6, 156, 4):
            if pending is not None:
                raise ValueError("previous hand update did not emit every angle")
            phase, step = struct.unpack_from("<2f", record, 156)
            expected, = struct.unpack("<f", struct.pack("<I", value))
            start, target = struct.unpack_from("<26h", record), struct.unpack_from("<26h", record, 52)
            pending = [f"{phase:.9g} {step:.9g} {expected:.9g}"]
            pending += [f"{a} {b}" for a, b in zip(start, target)]
        elif (pc, pr) == (0x0c091e40, 0x0c091dd6):
            if pending is None or width != 2 or offset != 104 + (len(pending) - 27) * 2:
                raise ValueError("hand update angle writes are out of order")
            pending.append(str(struct.unpack("<h", struct.pack("<H", value))[0]))
            if offset == 154:
                cases.append("\n".join(pending))
                pending = None
        record[offset:offset + width] = value.to_bytes(width, "little")

    if not cases:
        raise ValueError("no complete hand updates in the write log")
    result = subprocess.run([str(native), "--hand-turns"], capture_output=True, text=True,
                            input=f"{len(cases)}\n" + "\n".join(cases) + "\n", check=True)
    print(result.stdout.strip())


def verify_hand_event(entry, writes, ta, image_path, mothead_path, native):
    pc, regs = entry_registers(entry)
    if (pc & ADDRESS_MASK) != 0x0c0aeb76:
        raise ValueError("expected hand event dispatch checkpoint")
    ram = entry_ram(entry)
    actor = regs[4]
    kind, = read_ram(ram, actor + 0x61, 1)
    swapped = bool(read_u32(ram, actor) & 0x02000000)
    event_ptr = read_u32(ram, regs[6] + 8)
    motion_id, = struct.unpack("<H", read_ram(ram, actor + 0x3c, 2))
    mothead = mothead_path.read_bytes()
    _, _, _, rows, _ = mothead_records(mothead)
    row = next((item for item in rows if motion_id - 1 in item["table_rows"]), None)
    if row is None:
        raise ValueError(f"no MOTHEAD record for motion {motion_id:#x}")
    captured = read_ram(ram, event_ptr, 14)
    at = mothead.find(captured, row["offset"], row["end"])
    if at < 0 or mothead.find(captured, at + 1, row["end"]) >= 0:
        raise ValueError(f"live event is not unique in MOTHEAD row {motion_id - 1}")
    event = mothead[at:at + 7]
    hand_index = int(bool(event[3]) == swapped)
    hand = (actor + (0x217c if hand_index else 0x20c8)) & ADDRESS_MASK

    image = image_path.read_bytes()
    def angles_at(address):
        offset = (address & ADDRESS_MASK) - DEFAULT_IMAGE_ADDRESS
        checked(offset, 52, len(image), "hand pose row")
        data = image[offset:offset + 52]
        if data != read_ram(ram, address, 52):
            raise ValueError(f"hand pose row at {address:#x} differs from the disc image")
        return struct.unpack("<26h", data)

    endpoints = [angles_at(read_u32(ram, hand + offset)) for offset in (0xac, 0xb0)]
    presets = [angles_at(read_u32(ram, 0x0c0fb950 + index * 4)) for index in range(4)]
    current = struct.unpack("<26h", read_ram(ram, hand + 104, 52))
    trace = writes.read_text(encoding="utf-8", errors="replace")
    bank = {}
    for match in WRITE_EVENT.finditer(trace):
        if int(match[1]) != ta:
            continue
        pc, pr, address = (int(match[i], 16) & ADDRESS_MASK for i in range(2, 5))
        if hand <= address < hand + 164:
            key = (pc, pr, address - hand)
            if key in bank:
                raise ValueError(f"ambiguous hand write at TA {ta}, {key}")
            bank[key] = int(match[6], 16)

    def words(pc, pr, offset):
        return [struct.unpack("<h", struct.pack("<H", bank[pc, pr, offset + 2 * i]))[0]
                for i in range(26)]

    step, = struct.unpack("<f", struct.pack("<I", bank[0x0c0aebea, 0x0c0aebcc, 160]))
    tick_return = 0x0c091dde if hand_index else 0x0c091dd6
    phase, = struct.unpack("<f", struct.pack("<I", bank[0x0c091e08, tick_return, 156]))
    if bank[0x0c0aebf2, 0x0c0aebcc, 156] != 0:
        raise ValueError("hand event did not reset the blend phase")
    expected = [words(0x0c091e56, 0x0c0aebcc, 0), words(0x0c091e40, 0x0c0aec5c, 52),
                words(0x0c091e40, tick_return, 104)]
    lines = [" ".join(f"{value:02x}" for value in event),
             f"{kind} {int(swapped)} {hand_index} {step:.9g} {phase:.9g}"]
    lines += [" ".join(map(str, values)) for values in (current, *expected, *endpoints, *presets)]
    result = subprocess.run([str(native), "--hand-event"], capture_output=True, text=True,
                            input="\n".join(lines) + "\n", check=True)
    print(f"TA {ta} motion {motion_id:#x} MOTHEAD offset {at:#x}: {result.stdout.strip()}")


def tagged_slot_map(pol, ram, base):
    header = struct.unpack_from("<6I", pol)
    live = struct.unpack("<6I", read_ram(ram, base, 24))
    if live != (header[0] | 0x80, *header[1:4], base + header[4], base + header[5]):
        raise ValueError(f"POL header does not match relocated data at {base:#x}")
    count = header[3] & 0xffff
    checked(header[4], count * 4, len(pol), "tagged slot table")
    return {index: (offset & ~1) for index, (offset,) in enumerate(
        struct.iter_unpack("<I", pol[header[4]:header[4] + count * 4])) if offset & 1}


def selected_mesh_count(ram, pol, base, offset):
    cursor = offset + 24
    meshes = 0
    while True:
        checked(cursor, 8, len(pol), "mesh or terminator")
        if struct.unpack_from("<I", pol, cursor)[0] == 0:
            if read_u32(ram, base + cursor) != 0:
                raise ValueError("tagged model terminator differs")
            return meshes
        checked(cursor, 80, len(pol), "mesh header")
        size, = struct.unpack_from("<I", pol, cursor + 76)
        if size != read_u32(ram, base + cursor + 76):
            raise ValueError("tagged mesh size differs")
        start = cursor + 80
        checked(start, size, len(pol), "mesh payload")
        if pol[start:start + size] != read_ram(ram, base + start, size):
            raise ValueError(f"tagged mesh payload differs at {start:#x}")
        meshes += 1
        cursor = start + size


def verify_title_parts(ram, image, actor, body_path, body, body_base, native, archive):
    costume = body_path.stem.removeprefix("ROB_")
    head_path = body_path.with_name(f"MKAO_{costume}.POL")
    head = head_path.read_bytes()
    selectors = struct.unpack("<18I", read_ram(ram, actor + 0x6c, 72))

    def pointer(selector):
        return read_u32(ram, DESCRIPTOR_TABLE + selector * 4) & ADDRESS_MASK

    head_table, = struct.unpack_from("<I", head, 16)
    head_offset, = struct.unpack_from("<I", head, head_table + 3 * 4)
    head_base = pointer(selectors[1]) - (head_offset & ~1)
    body_offsets = tagged_slot_map(body, ram, body_base)
    head_offsets = tagged_slot_map(head, ram, head_base)
    start_slot = 64 if costume == "AIK" else 50
    result = subprocess.run([str(native), "--title-parts", costume, str(start_slot), str(archive)],
                            capture_output=True, text=True, check=True)
    queued = re.findall(r"^row=(\d+) asset=(\w+\.POL) slot=(\d+)$", result.stdout, re.MULTILINE)
    if len(queued) != len(result.stdout.splitlines()) or any(
            not 0 <= int(row) < len(selectors) or asset not in (head_path.name, body_path.name)
            for row, asset, _slot in queued):
        raise ValueError("unexpected native part queue output")
    for row, selector in enumerate(selectors):
        native_slots = {(asset, int(slot)) for attached, asset, slot in queued if int(attached) == row}
        if selector == 0xffffffff:
            if native_slots:
                raise ValueError(f"attachment {row}: native queue drew an empty selector")
            continue
        if len(native_slots) != 1:
            raise ValueError(f"attachment {row}: expected one selected native slot")
        asset, slot = next(iter(native_slots))
        pol, base, offsets = (head, head_base, head_offsets) if asset == head_path.name else (
            body, body_base, body_offsets)
        offset = offsets[slot]
        if pointer(selector) != base + offset:
            raise ValueError(f"attachment {row}: native slot differs from live selector {selector:#x}")
        live_meshes = selected_mesh_count(ram, pol, base, offset)
        if sum(int(attached) == row for attached, _, _ in queued) != live_meshes:
            raise ValueError(f"attachment {row}: native mesh count differs from live slot")

    hand_meshes = 0
    rig_addresses = set()
    for start_slot, chain in ((1, 0x20c8), (17, 0x217c)):
        chain_table = read_u32(ram, actor + chain + 0xa4)
        rig = read_u32(ram, actor + chain + 0xa8) & ADDRESS_MASK
        offset = rig - DEFAULT_IMAGE_ADDRESS
        checked(offset, 100, len(image), "hand geometry")
        if read_ram(ram, rig, 100) != image[offset:offset + 100]:
            raise ValueError(f"hand geometry at {rig:#x} differs from the disc image")
        rig_addresses.add(rig)
        chain_selectors = struct.unpack("<16H", read_ram(ram, chain_table, 32))
        for slot, selector in enumerate(chain_selectors, start_slot):
            offset = body_offsets[slot]
            if pointer(selector) != body_base + offset:
                raise ValueError(f"hand-chain slot {slot} differs from live selector {selector:#x}")
            hand_meshes += selected_mesh_count(ram, body, body_base, offset)
    print(f"{costume}: {sum(selector != 0xffffffff for selector in selectors)} queued attachments ({len(queued)} meshes), "
          f"32 hand-chain slots ({hand_meshes} meshes) match live payloads; "
          f"disc hand geometry {', '.join(f'{rig:#x}' for rig in sorted(rig_addresses))}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("state", type=Path)
    parser.add_argument("--actor", type=address)
    parser.add_argument("--image", type=Path, default=Path("extract/exe/1ST_READ.unsc.bin"))
    parser.add_argument("--pol", type=Path, help="compare live vertex records with this POL")
    parser.add_argument("--commands", type=int, default=0, help="dump this many command halfwords")
    parser.add_argument("--strips", action="store_true", help="decode raw POL indexed strips")
    parser.add_argument("--opcodes", action="store_true", help="show indexed stream command offsets")
    parser.add_argument("--queue", action="store_true",
                        help="show the source attachment rows of signed references")
    parser.add_argument("--rows", type=int, nargs="+", help="select attachment rows")
    parser.add_argument("--basis", action="store_true", help="show the attachment matrix")
    verifier = parser.add_mutually_exclusive_group()
    verifier.add_argument("--verify-native", type=Path, metavar="VFA",
                          help="compare the native node reader against the live node offsets and vertex records")
    verifier.add_argument("--normal-uv-exit", type=Path,
                          help="compare native UVs against a projector entry and return checkpoint")
    verifier.add_argument("--verify-title-parts", type=Path, metavar="VFA",
                          help="compare queued title parts and hand-chain slots with relocated models")
    verifier.add_argument("--verify-hand-pose", action="store_true",
                          help="compare SDK-style wrist and finger transforms with four captured hands")
    verifier.add_argument("--verify-hand-turns", action="store_true",
                          help="compare hand blends against every complete update in a write capture")
    verifier.add_argument("--verify-hand-event", nargs=2, metavar=("WRITE_LOG", "TA"),
                          help="compare one MOTHEAD event and its first tick with a captured hand")
    parser.add_argument("--mothead", type=Path, default=Path("extract/gamedata/MOTHEAD.BIN"))
    parser.add_argument("--native-dump", type=Path, default=Path("build/vf3nativeviewtest.exe"))
    args = parser.parse_args()
    if args.verify_hand_event:
        log, ta = args.verify_hand_event
        try:
            verify_hand_event(args.state, Path(log), int(ta), args.image, args.mothead, args.native_dump)
        except subprocess.CalledProcessError as error:
            parser.error(error.stderr.strip() or str(error))
        except (OSError, ValueError, KeyError, struct.error) as error:
            parser.error(str(error))
        return
    if args.verify_hand_turns:
        try:
            verify_hand_turns(args.state, args.native_dump)
        except subprocess.CalledProcessError as error:
            parser.error(error.stderr.strip() or str(error))
        except (OSError, ValueError, struct.error) as error:
            parser.error(str(error))
        return
    if args.verify_hand_pose:
        try:
            verify_hand_pose(args.state, args.native_dump)
        except (subprocess.CalledProcessError, OSError, ValueError, struct.error) as error:
            parser.error(str(error))
        return
    if args.normal_uv_exit:
        try:
            verify_normal_uv(args.state, args.normal_uv_exit, args.native_dump)
        except subprocess.CalledProcessError as error:
            parser.error(error.stderr.strip() or str(error))
        except (OSError, ValueError, struct.error) as error:
            parser.error(str(error))
        return
    if args.actor is None:
        parser.error("fighter inspection requires --actor")
    if args.strips and not args.pol:
        parser.error("--strips requires --pol")
    if args.queue and (not args.strips or args.rows):
        parser.error("--queue requires --strips and the full attachment traversal")
    if (args.verify_native or args.verify_title_parts) and not args.pol:
        parser.error("native verification requires --pol")
    image = args.image.read_bytes()
    _, ram, _ = locate_ram(load_state(str(args.state)), image, DEFAULT_IMAGE_ADDRESS, None)
    pol = args.pol.read_bytes() if args.pol else None
    links = list(fighter_links(ram, args.actor))
    if pol:
        slots = struct.unpack_from("<I", pol, 0x10)[0]
        first_slot = struct.unpack_from("<I", pol, slots)[0]
        first_node = struct.unpack_from("<I", pol, first_slot)[0]
        base = (links[0][1] & ADDRESS_MASK) - first_node
    if args.verify_native:
        try:
            verify_native_nodes(ram, pol, links, base, args.pol.name, args.native_dump, args.verify_native)
        except subprocess.CalledProcessError as error:
            parser.error(error.stderr.strip() or str(error))
        except (OSError, ValueError, struct.error) as error:
            parser.error(str(error))
        return
    if args.verify_title_parts:
        try:
            verify_title_parts(ram, image, args.actor, args.pol, pol, base, args.native_dump, args.verify_title_parts)
        except subprocess.CalledProcessError as error:
            parser.error(error.stderr.strip() or str(error))
        except (OSError, KeyError, ValueError, struct.error) as error:
            parser.error(str(error))
        return
    table = read_u32(ram, 0x0c16b88c)
    print(f"GBR callbacks +16 {read_u32(ram, 0x0c16b890):08x}, "
          f"+20 {read_u32(ram, 0x0c16b894):08x}, command table {table:08x}")
    if table:
        print("dispatch " + " ".join(f"{i:02x}:{read_u32(ram, table + 4*i):08x}"
                                     for i in range(32)))
    source_rows = []
    queue_stack = []
    for row, node, record in links:
        if args.rows and row not in args.rows:
            continue
        print(f"{row:2}: node {node:08x} record {record:08x}", end="")
        if record & 0x0f000000 and not record & 1:
            fields = struct.unpack("<8I", read_ram(ram, record, 32))
            print("  " + " ".join(f"{word:08x}" for word in fields), end="")
            vertices, count, commands = fields[1:4]
            if pol:
                at = vertices - base
                live = read_ram(ram, vertices, 24 * count)
                equal = sum(live[i:i + 24] == pol[at+i:at+i + 24]
                            for i in range(0, len(live), 24))
                print(f"  POL vertices {equal}/{count}", end="")
                if args.strips:
                    def report(cursor, opcode, parameter):
                        print(f"\n    {cursor:05x}: {opcode:04x} {parameter & 0xffff:04x}",
                              end="")
                        if opcode == 2:
                            print(f" TSP={read_u32(ram, base + cursor + 12):08x}"
                                  f" TCW={read_u32(ram, base + cursor + 16):08x}", end="")
                    strips = list(indexed_strips(pol, commands - base,
                                                 report if args.opcodes else None))
                    live_commands = read_ram(ram, commands, vertices - commands)
                    if list(indexed_strips(live_commands, 0)) != strips:
                        raise ValueError(f"live and file strips differ for row {row}")
                    if args.queue:
                        if row in POP_ROWS:
                            del source_rows[queue_stack.pop():]
                        base_index = len(source_rows)
                        if row in PUSH_BEFORE:
                            queue_stack.append(base_index)
                        source_rows.extend([row] * count)
                        if row in PUSH_AFTER:
                            queue_stack.append(len(source_rows))
                        used_rows = set()
                        for _, _, corners in strips:
                            for index, *_ in corners:
                                index += base_index
                                if not 0 <= index < len(source_rows):
                                    raise ValueError(f"queue index out of bounds for row {row}")
                                used_rows.add(source_rows[index])
                        print(f"\n    queue base {base_index}, source rows {sorted(used_rows)}", end="")
                    for opcode in sorted({opcode for opcode, _, _ in strips}):
                        group = [(length, corners) for op, length, corners in strips
                                 if op == opcode]
                        indices = [corner[0] for _, strip in group for corner in strip]
                        triangles = sum(max(0, abs(length) - 2) for length, _ in group)
                        print(f"\n    {opcode:02x}: {len(group)} strips, {triangles} triangles, "
                              f"indices {min(indices)}..{max(indices)}, "
                              "index records match live", end="")
            if args.commands:
                words = struct.unpack(f"<{args.commands}H",
                                       read_ram(ram, commands, 2 * args.commands))
                print("\n    " + " ".join(f"{word:04x}" for word in words), end="")
        print()
        if args.basis:
            matrix = struct.unpack("<16f", read_ram(ram, args.actor + 0x180 + 64 * row, 64))
            print("    " + " ".join(f"{value:.5f}" for value in matrix))


if __name__ == "__main__":
    main()
