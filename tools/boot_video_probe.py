#!/usr/bin/env python3
"""Replay the boot's video-mode detection against two Flycast SH-4 checkpoints."""

import argparse
import os
from pathlib import Path
import re
import subprocess

from state_ram import entry_registers


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path, help="directory containing the cable-detection checkpoints")
    parser.add_argument("--exe", type=Path, default=Path("build/vf3.exe"))
    args = parser.parse_args()
    entry = args.capture / "reference_state.bin.0c0a1296"
    try:
        pc, registers = entry_registers(args.capture / "reference_state.bin.0c0a12c0")
        if pc != 0x0c0a12c0:
            raise ValueError(f"unexpected return checkpoint PC 0x{pc:08x}")
        # The retail RTS delay slot copies r4 to r0.
        reference_mode = registers[4]
        env = dict(os.environ, VF3_TRACE_ENTRIES="1", VF3_TRACE_ONLY="0c0a1294")
        run = subprocess.run([str(args.exe.resolve()), str(entry), "--entry", "0x0c0a1294", "--gbr", "0x0c16b880"],
                             env=env, capture_output=True, text=True, timeout=15)
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        parser.exit(2, f"boot_video_probe: {error}\n")
    result = re.search(r"leave 0c0a1294 ok 1 r0 ([0-9a-f]+)", run.stderr)
    if run.returncode or not result:
        parser.exit(2, run.stdout + run.stderr)
    mode = int(result[1], 16)
    print(f"Boot video mode in Flycast: {reference_mode}. Native: {mode}.")
    return int(mode != reference_mode)


if __name__ == "__main__":
    raise SystemExit(main())
