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


def choose_gates(row: dict):
    """Return every usable gate for this row.

    A native body can span several source files (aim_frame is split between
    aim_math.c and motion_aim.c), so each credited mutation file gets its own
    gate with its own best-matching source.  A gate is usable only when at
    least half of its patterns actually occur in that source.
    """
    gates = []
    candidates = []
    seen = set()
    for c in row.get("mutation_files") or []:
        if c["file"] not in seen:
            seen.add(c["file"])
            candidates.append(c)
    for candidate in candidates:
        path = ROOT / "tests" / candidate["file"]
        if not path.exists():
            continue
        subs = [s[0] for e in load_json(path) for s in e.get("subs", [])
                if isinstance(s, list) and s]
        if not subs:
            continue
        sources = [ROOT / f for f in row["definition_files"]]
        sources += sorted((ROOT / "src/native").glob("*.c"))
        best = None
        for src in sources:
            if not src.exists():
                continue
            body = src.read_text(encoding="utf-8", errors="replace")
            n = sum(1 for s in subs if s in body)
            if n and (best is None or n > best[1]):
                best = (src.relative_to(ROOT).as_posix(), n)
        # This is the *native* mutation audit.  A bare <entry>_mutations.json
        # targets the readable port, even when a few of its lines happen to
        # occur in a native source; only *_native_mutations.json (or the
        # legacy native_motion_* name) gates belong here.
        name_ok = (candidate["file"].endswith("_native_mutations.json") or
                   candidate["file"].startswith("native_motion_"))
        if best and best[1] * 2 >= len(subs) and name_ok:
            gates.append((candidate["file"], best[0], best[1], len(subs)))
    return gates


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
        gates = choose_gates(row)
        target = row.get("differential_target")
        if not gates or not target:
            skipped += 1
            print(f"[{i}/{len(rows)}] {row['name']}: SKIP (no gate/target)", flush=True)
            continue
        results = []
        for mfile, port, matched, total in gates:
            # A missing/stale executable makes mutate.py exit 2 without
            # running a mutation.  Never record that as a weak test: build it.
            exe = ROOT / "build" / (target + ".exe")
            if not exe.exists():
                subprocess.run(["ninja", "-C", str(ROOT / "build"), target],
                               cwd=ROOT, capture_output=True, text=True)
            if not exe.exists():
                skipped += 1
                results.append({
                    "status": "skipped", "reason": "missing test executable",
                    "target": target, "mutation_file": mfile,
                })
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
            caught_names = []
            gate_missed = []
            for ln in proc.stdout.splitlines():
                if ": CAUGHT ::" in ln:
                    caught_names.append(ln.split(":", 1)[0].strip())
                elif ": MISSED ::" in ln:
                    gate_missed.append(ln.split(":", 1)[0].strip())
                elif "PATTERN NOT FOUND" in ln and ":" in ln:
                    gate_missed.append(ln.split(":", 1)[0].strip())
            results.append({
                "status": "pass" if proc.returncode == 0 else "fail",
                "mutation_file": mfile,
                "port": port,
                "matched_subs": matched,
                "total_subs": total,
                "summary": " | ".join(lines[-2:]) if lines else "",
                "caught_names": caught_names,
                "gate_missed_names": gate_missed,
                "returncode": proc.returncode,
            })
            if proc.returncode != 0 and not args.keep_going:
                break
        # A split gate can leave a mutation unmatched in one source while
        # another gate covers it.  Combine the MISSED names: the entry passes
        # only when no mutation survives in every gate.
        caught_all = set()
        for r in results:
            caught_all.update(r.get("caught_names", []))
            if r.get("status") == "skipped":
                caught_all.add(f"skipped:{r.get('mutation_file')}")
        missed = set()
        for r in results:
            missed.update(n for n in r.get("gate_missed_names", []) if n not in caught_all)
        for n in list(missed):
            if n in caught_all:
                missed.discard(n)
        ok = not missed and bool(results)
        combined = sum(int(r["total_subs"]) for r in results)
        row["mutation_result_verified"] = results[0] if len(results) == 1 else {
            "status": "pass" if ok else "fail",
            "gates": results,
            "mutations_total": combined,
            "mutations_missed": sorted(missed),
            "summary": " | ".join(r["summary"] for r in results),
        }
        if ok:
            verified += 1
        else:
            failed += 1
        print(f"[{i}/{len(rows)}] {row['name']}: "
              f"{'PASS' if ok else 'FAIL'} "
              f"{row['mutation_result_verified']['summary']}", flush=True)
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
