#!/usr/bin/env python3
"""Verify the shared fighter dimensions and the attached Wolf hat matrix."""

import argparse
from pathlib import Path
import re

from aica_state import load_state
from mt_state_match import DEFAULT_IMAGE_ADDRESS, locate_ram


def check_rig(states, image):
    sources = {0: 0x11D4F8, 7: 0x11D360}
    for path in states:
        _, ram, _ = locate_ram(load_state(str(path)), image, DEFAULT_IMAGE_ADDRESS, None)
        seen = set()
        for actor in (0x1FEFE4, 0x20138C):
            kind = ram[actor + 0x61]
            source = sources[kind]
            if ram[actor + 0xC0:actor + 0x180] != ram[source:source + 192]:
                raise ValueError(f"{path}: fighter kind {kind} has different dimension words")
            seen.add(kind)
        if seen != sources.keys():
            raise ValueError(f"{path}: expected both Akira and Wolf")
        print(f"{path.name}: both actor dimension blocks match all 48 words")


def hat_sample(path):
    log = path.read_text(encoding="utf-8")
    head = re.search(r"^title matrices actor=1 (.+)$", log, re.MULTILINE)
    hat = re.search(r"^title head costume=20 slot=20 (.+)$", log, re.MULTILINE)
    if not head or not hat:
        raise ValueError(f"{path}: expected Wolf's head and MKAO_WO2 slot 20")
    return tuple(map(float, head[1].split()))[16:32], tuple(map(float, hat[1].split()))


def multiply(a, b):
    return tuple(sum(a[4 * k + r] * b[4 * c + k] for k in range(4))
                 for c in range(4) for r in range(4))


def check_hat(paths):
    parent, hat = hat_sample(paths[0])
    # Orthonormal rotation inverse and translation in the parent's basis.
    local = tuple(
        sum(parent[4 * r + k] * (hat[4 * c + k] - (parent[12 + k] if c == 3 else 0))
            for k in range(3)) if r < 3 else float(c == 3)
        for c in range(4) for r in range(4)
    )
    print("Wolf hat local matrix")
    for i in range(0, 16, 4):
        print("  " + ", ".join(f"{x:.9g}" for x in local[i:i + 4]))
    for path in paths:
        parent, hat = hat_sample(path)
        errors = [abs(a - b) for a, b in zip(multiply(parent, local), hat)]
        print(f"{path.name}: max rotation delta {max(errors[:12]):.4g}, "
              f"max translation delta {max(errors[12:15]):.4g} world units")
        if max(errors) > 1e-5:
            raise ValueError(f"{path}: the hat is outside the measured attached-pose tolerance")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", type=Path, default=Path("extract/exe/1ST_READ.unsc.bin"))
    parser.add_argument("--fight-state", type=Path, nargs="+")
    parser.add_argument("--hat-log", type=Path, nargs="+", help="first log supplies the local matrix")
    args = parser.parse_args()
    if not (args.fight_state or args.hat_log):
        parser.error("provide --fight-state, --hat-log or both")
    if args.fight_state:
        check_rig(args.fight_state, args.image.read_bytes())
    if args.hat_log:
        check_hat(args.hat_log)


if __name__ == "__main__":
    main()
