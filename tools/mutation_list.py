#!/usr/bin/env python3
"""Build a tests/<name>_mutations.json list for tools/mutate.py, with checks.

Input is a small spec file, JSON:

    {
      "port": "src/native/rot_pair.c",
      "mutations": [
        {"name": "x_prime_sign_flipped",
         "subs": [["F(7) = fmac(a, F(0), F(15), F(7));",
                   "F(7) = fmac(a, F(0), -F(15), F(7));"]]}
      ]
    }

Every `old` text must occur EXACTLY ONCE in the port source (mutate.py replaces
text, so an ambiguous match would mutate the wrong line).  A mutation that is a
no-op (old == new) or whose old text is missing is rejected.  Output is the
list JSON that tools/mutate.py --mutations reads.

Usage:
    python tools/mutation_list.py spec.json -o tests/<name>_mutations.json
    python tools/mutation_list.py spec.json --check      # validate only
"""
import argparse
import json
import pathlib
import sys


def load_spec(path: pathlib.Path) -> dict:
    spec = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(spec.get("port"), str):
        raise SystemExit("spec: 'port' must be a path string")
    if not isinstance(spec.get("mutations"), list) or not spec["mutations"]:
        raise SystemExit("spec: 'mutations' must be a non-empty list")
    return spec


def validate(spec: dict, root: pathlib.Path) -> list[str]:
    """Return a list of problems; empty means the spec is sound."""
    problems = []
    port = root / spec["port"]
    if not port.is_file():
        return [f"port not found: {spec['port']}"]
    source = port.read_text(encoding="utf-8")
    names = set()
    for m in spec["mutations"]:
        name = m.get("name", "")
        if not name:
            problems.append("mutation without a name")
            continue
        if name in names:
            problems.append(f"{name}: duplicate name")
        names.add(name)
        subs = m.get("subs") or []
        if not subs:
            problems.append(f"{name}: no subs")
        for pair in subs:
            if not (isinstance(pair, list) and len(pair) == 2):
                problems.append(f"{name}: each sub must be [old, new]")
                continue
            old, new = pair
            if old == new:
                problems.append(f"{name}: old == new (no-op mutation)")
            hits = source.count(old)
            if hits != 1:
                problems.append(f"{name}: old text occurs {hits} times, need exactly 1: {old!r}")
    return problems


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("spec", type=pathlib.Path)
    ap.add_argument("-o", "--out", type=pathlib.Path, help="write the mutation list here")
    ap.add_argument("--check", action="store_true", help="validate only, do not write")
    ap.add_argument("--root", type=pathlib.Path, default=pathlib.Path("."),
                    help="repository root that the spec's port path is relative to")
    args = ap.parse_args()

    spec = load_spec(args.spec)
    problems = validate(spec, args.root)
    if problems:
        for p in problems:
            print("REJECTED:", p, file=sys.stderr)
        return 1
    print(f"ok: {len(spec['mutations'])} mutations for {spec['port']}")
    if args.check or not args.out:
        return 0
    out = [{"name": m["name"], "subs": m["subs"]} for m in spec["mutations"]]
    args.out.write_text(json.dumps(out, indent=1) + "\n", encoding="utf-8")
    print(f"wrote {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
