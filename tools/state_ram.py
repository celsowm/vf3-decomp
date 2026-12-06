#!/usr/bin/env python3
"""Read a RAM window out of a captured reference state and dump a range.

The capture files under extract/analysis/p1/frm_keep/st.bin.* hold the
reference's SH-4 state in the oracle's format: a stream of 32 bit words, each
one a marker of the form (pc << 16) | tag.  The tag 0xFA30 introduces the 37
registers, 0xFA70 the 16 XF registers and 0xFA50 a list of RAM windows, each
one as (base, length) followed by the window's bytes.

The tool finds the window whose base is the Dreamcast's RAM (0x0C000000) and
prints a hex dump of the range asked for - the way to compare the reference's
memory with the port's.

Usage:
    python tools/state_ram.py extract/analysis/p1/frm_keep/st.bin.000280 0x0C19C6A0 0x60
"""
from __future__ import annotations

import argparse
import struct
from pathlib import Path

RAM_BASE = 0x0C000000
RAM_LEN = 0x01000000


def entry_registers(path: Path) -> tuple[int, list[int]]:
    with path.open("rb") as stream:
        header = stream.read(22 * 8)
    if len(header) != 22 * 8:
        raise ValueError("incomplete register header")
    marker, *registers = struct.unpack("<22Q", header)
    if marker & 0xFFFF != 0xFA30:
        raise ValueError("first record is not an entry register marker")
    return marker >> 16, registers


def entry_ram(path: Path, pair: int = 0) -> bytes:
    raw = path.read_bytes()
    w = struct.unpack("<%dQ" % (len(raw) // 8), raw[:len(raw) // 8 * 8])
    i, seen, stage = 0, 0, 0
    while i < len(w):
        v = w[i]
        i += 1
        tag = v & 0xFFFF
        if (v >> 16) == 0 or tag < 0xFA30:
            continue
        if tag == 0xFA30 and stage == 0:
            i += 37
            stage = 1 if seen == pair else 2
        elif tag == 0xFA50 and stage == 1:
            n = w[i]
            i += 1
            for _ in range(n):
                base, ln = w[i], w[i + 1]
                i += 2
                if (base & 0xFFFFFFFF) == RAM_BASE and (ln & 0xFFFFFFFF) == RAM_LEN:
                    return b"".join(struct.pack("<I", x & 0xFFFFFFFF) for x in w[i:i + ln // 4])
                i += ln // 4
        elif tag == 0xFA32 and stage == 2:
            seen += 1
            stage = 0
    raise SystemExit("no entry RAM in capture")


def main() -> int:
    parser = argparse.ArgumentParser(description="Inspect a captured Flycast state.")
    parser.add_argument("path", type=Path)
    parser.add_argument("address", nargs="?", type=lambda value: int(value, 0))
    parser.add_argument("length", nargs="?", default=0x40, type=lambda value: int(value, 0))
    parser.add_argument("--pair", type=int, default=0)
    parser.add_argument("--raw", action="store_true", help="read a raw 16 MiB SDL RAM dump")
    parser.add_argument("--registers", action="store_true", help="show the first entry's SH-4 registers")
    parser.add_argument("--dump-ram", type=Path, help="write the selected capture entry as raw 16 MiB RAM")
    args = parser.parse_args()
    if args.raw and (args.pair or args.registers):
        parser.error("raw RAM dumps have no register records or pairs")
    if args.registers:
        if args.pair:
            parser.error("--registers reads only the first entry")
        try:
            pc, registers = entry_registers(args.path)
        except (OSError, ValueError) as error:
            parser.error(str(error))
        names = [f"r{i}" for i in range(16)] + ["pr", "sr", "fpscr", "macl", "mach"]
        print(f"pc={pc:08x}")
        for index in range(0, len(names), 4):
            print("  ".join(f"{name}={word:08x}" for name, word in
                            zip(names[index:index + 4], registers[index:index + 4])))
        if args.address is None and args.dump_ram is None:
            return 0
    ram = args.path.read_bytes() if args.raw else entry_ram(args.path, args.pair)
    if len(ram) != RAM_LEN:
        parser.error(f"expected {RAM_LEN} bytes of guest RAM, got {len(ram)}")
    if args.dump_ram is not None:
        args.dump_ram.write_bytes(ram)
        print(f"wrote {args.dump_ram} ({len(ram)} bytes)")
    if args.address is None:
        return 0
    addr = args.address & 0x1FFFFFFF
    n = args.length
    print("%08X  base %08X  %d bytes" % (addr, RAM_BASE, len(ram)))
    for off in range(0, n, 16):
        a = addr + off
        b = ram[(a - RAM_BASE) & 0xFFFFFF:][:16]
        print("%08X  %s  |%s|" % (a, " ".join("%02x" % x for x in b),
                                 "".join(chr(x) if 32 <= x < 127 else "." for x in b)))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
