"""Compare the native ST09 draw list and bird animation with Flycast."""

import argparse
from pathlib import Path
import struct
import subprocess
import tempfile

from pol_model_inventory import tagged_spans


IDENTITY_WORDS = tuple("3f800000" if index % 5 == 0 else "00000000" for index in range(16))


def slot_offsets(path):
    _, _, aliases = tagged_spans(path.read_bytes())
    return {slot: offset for offset, slots in aliases.items() for slot in slots}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("draws", type=Path)
    parser.add_argument("--ta", type=int, default=824)
    parser.add_argument("--first-tick", type=int, default=15,
                        help="updates since the flock constructor at the first TA frame")
    parser.add_argument("--assets", type=Path, default=Path("extract/gamedata"))
    parser.add_argument("--exe", type=Path, default=Path("build/play/vf3nativeviewtest.exe"))
    args = parser.parse_args()

    floors, birds = {}, {}
    with args.draws.open() as stream:
        for line in stream:
            frame, model, address, caller, _, _, *words = line.split()
            frame, model, address = int(frame), int(model), int(address, 16)
            if frame < args.ta:
                continue
            if caller == "0c0c71e4":
                if tuple(words) != IDENTITY_WORDS:
                    parser.exit(1, f"TA {frame}: floor selector {model} has a nonidentity transform\n")
                floors.setdefault(frame, []).append((model - 0xf01, address))
            elif caller == "0c089b02":
                matrix = struct.unpack(">16f", bytes.fromhex("".join(words)))
                birds.setdefault(frame, []).append((model - 0xf20, address, matrix))

    frames = sorted(birds)
    if not frames or frames != list(range(args.ta, frames[-1] + 1)) or sorted(floors) != frames:
        parser.exit(1, "Expected consecutive TA frames containing ST09 floor and bird draws\n")
    floor_offsets = slot_offsets(args.assets / "ST09.POL")
    env_offsets = slot_offsets(args.assets / "ST09_E.POL")
    for frame in frames:
        floor = floors[frame]
        if [slot for slot, _ in floor] != sorted(floor_offsets):
            parser.exit(1, f"TA {frame}: incorrect floor slot order\n")
        if len({address - floor_offsets[slot] for slot, address in floor}) != 1:
            parser.exit(1, f"TA {frame}: incorrect floor slot offsets\n")
        flock = birds[frame]
        if len(flock) != 32 or len({address - env_offsets[slot] for slot, address, _ in flock}) != 1:
            parser.exit(1, f"TA {frame}: incorrect bird slot offsets or count\n")

    with tempfile.TemporaryDirectory() as temp:
        replay = Path(temp) / "st09-birds.txt"
        with replay.open("w") as target:
            print(args.first_tick, len(frames), file=target)
            for frame in frames:
                for slot, _, matrix in birds[frame]:
                    print(slot, *matrix, file=target)
        subprocess.run([str(args.exe.resolve()), "--st09-birds", str(replay)], check=True)
    print(f"ST09: {len(floor_offsets)} floor slots at identity in {len(frames)} consecutive TA frames")


if __name__ == "__main__":
    main()
