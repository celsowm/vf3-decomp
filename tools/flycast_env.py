"""Windows runtime path used by the local Flycast builds."""

from __future__ import annotations

import os
from pathlib import Path


# The local reference executable was built with UCRT64. Its libpng also
# imports zlib, so choose a directory containing both from that toolchain.
FLYCAST_DLLS = ("libpng16-16.dll", "zlib1.dll")


def with_flycast_runtime(env: dict[str, str]) -> dict[str, str]:
    """Return an environment that lets local MSYS2 builds find runtime DLLs."""
    child = dict(env)
    if os.name != "nt":
        return child

    candidates = [Path(r"C:\msys64")]
    configured_root = child.get("MSYS2_ROOT")
    if configured_root:
        candidates.insert(0, Path(configured_root))
    bins = (root / "ucrt64" / "bin" for root in candidates)
    runtime = next((path for path in bins
                    if all((path / dll).is_file() for dll in FLYCAST_DLLS)), None)
    if runtime is None:
        return child

    runtime_path = str(runtime)
    path_key = next((key for key in child if key.upper() == "PATH"), "PATH")
    runtime_normalized = os.path.normcase(os.path.normpath(runtime_path))
    rest = [entry for entry in child.get(path_key, "").split(os.pathsep) if entry
            and os.path.normcase(os.path.normpath(entry.strip('"'))) != runtime_normalized]
    child[path_key] = os.pathsep.join((runtime_path, *rest))
    return child
