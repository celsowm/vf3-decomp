#!/usr/bin/env python3
"""Record six directed polygon strips and replay both implementations."""

import argparse
import csv
import json
import os
from pathlib import Path
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]
ENTRY = "8c0488e0"
COUNT = 6


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path,
                        default=ROOT / "extract/analysis/poly_clip_directed_oracle_v2")
    parser.add_argument("--replay-only", action="store_true")
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    corpus = out / f"{out.name}_{ENTRY}" / f"f_{ENTRY}"
    if not args.replay_only:
        patch = out / "directed.patch"
        subprocess.run([str(ROOT / "build/vf3nativepolyclipwalk.exe"),
                        "--probe-patch", str(patch), "769", str(COUNT)], cwd=ROOT, check=True)
        subprocess.run([sys.executable, str(ROOT / "tools/oracle/isolated_probes.py"),
                        "--watch", "tools/watch/poly_clip_walk.txt",
                        "--entry-patch", str(patch), "--out", str(out),
                        "--states", "28", "--frames", "300", "--max-samples", str(COUNT),
                        "--emulator", "tools/emu/flycast-build/flycast_v3.exe"], cwd=ROOT, check=True)

    cases = corpus.with_suffix(".cases")
    ops = {int(pc, 16) for pc in json.loads(corpus.with_suffix(".ops.json").read_text())}
    with cases.open(newline="") as handle:
        if sum(bool(row) for row in csv.reader(handle)) != COUNT:
            parser.error(f"expected {COUNT} complete cases in {cases}")
    slots = {0x0c048a2c + 4 * slot for slot in range(8)}
    mixed_slots = slots - {0x0c048a2c, 0x0c048a48}
    if ops & slots != mixed_slots or not {0x0c048acc, 0x0c048ae8} <= ops:
        parser.error("Flycast traces must reach all six mixed cases and both case-6 parities")
    for exe in ("vf3matrixfamily.exe", "vf3nativedisplaynodeoracle.exe"):
        subprocess.run([str(ROOT / "build" / exe), f"0x{ENTRY}", str(cases)],
                       cwd=ROOT, env={**os.environ, "VF3_STRICT_REPLAY": "1"}, check=True)
    print("Flycast recorded all six mixed clipping cases and both case-6 parities")


if __name__ == "__main__":
    main()
