#!/usr/bin/env python3
"""Print what a fight snapshot holds: the two fighters and the round state.

    python tools/snapshot_info.py extract/analysis/*/reference_state.bin.*

A snapshot is what `tools/flycast_capture.py --reference-state-pc-series` writes:
a stream of 64-bit records, the low 32 bits of each carrying the value (format
read by vf3_native_load_snapshot, src/fight/native_tick.c)."""
import struct
import sys

RAM_BASE, RAM_LEN = 0x0C000000, 0x1000000
ACTOR_POINTERS = 0x0C29BB94
GAME_FLAGS = 0x0C29B868  # & 0x0F000000: the fighters cannot act


def load_ram(path):
    """The 16 MiB of main RAM at the first recorded entry, or None."""
    with open(path, "rb") as f:
        data = f.read()
    records = len(data) // 8

    def rec(i):
        return struct.unpack_from("<Q", data, 8 * i)[0]

    i = 0
    while i < records:
        value = rec(i)
        marker = value & 0xFFFF
        i += 1
        if not value >> 16 or marker < 0xFA30:
            continue
        if marker == 0xFA30:
            i += 37
        elif marker == 0xFA70:
            i += 16
        elif marker == 0xFA50:
            windows = rec(i) & 0xFFFFFFFF
            i += 1
            for _ in range(windows):
                base, length = rec(i) & 0xFFFFFFFF, rec(i + 1) & 0xFFFFFFFF
                i += 2
                if base == RAM_BASE and length == RAM_LEN:
                    return b"".join(data[8 * j:8 * j + 4] for j in range(i, i + length // 4))
                i += length // 4
    return None


def describe(ram):
    def word(address):
        return struct.unpack_from("<I", ram, (address & 0x1FFFFFFF) - RAM_BASE)[0]

    def half(address):
        return struct.unpack_from("<H", ram, (address & 0x1FFFFFFF) - RAM_BASE)[0]

    parts = []
    for side in range(2):
        actor = word(ACTOR_POINTERS + 4 * side)
        if not RAM_BASE <= (actor & 0x1FFFFFFF) < RAM_BASE + RAM_LEN - 0x23A8:
            return "no fight (actor pointer %08x)" % actor
        kind = ram[(actor & 0x1FFFFFFF) - RAM_BASE + 0x61]
        parts.append("kind %2d health %3d motion %03x" % (
            kind, half(actor + 0x46), half(actor + 0x3C) & 0x1FFF))
    return "%s | %s | locked %08x" % (parts[0], parts[1], word(GAME_FLAGS) & 0x0F000000)


def main():
    for path in sys.argv[1:]:
        ram = load_ram(path)
        print(path, describe(ram) if ram else "no RAM window")


if __name__ == "__main__":
    main()
