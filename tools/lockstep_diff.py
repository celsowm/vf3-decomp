#!/usr/bin/env python3
"""lockstep_diff.py - compare two per-frame RAM fingerprints frame by frame.

A fingerprint file is written by the port (VF3_FRAME_FP=<file>, see
src/host/sdl3_host.c fp_frame): for every frame boundary, 4096 little-endian
CRC32 values, one per 4 KiB block of the 16 MiB guest RAM (0x0C000000 ..
0x0D000000).  The reference emulator's own dump is reduced to the same layout
by --from-ram, so either side can be a full RAM file or a fingerprint file.

The tool says which frame first differs and which blocks (guest addresses)
differ there, then a summary of how many blocks differ per frame.  Use
--block-range to restrict the comparison to a window of guest addresses
(for example the game's own data, away from the BIOS area that the port
replaces).

  python tools/lockstep_diff.py port.fp ref.fp
  python tools/lockstep_diff.py port.fp ref.fp --block-range 0x0c010000 0x0c200000
  python tools/lockstep_diff.py --self-test
"""
from __future__ import annotations

import argparse
import struct
import sys
import zlib
from pathlib import Path

BLOCK = 4096
RAM_BASE = 0x0C000000
RAM_LEN = 0x01000000
BLOCKS = RAM_LEN // BLOCK
FRAME_BYTES = BLOCKS * 4


def read_fingerprints(path: Path) -> list[tuple[int, ...]]:
    blob = path.read_bytes()
    if len(blob) % FRAME_BYTES:
        raise SystemExit(f"{path}: {len(blob)} bytes is not a whole number of "
                         f"{FRAME_BYTES}-byte frames")
    frames = []
    for off in range(0, len(blob), FRAME_BYTES):
        frames.append(struct.unpack_from(f"<{BLOCKS}I", blob, off))
    return frames


def fingerprint_ram(path: Path) -> list[tuple[int, ...]]:
    """One frame's fingerprint from a raw 16 MiB RAM dump."""
    blob = path.read_bytes()
    if len(blob) != RAM_LEN:
        raise SystemExit(f"{path}: {len(blob)} bytes, expected a 16 MiB RAM dump")
    crcs = tuple(zlib.crc32(blob[i:i + BLOCK]) for i in range(0, RAM_LEN, BLOCK))
    return [crcs]


def _state_ram(path: Path) -> bytes:
    """The 16 MiB RAM window of a recording (tools/refemu/vf3dump.c writeState).

    The recording is a stream of 64-bit little-endian records.  Its layout is
    fixed: a registers marker and 37 records, an XF marker and 16 records, then
    the windows marker (low 16 bits 0xFA50), the window count, its base and
    its length, and one record per RAM word (the word in the low 32 bits).
    """
    from array import array
    blob = path.read_bytes()
    words = array("I")
    words.frombytes(blob)  # little endian: element 2k is the low half of record k
    if sys.byteorder != "little":
        raise SystemExit("lockstep_diff: a little-endian host is required")
    head = 1 + 37 + 1 + 16
    if (words[2 * head] & 0xFFFF) != 0xFA50:
        raise SystemExit(f"{path}: no RAM windows marker where one is expected")
    base = words[2 * (head + 2)]
    length = words[2 * (head + 3)]
    if base != RAM_BASE or length != RAM_LEN:
        raise SystemExit(f"{path}: window 0x{base:08x}+0x{length:x}, expected the main RAM")
    start = 2 * (head + 4)
    ram = array("I", words[start:start + 2 * (RAM_LEN // 4):2])
    return ram.tobytes()


def fingerprint_state(path: Path) -> tuple[int, ...]:
    ram = _state_ram(path)
    return tuple(zlib.crc32(ram[i:i + BLOCK]) for i in range(0, RAM_LEN, BLOCK))


def block_addr(index: int) -> int:
    return RAM_BASE + index * BLOCK


def compare(a: list, b: list, lo: int, hi: int) -> int:
    n = min(len(a), len(b))
    print(f"frames: port {len(a)}, reference {len(b)}; comparing {n}")
    first = None
    per_frame = []
    for f in range(n):
        diff = [i for i in range(lo, hi) if a[f][i] != b[f][i]]
        per_frame.append(len(diff))
        if diff and first is None:
            first = (f, diff)
    if first is None:
        print(f"no difference in frames 0..{n - 1} over blocks "
              f"0x{block_addr(lo):08x}..0x{block_addr(hi):08x}")
        return 0
    f, diff = first
    print(f"first difference: frame {f}, {len(diff)} of {hi - lo} blocks")
    for i in diff[:32]:
        print(f"  block 0x{block_addr(i):08x}  port {a[f][i]:08x}  ref {b[f][i]:08x}")
    if len(diff) > 32:
        print(f"  ... {len(diff) - 32} more")
    clean = sum(1 for c in per_frame if c == 0)
    print(f"frames with no difference: {clean} of {n}")
    return 1


def self_test() -> int:
    import random
    rnd = random.Random(7)
    base = [tuple(rnd.getrandbits(32) for _ in range(BLOCKS)) for _ in range(3)]
    same = compare(base, base, 0, BLOCKS)
    other = [list(f) for f in base]
    other[1][10] ^= 1
    other[1][4000] ^= 1
    diff = compare(base, [tuple(f) for f in other], 0, BLOCKS)
    if same != 0 or diff != 1:
        print("self-test FAILED")
        return 1
    print("self-test passed")
    return 0


def states_to_fp(out: Path, states: list[Path]) -> int:
    """Write a fingerprint stream (the port's layout) from reference state files."""
    with out.open("wb") as f:
        for s in states:
            fp = fingerprint_state(s)
            f.write(struct.pack(f"<{BLOCKS}I", *fp))
            print(f"  {s.name}: {len(fp)} blocks")
    print(f"wrote {out} ({len(states)} frames)")
    return 0


def main() -> int:
    if len(sys.argv) > 2 and sys.argv[1] == "states2fp":
        return states_to_fp(Path(sys.argv[2]), [Path(p) for p in sys.argv[3:]])
    ap = argparse.ArgumentParser()
    ap.add_argument("port", nargs="?", type=Path)
    ap.add_argument("ref", nargs="?", type=Path)
    ap.add_argument("--ref-ram", action="store_true",
                    help="the reference file is one raw 16 MiB RAM dump, not a fingerprint stream")
    ap.add_argument("--block-range", nargs=2, type=lambda s: int(s, 0), metavar=("LO", "HI"),
                    help="guest address range to compare (default: all of RAM)")
    ap.add_argument("--self-test", action="store_true")
    args = ap.parse_args()
    if args.self_test:
        return self_test()
    if not args.port or not args.ref:
        ap.error("two fingerprint files are needed (or --self-test)")
    lo, hi = 0, BLOCKS
    if args.block_range:
        lo = (args.block_range[0] - RAM_BASE) // BLOCK
        hi = (args.block_range[1] - RAM_BASE) // BLOCK
        lo, hi = max(0, lo), min(BLOCKS, hi)
    a = read_fingerprints(args.port)
    b = fingerprint_ram(args.ref) if args.ref_ram else read_fingerprints(args.ref)
    return compare(a, b, lo, hi)


if __name__ == "__main__":
    sys.exit(main())
