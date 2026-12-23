#!/usr/bin/env python3
"""Print the CPU AI's inputs from snapshots taken at its step entry (0x8C08B832, the
second fighter's).

Snapshots come from flycast_capture.py:
  --reference-state-pc-series 0x8c08b832:40:0 --reference-state-limit 30
"""

from array import array
from pathlib import Path
import struct
import sys

HEADER_WORDS = 59  # registers, XF and the one-window descriptor
RAM_BASE = 0x0C000000


def load(path: Path):
    words = array("Q")
    words.frombytes(path.read_bytes())
    registers = [value & 0xFFFFFFFF for value in words[1:38]]
    ram = array("I", (value & 0xFFFFFFFF for value in words[HEADER_WORDS:])).tobytes()
    return registers, ram


def read(ram: bytes, address: int, size: int = 4) -> int:
    offset = (address & 0x1FFFFFFF) - RAM_BASE
    return int.from_bytes(ram[offset:offset + size], "little")


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    for path in sorted(Path(sys.argv[1]).glob("reference_state.bin*")):
        registers, ram = load(path)
        brain, pr = registers[4], registers[16]
        me, foe = read(ram, 0x0C29BB98), read(ram, 0x0C29BB94)
        print(f"{path.name}: brain {brain:08x} pr {pr:08x} self {me:08x} foe {foe:08x} "
              f"phase {read(ram, 0x0C29B864):08x}/{read(ram, 0x0C29B868):08x} "
              f"mode {read(ram, 0x0C29BB75, 1)} stage {read(ram, 0x0C29BB7A, 1)} "
              f"sys {read(ram, 0x0C29BCCC):08x} stop {read(ram, 0x0C29BCC0):08x} "
              f"rank {read(ram, 0x0C29BCEF, 1)} seed {read(ram, 0x0C29BD74):08x}")
        if RAM_BASE <= (brain & 0x1FFFFFFF) < RAM_BASE + len(ram) - 0x90:
            odds = list(ram[(brain + 46 & 0x1FFFFFFF) - RAM_BASE:][:16])
            print(f"    setting {read(ram, brain + 79, 1)} odds {odds} "
                  f"behaviour {read(ram, brain + 64, 1)} pad {read(ram, me + 0x1B80, 1):02x} "
                  f"distance {struct.unpack('<f', struct.pack('<I', read(ram, me + 0x5C)))[0]:.2f}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
