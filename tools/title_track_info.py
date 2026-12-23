#!/usr/bin/env python3
"""Summarize the opening's captured tracks.

  shadow build/vf3_assets.vfa.title-shadow [--frame TA ...]
      volume groups, triangles and screen box per TA frame.
  cloth .../reference_title_cloth.bin [ASSETS]
      each panel node: costume, ROB offset, vertex count, TA span, and with
      the ROB_*.POL directory, its vertex array, strip command and successor.
  attachments .../reference_title_hair.bin ASSETS
      captured records whose node is no known head slot, so the export drops
      them; "slots" lists the MKAO slots when the node has a model there.
"""

import argparse
import collections
from pathlib import Path
import re
import struct

from pol_model_inventory import tagged_spans
from title_head_parts import COSTUMES, RECORD, model_slots
from title_travel import MARKER


def shadow(args):
    data = args.track.read_bytes()
    if data[:8] != b"VF3SHDW1":
        raise SystemExit("not a packed shadow track")
    frames, offset = collections.defaultdict(list), 8
    while offset < len(data):
        frame, group = struct.unpack_from("<II", data, offset)
        count = group >> 8
        frames[frame].append((group & 255, [struct.unpack_from("<hhfhhfhhf", data, offset + 8 + 24 * i)
                                            for i in range(count)]))
        offset += 8 + 24 * count
    print(f"{len(frames)} frames, TA {min(frames)}..{max(frames)}")
    for frame in args.frame or []:
        groups = frames.get(frame, [])
        triangles = [t for _, group in groups for t in group]
        xs = [t[i] / 16 for t in triangles for i in (0, 3, 6)]
        ys = [t[i] / 16 for t in triangles for i in (1, 4, 7)]
        box = f"box {min(xs):.0f} {min(ys):.0f} {max(xs):.0f} {max(ys):.0f}" if xs else ""
        modes = dict(collections.Counter(mode for mode, _ in groups))
        print(f"TA {frame}: groups {len(groups)} modes {modes} triangles {len(triangles)} {box}")


def cloth(args):
    data = args.track.read_bytes()
    panels, offset = collections.OrderedDict(), 0
    while offset < len(data):
        frame, costume, node, anchor, body, count = struct.unpack_from("<6I", data, offset)
        panels.setdefault((costume, node, body, count), []).append(frame)
        offset += 24 + 64 + 24 * count
    for (costume, node, body, count), frames in panels.items():
        line = (f"{COSTUMES[costume]} node ROB+0x{node - body:x} vertices {count} "
                f"records {len(frames)} TA {frames[0]}..{frames[-1]}")
        if args.assets:
            model = (args.assets / f"ROB_{COSTUMES[costume]}.POL").read_bytes()
            relative = node - body
            if 0 <= relative < len(model) - 64:
                record = struct.unpack_from("<I", model, relative + 4)[0]
                vertices, _, command = struct.unpack_from("<3I", model, record + 4)
                successor = struct.unpack_from("<I", model, relative + 0x2c)[0]
                line += (f" record 0x{record:x} array 0x{vertices:x} strips 0x{command:x} "
                         f"next 0x{successor:x}")
        print(line)


def attachments(args):
    data = args.track.read_bytes()
    names = {}
    for costume, suffix in COSTUMES.items():
        _, _, starts = tagged_spans((args.assets / f"MKAO_{suffix}.POL").read_bytes())
        anchor = next(start for start, slots in starts.items() if 3 in slots)
        names[costume] = {start - anchor: sorted(slots) for start, slots in starts.items()}
    mapped = model_slots(args.assets)
    dropped = collections.Counter()
    for offset in range(0, len(data) - len(data) % RECORD.size, RECORD.size):
        _, costume, node, caller = RECORD.unpack_from(data, offset)[:4]
        if node not in mapped.get(costume, {}):
            dropped[costume, caller, node] += 1
    for (costume, caller, node), count in sorted(dropped.items()):
        print(f"{COSTUMES.get(costume, costume)} caller 0x{caller:08x} node {node:#x} "
              f"records {count} slots {names.get(costume, {}).get(node)}")


def av(args):
    with args.travel.open("rb") as source:
        magic, count = struct.unpack("<8sI", source.read(12))
        if not magic.startswith(b"VF3TRVL") or count != 6:
            raise ValueError("expected a six-pair travel sidecar")
        lengths = struct.unpack(f"<{count}I", source.read(count * 4))

    keys, markers = [], {}
    first_card = None
    key_on = re.compile(r"\[vf3aica\] key-on sample (\d+) .*?address ([0-9a-f]+)")
    with args.track.open(encoding="utf-8", errors="replace") as source:
        for line in source:
            if match := MARKER.search(line):
                ta, cycles, state, substate = map(int, match.groups())
                markers[ta] = cycles
                if (state, substate) == (3, 7):
                    first_card = ta
                    break
            elif match := key_on.search(line):
                # BGM_VAN is resident here in the cold boot (sound_bgm.md).
                sample, address = int(match[1]), int(match[2], 16)
                if 0x086e50 <= address < 0x086e50 + 1014948:
                    keys.append(sample)

    if first_card is None or not keys:
        raise ValueError("capture needs the title card marker and music key-ons")
    # The sidecar indexes the frame before the capture's list marker.
    ta = 150
    first_cycle = markers[ta]
    for pair, length in enumerate(lengths, 1):
        print(f"pair {pair} at {(markers[ta] - first_cycle) / 200_000_000:.3f} emulated s (TA {ta})")
        ta += length
    print(f"card at {(markers[first_card] - first_cycle) / 200_000_000:.3f} emulated s (TA {first_card})")
    print(f"music key-ons span {(keys[-1] - keys[0]) / 44100:.3f} audio s")


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    for function in (shadow, cloth, attachments):
        command = commands.add_parser(function.__name__)
        command.set_defaults(run=function)
        command.add_argument("track", type=Path)
        if function is shadow:
            command.add_argument("--frame", type=int, nargs="+")
        else:
            command.add_argument("assets", type=Path, nargs="?" if function is cloth else None)
    sync = commands.add_parser("av", help="report visual and audio markers in a cold Flycast log")
    sync.set_defaults(run=av)
    sync.add_argument("track", type=Path)
    sync.add_argument("travel", type=Path)
    args = parser.parse_args()
    args.run(args)


if __name__ == "__main__":
    main()
