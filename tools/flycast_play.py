#!/usr/bin/env python3
"""Cold-boot the local disc in Flycast with its normal playback settings."""

import argparse
import os
from pathlib import Path
import subprocess

from flycast_capture import DEFAULT_ROM, ROOT, isolated_build, repo_path
from flycast_env import with_flycast_runtime


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--emulator", type=Path,
                        default=Path("tools/emu/flycast-ref-build/flycast.exe"))
    parser.add_argument("--rom", type=Path, default=DEFAULT_ROM)
    parser.add_argument("--show-fps", action="store_true")
    args = parser.parse_args()
    emulator, rom = repo_path(args.emulator), repo_path(args.rom)
    if not emulator.is_file() or not rom.is_file():
        parser.error(f"emulator or disc image missing ({emulator}, {rom})")

    # Keep playback settings and VMU writes in a separate profile.
    profile = ROOT / "build" / "flycast-play"
    exe = profile / emulator.name
    if not exe.exists():
        exe = isolated_build(emulator, profile)

    env = with_flycast_runtime({
        key: value for key, value in os.environ.items()
        if not key.upper().startswith("VF3_")
    })
    command = [str(exe)]
    for setting in (
        "config:UseReios=yes",
        "config:Dynarec.Enabled=yes",
        "config:Dreamcast.AutoLoadState=no",
        "config:rend.EmulateFramebuffer=no",
        "log:LogToFile=no",
    ):
        command.extend(("-config", setting))
    if args.show_fps:
        command.extend(("-config", "config:rend.ShowFPS=yes"))
    command.append(str(rom))
    return subprocess.call(command, cwd=profile, env=env)


if __name__ == "__main__":
    raise SystemExit(main())
