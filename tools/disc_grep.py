#!/usr/bin/env python3
"""Search every file of the game disc for text, without extracting it.

    python tools/disc_grep.py track03.bin --list
    python tools/disc_grep.py track03.bin palm "body check" --only "*.BIN"

Each pattern is tried as ASCII (any case) and as Shift-JIS.  Compressed data
and text drawn in images are not searched; for images see tools/cp_sheet.py.
"""
import argparse
import fnmatch
import re
import struct
import sys

from extract_iso import GD_BASE, parse_dir_record, read_sector


def read(f, lba, size):
    return b"".join(read_sector(f, lba + i)
                    for i in range((size + 2047) // 2048))[:size]


def files(f):
    """[(path, lba, size)] of the whole volume."""
    pvd = read_sector(f, GD_BASE + 16)
    if pvd[1:6] != b"CD001":
        sys.exit("no ISO9660 volume: pass track 3 as a raw 2352-byte image")
    root = struct.unpack_from("<I", pvd, 158)[0], \
        struct.unpack_from("<I", pvd, 166)[0]
    found, todo = [], [root + ("",)]
    while todo:
        lba, size, prefix = todo.pop()
        data = read(f, lba, size)
        for sector in range(0, size, 2048):
            p = sector
            while p < sector + 2048 and p < size and data[p]:
                at, length, flags, name, step = parse_dir_record(data, p)
                if name not in ("\x00", "\x01"):
                    path = prefix + name.split(";")[0]
                    if flags & 2:
                        todo.append((at, length, path + "/"))
                    else:
                        found.append((path, at, length))
                p += step
    return sorted(found)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("track", help="track 3 of the GD-ROM, 2352-byte sectors")
    ap.add_argument("pattern", nargs="*")
    ap.add_argument("--list", action="store_true", help="names and sizes")
    ap.add_argument("--only", default="*", help="file name pattern")
    ap.add_argument("--context", type=int, default=24)
    ap.add_argument("--max-size", type=int, default=32 << 20,
                    help="skip larger files, the movies (default 32 MiB)")
    args = ap.parse_args()
    if not args.list and not args.pattern:
        ap.error("give a pattern or --list")
    hits = 0
    with open(args.track, "rb") as f:
        for path, lba, size in files(f):
            if not fnmatch.fnmatch(path.upper(), args.only.upper()):
                continue
            if args.list:
                print("%-16s %9d" % (path, size))
            if not args.pattern or size > args.max_size:
                continue
            data = read(f, lba, size)
            for pattern in args.pattern:
                for raw in {pattern.encode("cp932", "ignore"),
                            pattern.encode("ascii", "ignore")} - {b""}:
                    for m in re.finditer(re.escape(raw), data, re.I):
                        around = data[max(0, m.start() - args.context):
                                      m.end() + args.context]
                        print("%-16s %06x  %r" % (path, m.start(), around))
                        hits += 1
    return 0 if args.list or hits else 1


if __name__ == "__main__":
    sys.exit(main())
