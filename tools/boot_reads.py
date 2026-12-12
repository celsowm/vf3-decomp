#!/usr/bin/env python3
"""Compare the port's boot reads with the reference's real boot, request by request.

Both sides ask the drive for sectors; the addresses they use are FADs (the
drive's own sector address, FAD = LBA + 150).

The reference's log has two lines per transfer:

    hw/gdrom/gdromv3.cpp:773  SPI_CD_READ - Sector=45166 Size=1/2048 DMA=1
    hw/gdrom/gdromv3.cpp:1326 GDROM-DMA start addr 0C2A6300 len 2048 fad b06f

The first prints `read_params.start_sector` **as the command was parsed** - that
is the sector the guest asked for.  The second prints it *after* the transfer
advanced it, so its "fad" is the address of the sector **after** the one that
was read (for a one-sector read it is the request plus one).  Only the first
line is the request, so this tool parses that one.

The port's log prints its own requests:

    req cmd 17 params 0000b06e 00000001 0c2a6300 00000000

which is the FAD, the sector count, the destination and the flags.

Usage:
    python tools/boot_reads.py <reference.log> [port.log] [--iso rom/track03.bin]
"""
import argparse
from bisect import bisect_right
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import iso9660 as I
from title_timing_compare import REFERENCE as TA_RE, SCENE

# "SPI_CD_READ - Sector=45166 Size=1/2048 DMA=1" - the guest's request
REF_REQ_RE = re.compile(r"SPI_CD_READ - Sector=(\d+) Size=(\d+)/(\d+)")
# "GDROM-DMA start addr 0C2A6300 len 2048 fad b06f" - the transfer
REF_DMA_RE = re.compile(
    r"GDROM-DMA start addr ([0-9A-Fa-f]+) len (\d+) fad ([0-9a-fA-F]+)")
# the port's own request
PORT_RE = re.compile(
    r"req cmd 17 params ([0-9a-fA-F]{8}) ([0-9a-fA-F]{8}) ([0-9a-fA-F]{8})")
REIOS_RE = re.compile(r"\[vf3gd\] DMA cycle (\d+) fad ([0-9a-f]+) count (\d+) dest ([0-9a-f]+)")


def volume(path):
    """Every file of the volume: name -> (lba, size)."""
    tr = I.Track(path)
    pvd = tr.user_at_fad(I.DATA_TRACK_LBA + I.FAD_PREGAP + 16)
    if pvd[:6] != b"\x01CD001":
        raise SystemExit(f"{path}: no primary volume descriptor")
    root = pvd[156:190]
    lba = struct.unpack_from("<I", root, 2)[0]
    ln = struct.unpack_from("<I", root, 10)[0]
    ents = I.walk(tr, lba, ln)
    tr.close()
    return [(f, r["lba"], r["size"]) for f, r in ents if not r["dir"]]


def owner(files, fad):
    """The file that owns a FAD, with the offset inside it."""
    lba = fad - I.FAD_PREGAP
    for full, start, size in files:
        ns = (size + I.USER - 1) // I.USER
        if start <= lba < start + ns:
            return full, size, (lba - start) * I.USER
    return None, None, None


def ref_requests(path):
    """(fad, count, dest, len) per request, in order.

    The request's sector is the SPI_CD_READ line; the destination and the
    length come from the GDROM-DMA line that follows it.
    """
    out = []
    pending = None
    with open(path, "r", errors="replace") as f:
        for line in f:
            m = REF_REQ_RE.search(line)
            if m:
                pending = (int(m.group(1)), int(m.group(2)))
                continue
            m = REF_DMA_RE.search(line)
            if m and pending is not None:
                dest = int(m.group(1), 16)
                ln = int(m.group(2))
                out.append((pending[0], pending[1], dest, ln))
                pending = None
    return out


def port_requests(path):
    """(fad, count, dest, len) per request, in order."""
    out = []
    with open(path, "r", errors="replace") as f:
        for line in f:
            m = PORT_RE.search(line)
            if m:
                fad = int(m.group(1), 16)
                cnt = int(m.group(2), 16)
                dest = int(m.group(3), 16)
                out.append((fad, cnt, dest, cnt * I.USER))
    return out


def reios_requests(path):
    reads, cycles = [], []
    with open(path, "r", errors="replace") as f:
        for line in f:
            match = REIOS_RE.search(line)
            if match:
                cycle, fad, count, dest = match.groups()
                sectors = int(count)
                reads.append((int(fad, 16), sectors, int(dest, 16), sectors * I.USER))
                cycles.append(int(cycle))
    return reads, cycles


def title_cycle(path, frame):
    """Resolve the TA marker in the same capture as the GD-ROM requests."""
    with open(path, encoding="utf-8", errors="replace") as log:
        for line in log:
            match = TA_RE.search(line)
            if match and int(match[1]) == frame:
                return int(match[2])
    return None


def show_title_timeline(path, reads, cycles, files):
    """Correlate retail scene transitions and file requests by SH-4 cycle."""
    markers = []
    with open(path, encoding="utf-8", errors="replace") as log:
        for line in log:
            title, scene = TA_RE.search(line), SCENE.search(line)
            if title and scene:
                index, cycle = map(int, title.groups())
                state, next_state, substate, countdown = map(int, scene.groups())
                markers.append((index, cycle, state, next_state, substate, countdown))
    if not markers or not reads:
        raise ValueError("title timeline requires title markers and REIOS reads from the same capture")
    if any(before[0] >= after[0] or before[1] > after[1]
           for before, after in zip(markers, markers[1:])):
        raise ValueError("title markers must be ordered by increasing TA index and cycle")

    boundaries = [cycle for _, cycle, *_ in markers]
    events = []
    previous = None
    for index, cycle, state, next_state, substate, countdown in markers:
        scene = (state, next_state, substate)
        if scene != previous:
            events.append((cycle, index, f"scene {state} next {next_state} sub {substate} countdown {countdown}"))
            previous = scene
    for (fad, _, _, length), cycle in zip(reads, cycles):
        position = bisect_right(boundaries, cycle) - 1
        index = markers[position][0] if position >= 0 else None
        filename, _, offset = owner(files, fad)
        location = f"{filename} + {offset}" if filename else f"FAD {fad:#x}"
        events.append((cycle, index, f"DMA {location} ({length} bytes)"))

    print(f"TA coverage: {markers[0][0]}..{markers[-1][0]} ({len(markers)} markers)")
    print(f"{'SH-4 cycle':>12} {'prev. TA':>8}  event")
    for cycle, index, description in sorted(events, key=lambda row: row[0]):
        ta = str(index) if index is not None else "-"
        print(f"{cycle:12d} {ta:>8}  {description}")


def show(label, reads, files, limit, cycles=None):
    print(f"=== {label}: {len(reads)} requests ===")
    clock_header = f"{'SH-4 cycle':>12} " if cycles is not None else ""
    print(f"{'#':>4} {clock_header}{'dest':>10} {'len':>9} {'fad':>8}  file")
    for i, (fad, cnt, dest, ln) in enumerate(reads[:limit]):
        full, size, off = owner(files, fad)
        name = f"{full} + {off}" if full else "(not a file)"
        clock = f"{cycles[i]:>12} " if cycles is not None else ""
        print(f"{i:>4} {clock}{dest:>10x} {ln:>9d} {fad:>8x}  {name}")
    if len(reads) > limit:
        print(f"... {len(reads) - limit} more")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("reference")
    ap.add_argument("port", nargs="?")
    ap.add_argument("--iso", default="rom/track03.bin")
    ap.add_argument("--limit", type=int, default=30)
    ap.add_argument("--reference-format", choices=("flycast", "reios", "sdl"), default="flycast",
                    help="compare against Flycast hardware GD-ROM, REIOS, or a previous VF3_GDTRACE run")
    ap.add_argument("--port-format", choices=("sdl", "clocked"), default="sdl",
                    help="use clocked for the SDL host's VF3_GDTRACE=dma log")
    ap.add_argument("--intervals", action="store_true",
                    help="show timing deltas between successive matched DMA requests")
    ap.add_argument("--skip-reference", type=int, default=0,
                    help="skip the BIOS reads that precede the game's entry")
    ap.add_argument("--through-ta", type=int, metavar="FRAME",
                    help="list REIOS reads through a title TA marker in the same capture")
    ap.add_argument("--title-timeline", action="store_true",
                    help="list scene transitions and REIOS reads together in capture order")
    a = ap.parse_args()

    if a.skip_reference < 0:
        ap.error("--skip-reference cannot be negative")
    if a.title_timeline and (a.port or a.reference_format != "reios" or
                            a.through_ta is not None or a.skip_reference):
        ap.error("--title-timeline requires a single unfiltered REIOS capture")
    if a.intervals and (not a.port or a.reference_format != "reios" or a.port_format != "clocked"):
        ap.error("--intervals requires reference and port DMA cycle logs (reios and clocked)")
    cutoff = None
    if a.through_ta is not None:
        if a.port or a.reference_format != "reios":
            ap.error("--through-ta requires a single REIOS capture")
        cutoff = title_cycle(a.reference, a.through_ta)
        if cutoff is None:
            ap.error(f"TA {a.through_ta} is missing from the reference capture")

    files = volume(a.iso)
    print(f"volume: {len(files)} files")
    cycles = None
    if a.reference_format == "reios":
        rr, cycles = reios_requests(a.reference)
        if a.title_timeline:
            try:
                show_title_timeline(a.reference, rr, cycles, files)
            except ValueError as exc:
                ap.error(str(exc))
            return 0
        if cutoff is not None:
            if not rr:
                ap.error("the reference capture has title markers but no REIOS reads")
            end = sum(cycle <= cutoff for cycle in cycles)
            rr, cycles = rr[:end], cycles[:end]
            print(f"read cutoff: TA {a.through_ta} at SH-4 cycle {cutoff}")
        cycles = cycles[a.skip_reference:]
    else:
        load_reference = ref_requests if a.reference_format == "flycast" else port_requests
        rr = load_reference(a.reference)
    rr = rr[a.skip_reference:]
    show("reference", rr, files, a.limit, cycles)
    if not a.port:
        return 0

    port_cycles = None
    if a.port_format == "clocked":
        pr, port_cycles = reios_requests(a.port)
    else:
        pr = port_requests(a.port)
    show("port", pr, files, a.limit, port_cycles)

    print()
    print(f"reference issues {len(rr)} reads, the port issues {len(pr)}")
    n = 0
    while n < min(len(rr), len(pr)) and rr[n] == pr[n]:
        n += 1
    print(f"common prefix: {n} requests")
    if n < len(rr) and n < len(pr):
        full, size, off = owner(files, rr[n][0])
        print(f"  first difference: reference {rr[n][0]:#x} ({full}), "
              f"{rr[n][1]} sectors/{rr[n][3]} bytes to {rr[n][2]:#x}; "
              f"port {pr[n][0]:#x}, {pr[n][1]} sectors/{pr[n][3]} bytes to {pr[n][2]:#x}")
    elif n < len(rr):
        full, size, off = owner(files, rr[n][0])
        print(f"  the port stops after {n} requests; the reference's next is "
              f"fad {rr[n][0]:#x} ({full})")
    else:
        print("  the port asks for every sector the reference does")
    if cycles is not None and port_cycles is not None and n > 1:
        print(f"  elapsed from first to last matching DMA: reference {cycles[n - 1] - cycles[0]} cycles, "
              f"port {port_cycles[n - 1] - port_cycles[0]} cycles")
        print(f"  interval before last matching DMA: reference {cycles[n - 1] - cycles[n - 2]} cycles, "
              f"port {port_cycles[n - 1] - port_cycles[n - 2]} cycles")
        if a.intervals:
            print("\n   #      fad   ref cycles   SDL cycles         delta   accumulated  file")
            accumulated = 0
            for i in range(1, n):
                ref_interval = cycles[i] - cycles[i - 1]
                port_interval = port_cycles[i] - port_cycles[i - 1]
                delta = port_interval - ref_interval
                accumulated += delta
                fad = rr[i][0]
                name, _, _ = owner(files, fad)
                print(f"{i:4d} {fad:8x} {ref_interval:12d} {port_interval:12d} "
                      f"{delta:+13d} {accumulated:+13d}  {name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
