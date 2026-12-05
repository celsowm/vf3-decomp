#!/usr/bin/env python3
"""Summarize the polygon replay's per-seed timeout audit CSV."""

import argparse
from collections import Counter
import csv
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path)
    parser.add_argument("--expect", type=int, default=1992)
    parser.add_argument("--require-matches", action="store_true")
    args = parser.parse_args()
    with args.report.open(newline="", encoding="utf-8") as report:
        rows = list(csv.DictReader(report))
    if len(rows) != args.expect or len({r["case"] for r in rows}) != len(rows):
        parser.error(f"expected {args.expect} unique case rows, got {len(rows)} rows")
    if args.require_matches:
        if len({r["seed"] for r in rows}) != len(rows):
            parser.error("audit contains duplicate RNG seeds")
        for row in rows:
            last = int(row["last_call"])
            if not (1 <= int(row["wrap_call"]) <= last and int(row["failed_pc"], 16) and
                    int(row.get("matched_boundaries") or "0") == last and
                    int(row["seeded_cross_call"]) <= last):
                parser.error(f"case {row['case']} has an unexplained or unmatched budget hit")
        print(f"{sum(int(r['matched_boundaries']) for r in rows)} helper boundaries verified")

    print(f"{len(rows)} reference budget hits")
    print("initial counts:", dict(sorted(Counter(int(r["initial_count"]) for r in rows).items())))
    categories = Counter()
    for row in rows:
        wrap = int(row["wrap_call"])
        seeded = int(row["seeded_cross_call"])
        repeat = int(row["repeat_candidate_call"])
        milestones = (
            (wrap, "count wrap"),
            (seeded, "classifier left seeded span"),
            (repeat, "repeated helper key"),
        )
        first = min((item for item in milestones if item[0]), default=(0, "no milestone"))
        categories[first[1]] += 1
    print("first observed milestone:", dict(categories))

    for label in ("wrap", "nominal_cross", "seeded_cross", "repeat_candidate"):
        calls = [int(r[f"{label}_call"]) for r in rows if int(r[f"{label}_call"])]
        print(f"{label}: {len(calls)} cases", end="")
        if calls:
            print(f", helper calls {min(calls)} through {max(calls)}", end="")
        print()
    print("wrap transitions:", dict(Counter(
        (r["wrap_before_r3"], r["wrap_r3"], r["wrap_ret"])
        for r in rows if int(r["wrap_call"])
    ).most_common()))
    pcs = Counter(r["failed_pc"] for r in rows)
    print(f"most common budget-hit PCs ({len(pcs)} distinct):", dict(pcs.most_common(5)))


if __name__ == "__main__":
    main()
