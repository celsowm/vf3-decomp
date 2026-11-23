#!/usr/bin/env python3
"""Size and call-shape triage for unmatched registry entries.

Prints, for each entry without a native definition, the readable function's
file, line count, and the number of generated/guest call sites in its body.
This is triage only: it does not establish equivalence or runtime reachability.
"""
from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def body(src: str, fn: str):
    needle = "int " + fn + "("
    start = 0
    while True:
        at = src.find(needle, start)
        if at < 0:
            return None
        opening = src.find("{", at)
        semi = src.find(";", at)
        if opening >= 0 and (semi < 0 or opening < semi):
            break
        start = at + 1
    depth = 0
    for i in range(opening, len(src)):
        if src[i] == "{":
            depth += 1
        elif src[i] == "}":
            depth -= 1
            if depth == 0:
                return src[at:i + 1]
    return None


def main() -> None:
    data = json.loads((ROOT / "docs/native_ledger.json").read_text(encoding="utf-8"))
    sources = {p.name: p.read_text(encoding="utf-8", errors="replace")
               for p in (ROOT / "src/fight").glob("*.c")}
    for row in data["rows"]:
        if row["evidence"]["mapped"]:
            continue
        hit = None
        for name, src in sources.items():
            b = body(src, row["readable_symbol"])
            if b:
                hit = (name, b)
                break
        if not hit:
            print(f"{row['address']} {row['name']:24} no readable body")
            continue
        name, b = hit
        calls = sum(b.count(k) for k in ("vf3_matrix_family(", "vf3_guest_call(",
                                         "vf3_matrix_call("))
        print(f"{row['address']} {row['name']:24} {name:32} "
              f"lines={b.count(chr(10))+1:4} calls={calls}")


if __name__ == "__main__":
    main()
