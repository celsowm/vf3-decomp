#!/usr/bin/env python3
"""Run the native replay targets cited by docs/native_ledger.json.

Records an actual exit status per differential target instead of trusting an
RE note.  Mutation gates are *not* re-run here: their reported results in the
notes stay labelled `reported_only` until a gate is re-executed.
"""
from __future__ import annotations

import json
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LEDGER = ROOT / "docs" / "native_ledger.json"
RESULTS = ROOT / "docs" / "native_ledger_results.json"
TIMEOUT = 120


def main() -> None:
    data = json.loads(LEDGER.read_text(encoding="utf-8"))
    targets = sorted({r["differential_target"] for r in data["rows"]
                      if r.get("differential_target")})
    results = {}
    for target in targets:
        exe = ROOT / "build" / (target + ".exe")
        if not exe.exists():
            results[target] = {"status": "missing-exe", "exit": None}
            continue
        try:
            proc = subprocess.run([str(exe)], cwd=ROOT, capture_output=True,
                                  text=True, timeout=TIMEOUT, errors="replace")
            out = proc.stdout + proc.stderr
            results[target] = {
                "status": "pass" if proc.returncode == 0 else "fail",
                "exit": proc.returncode,
                "summary": out.strip().splitlines()[-6:],
                "fail_lines": [ln for ln in out.splitlines()
                               if "FAIL" in ln or "MISMATCH" in ln][:6],
            }
        except subprocess.TimeoutExpired:
            results[target] = {"status": "timeout", "exit": None}
    for row in data["rows"]:
        target = row.get("differential_target")
        if target and target in results:
            row["differential_result"] = results[target]
        if row.get("mutation_result_reported"):
            row["mutation_result_reported"]["status"] = "reported_only"
    LEDGER.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    summary = {
        "targets": len(targets),
        "pass": sum(1 for v in results.values() if v["status"] == "pass"),
        "fail": sum(1 for v in results.values() if v["status"] == "fail"),
        "missing_exe": sum(1 for v in results.values() if v["status"] == "missing-exe"),
        "timeout": sum(1 for v in results.values() if v["status"] == "timeout"),
        "failures": {k: v for k, v in results.items() if v["status"] != "pass"},
    }
    RESULTS.write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: v for k, v in summary.items() if k != "failures"}, indent=2))
    print("non-passing:", ", ".join(summary["failures"]) or "none")


if __name__ == "__main__":
    main()
