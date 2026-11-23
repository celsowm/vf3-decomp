#!/usr/bin/env python3
"""Re-run the mutation gates credited to mapped native entries.

The M0 ledger records mutation lists and the pass counts claimed in RE notes,
but those counts are `reported_only`.  This tool performs a real gate run:
for each mapped row it picks the mutation list whose substitutions match the
native definition (or a grouped helper), finds the source file those
substitutions were written for, and runs tools/mutate.py --target with the
entry's own differential executable.  Results are written back to
docs/native_ledger.json under `mutation_result_verified`.

The run is sequential on purpose: mutate.py edits and restores source files.
"""
from __future__ import annotations

import argparse
import json
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LEDGER = ROOT / "docs/native_ledger.json"

# Gates whose file name is not derived from the registry name or symbol.
PREFERRED_GATE = {
    "matrix_transpose": "xmtrx_transpose_native_mutations.json",
    "aim_frame": "native_motion_aimframe_mutations.json",
    "aim_frame_b": "native_motion_aimframe_mutations.json",
    "gd_get_cmd_stat_stub": "gd_service_stub_native_mutations.json",
    "gd_exec_server_stub": "gd_service_stub_native_mutations.json",
    "table_getter": "table_getter_native_mutations.json",
    "table_getter_1": "table_getter_native_mutations.json",
    "table_getter_0": "table_getter_native_mutations.json",
}


def load_json(path: Path):
    return json.loads(path.read_text(encoding="utf-8"))


def choose_gate(row: dict):
    """Return (mutation file, port source, matched subs) or None."""
    candidates = row.get("mutation_files") or []
    if not candidates:
        return None
    # Prefer the list written for this exact entry (its stem matches the
    # entry name or native symbol); a grouped list can name mutations whose
    # substitutions live in a sibling source file, and using it for the wrong
    # entry makes every mutation invisible.  A *_native_mutations.json list
    # targets native C; a bare *_mutations.json usually targets the readable
    # port.
    short = row["native_symbol"].removeprefix("vf3_native_")
    preferred = PREFERRED_GATE.get(row["name"])
    candidates = sorted(
        candidates,
        key=lambda m: (
            (m["file"] != preferred and
             m["file"][:-len("_mutations.json")] not in
             {row["name"], short, row["name"] + "_native", short + "_native"}),
            not m["file"].endswith("_native_mutations.json"),
            -m["matched"]),
    )
    for candidate in candidates:
        path = ROOT / "tests" / candidate["file"]
        subs = [s[0] for e in load_json(path) for s in e.get("subs", [])
                if isinstance(s, list) and s]
        # A grouped list names one gate that covers several entries.  Its
        # substitutions were written for each entry's own definition file;
        # prefer that file even when another source happens to match more
        # lines (picking the wrong file makes every mutation invisible).
        sources = [ROOT / f for f in row["definition_files"]]
        best = None
        for src in sources:
            body = src.read_text(encoding="utf-8", errors="replace")
            n = sum(1 for s in subs if s in body)
            if n and (best is None or n > best[1]):
                best = (src.relative_to(ROOT).as_posix(), n)
        if best is None or best[1] * 2 < len(subs):
            for src in sorted((ROOT / "src/native").glob("*.c")):
                body = src.read_text(encoding="utf-8", errors="replace")
                n = sum(1 for s in subs if s in body)
                if n and (best is None or n > best[1]):
                    best = (src.relative_to(ROOT).as_posix(), n)
        if best and best[1] * 2 >= len(subs):
            return candidate["file"], best[0], best[1], len(subs)
    return None


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--only", action="append", default=[],
                    help="only audit entries with this name (repeatable)")
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--keep-going", action="store_true",
                    help="continue after a gate fails")
    args = ap.parse_args()

    data = load_json(LEDGER)
    rows = [r for r in data["rows"] if r["evidence"]["mapped"]]
    if args.only:
        rows = [r for r in rows if r["name"] in args.only]
    if args.limit:
        rows = rows[:args.limit]
    verified = 0
    failed = 0
    skipped = 0
    for i, row in enumerate(rows, 1):
        gate = choose_gate(row)
        target = row.get("differential_target")
        if not gate or not target:
            skipped += 1
            print(f"[{i}/{len(rows)}] {row['name']}: SKIP (no gate/target)", flush=True)
            continue
        mfile, port, matched, total = gate
        # A missing/stale executable makes mutate.py exit 2 without running a
        # single mutation.  Never record that as a weak test: build it first.
        exe = ROOT / "build" / (target + ".exe")
        if not exe.exists():
            subprocess.run(["ninja", "-C", str(ROOT / "build"), target],
                           cwd=ROOT, capture_output=True, text=True)
        if not exe.exists():
            skipped += 1
            row["mutation_result_verified"] = {
                "status": "skipped", "reason": "missing test executable",
                "target": target, "mutation_file": mfile,
            }
            print(f"[{i}/{len(rows)}] {row['name']}: SKIP (missing exe {exe.name})",
                  flush=True)
            continue
        cmd = ["python", str(ROOT / "tools/mutate.py"),
               "--port", str(ROOT / port),
               "--exe", str(ROOT / "build" / (target + ".exe")),
               "--mutations", str(ROOT / "tests" / mfile),
               "--target", target, "--keep-going"]
        proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True,
                              errors="replace")
        lines = [ln for ln in proc.stdout.splitlines()
                 if "mutations caught" in ln or "MISSED:" in ln]
        if not lines:
            lines = [ln for ln in proc.stdout.splitlines() if ln.strip()][-1:]
        summary = " | ".join(lines[-2:]) if lines else ""
        ok = proc.returncode == 0
        row["mutation_result_verified"] = {
            "status": "pass" if ok else "fail",
            "mutation_file": mfile,
            "port": port,
            "matched_subs": matched,
            "total_subs": total,
            "summary": summary,
            "returncode": proc.returncode,
        }
        if ok:
            verified += 1
        else:
            failed += 1
        print(f"[{i}/{len(rows)}] {row['name']}: "
              f"{'PASS' if ok else 'FAIL'} {summary}", flush=True)
        if not ok and not args.keep_going:
            break
        # Save after every row so an interrupted batch keeps its evidence.
        LEDGER.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    # Several registry rows are two names of one native body (the two matrix
    # dispatchers share src/native/matrix_op_dispatch.c).  Credit the gate
    # once, with the sharing made explicit rather than leaving a blank.
    for row in data["rows"]:
        if not row["evidence"]["mapped"] or row.get("mutation_result_verified"):
            continue
        for other in data["rows"]:
            ref = other.get("mutation_result_verified")
            if (ref and ref.get("status") == "pass" and other is not row
                    and other["definition_files"] == row["definition_files"]):
                row["mutation_result_verified"] = {
                    "status": "shared-pass", "shared_with": other["name"],
                    "summary": ref.get("summary", ""),
                }
                break
    LEDGER.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    print(f"verified={verified} failed={failed} skipped={skipped}")


if __name__ == "__main__":
    main()
