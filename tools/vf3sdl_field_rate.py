"""Measure guest field throughput in the vf3sdl research host."""

import argparse
import os
from pathlib import Path
import re
import subprocess
from time import perf_counter
from flycast_env import with_flycast_runtime


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("first", type=int, help="field boundary to start timing")
    parser.add_argument("last", type=int, help="field boundary to stop timing")
    parser.add_argument("--assets", type=Path, default=Path("build/vf3_assets"))
    parser.add_argument("--log", type=Path, required=True)
    args = parser.parse_args()
    if not 0 < args.first < args.last:
        parser.error("expected 0 < first < last")

    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    env = with_flycast_runtime(env)
    command = [str(args.executable.resolve()), "--assets", str(args.assets),
               "--fps", "0", "--frames", str(args.last + 1)]
    interval = set()
    times = {}
    with args.log.open("wb", buffering=0) as log, subprocess.Popen(
        command, env=env, stderr=subprocess.PIPE
    ) as process:
        assert process.stderr is not None
        for line in process.stderr:
            now = perf_counter()
            log.write(line)
            match = re.match(rb"vf3sdl: frame (\d+): ", line)
            if match:
                field = int(match[1])
                if args.first <= field <= args.last:
                    interval.add(field)
                if field in (args.first, args.last):
                    times[field] = now
        status = process.wait()
    if status or len(interval) != args.last - args.first + 1:
        parser.exit(1, f"Incomplete run (exit {status}). See {args.log}\n")

    fields = args.last - args.first
    elapsed = times[args.last] - times[args.first]
    print(f"Fields {args.first}-{args.last}: {fields} fields in {elapsed:.3f} s "
          f"({fields / elapsed:.3f} fields/s)")


if __name__ == "__main__":
    main()
