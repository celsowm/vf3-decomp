#!/usr/bin/env python3
"""Run the retail fight tick with and without the readable ports and compare.

A readable port that differs from the generated translation shows up as a
different memory hash at some tick.  Each run is its own process, so the two
share no global state.

    cmake --build build/play --target vf3enginesoak
    python tools/readable_diff.py [--ticks 2400] [--snapshots extract/analysis/enginesnap]

Two drawing routines stay on in both runs, because the translation has no code
for them, so this tool does not check them.  The snapshots hold game memory and stay outside the repository
(tools/engine_snapshots.py).  A run that differs is narrowed to one routine by
disabling rows of src/fight/readable.c.
"""
import argparse
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KINDS = [0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12]


def cases():
    """Every fighter as the player and as the opponent, plus the last boss."""
    pairs = [(k, 6, 1 + i) for i, k in enumerate(KINDS)]
    pairs += [(k, KINDS[(i + 5) % 12], 40 + i) for i, k in enumerate(KINDS)]
    pairs += [(k, 9, 80 + i) for i, k in enumerate(KINDS[:4])]
    return pairs


def run(exe, snapshot, ticks, seed, extra):
    r = subprocess.run([exe, snapshot, str(ticks), "--pad", str(seed), "--hashes",
                        "--report", "1000000"] + extra,
                       capture_output=True, text=True, timeout=3600)
    if r.returncode not in (0, 1):
        raise RuntimeError("%s: exit %d %s" % (snapshot, r.returncode, r.stderr[-200:]))
    hashes = [line.split()[2] for line in r.stdout.splitlines() if line.startswith("hash ")]
    failed = next((line for line in r.stdout.splitlines() if "FAILED" in line), "")
    return hashes, failed


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--ticks", type=int, default=2400)
    ap.add_argument("--snapshots", default=os.path.join(ROOT, "extract", "analysis", "enginesnap"))
    ap.add_argument("--exe", default=os.path.join(ROOT, "build", "play", "vf3enginesoak.exe"))
    args = ap.parse_args()
    if not os.path.exists(args.exe):
        sys.exit("missing %s (cmake --build build/play --target vf3enginesoak)" % args.exe)

    def compare(case):
        kind, opponent, seed = case
        snapshot = os.path.join(args.snapshots, "kind%02d_vs%02d.bin" % (kind, opponent))
        name = "kind%02d_vs%02d seed %d" % (kind, opponent, seed)
        if not os.path.exists(snapshot):
            return name, "missing snapshot", False
        on, on_failed = run(args.exe, snapshot, args.ticks, seed, [])
        off, off_failed = run(args.exe, snapshot, args.ticks, seed, ["--no-readable"])
        for tick, (a, b) in enumerate(zip(on, off), 1):
            if a != b:
                return name, "differs at tick %d" % tick, False
        if len(on) != len(off) or on_failed != off_failed:
            return name, "readable: %s / translation: %s" % (on_failed or "ran", off_failed or "ran"), False
        return name, "same for %d ticks%s" % (len(on), " (both stop: %s)" % on_failed if on_failed else ""), bool(on)

    bad = 0
    with ThreadPoolExecutor(max_workers=max(2, (os.cpu_count() or 4) // 2)) as pool:
        for name, note, ok in pool.map(compare, cases()):
            print(name, "-", note, flush=True)
            bad += not ok
    print("%d of %d cases differ or did not run" % (bad, len(cases())))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
