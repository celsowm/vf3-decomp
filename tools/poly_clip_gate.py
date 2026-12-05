#!/usr/bin/env python3
"""Run the polygon walk differential, oracle replay and directed mutations."""

import argparse
from pathlib import Path
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]
TARGET = "vf3nativepolyclipwalk"


def run(*command):
    subprocess.run(command, cwd=ROOT, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path,
                        default=ROOT / "extract/analysis/poly_clip_gate")
    parser.add_argument("--replay-only", action="store_true",
                        help="reuse an existing Flycast corpus in the output directory")
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)

    run("cmake", "--build", "build", "--target", TARGET, "vf3matrixfamily",
        "vf3nativedisplaynodeoracle", "-j", "4")
    test = str(ROOT / "build" / f"{TARGET}.exe")
    audit = str(out / "timeout_audit.csv")
    run(test, "--audit", audit)
    run(sys.executable, "tools/poly_clip_timeout_summary.py", audit, "--require-matches")
    run(test, "--directed")
    oracle_args = ["--replay-only"] if args.replay_only else []
    run(sys.executable, "tools/poly_clip_directed_oracle.py",
        "--out", str(out / "oracle"), *oracle_args)
    run(sys.executable, "-u", "tools/mutate.py",
        "--port", "src/native/poly_clip_walk.c", "--exe", test,
        "--mutations", "tests/poly_clip_directed_mutations.json", "--target", TARGET,
        "--test-arg=--directed")


if __name__ == "__main__":
    main()
