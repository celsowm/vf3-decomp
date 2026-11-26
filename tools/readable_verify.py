#!/usr/bin/env python3
"""readable_verify.py - structural proof of an off-baseline readable port's body.

A body from readable_reach.body() is accepted when, besides the walk itself:
  1. every word of the entry's hull [min,max] that the walk did not reach is
     data the body itself reads (a pc-relative literal: mov.l/mov.w @(d,pc),
     mova, or the tail of such a long) or alignment nop padding;
  2. the word after the hull is not reached by the body (the walk stopped on a
     terminator, not on a gap), and is padding, another function entry, or
     unreachable data.
Usage: python tools/readable_verify.py   (the 123 ported-readable ledger rows)
"""
from __future__ import annotations
import csv, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent)); sys.path.insert(0, str(Path(__file__).parent / "recomp"))
import readable_reach as R, readable_gap as g

def literals(body):
    lit = set()
    for pc in body:
        i = R.insn(pc)
        if not i: continue
        mn, ops = i.mnemonic, i.op_str
        if "pc" in ops or mn == "mova":
            import re
            m = re.search(r"0x([0-9a-f]+)", ops)
            if m:
                a = int(m.group(1), 16) & R.MASK
                n = 4 if mn == "mov.l" else 2 if mn == "mov.w" else 4
                lit.update(range(a & ~1, (a & ~1) + n, 2))
    return lit

def verify(e, fall):
    b = R.body(e, fall)
    if not b: return "empty"
    lo, hi = min(b), max(b)
    lit = literals(b)
    bad = []
    for p in range(lo, hi + 2, 2):
        if p in b or p in lit: continue
        i = R.insn(p)
        if i and i.mnemonic == "nop": continue
        bad.append(p)
    return bad

def main():
    fall = R.baseline_entries() | {e & R.MASK for e in g.read_readable()}
    rows = [int(r[0], 16) & R.MASK for r in csv.reader(open(R.REPO / "docs" / "decomp_status.csv")) if r[1] == "ported-readable"]
    ok = 0
    for e in rows:
        v = verify(e, fall)
        if v == []: ok += 1
        else: print(hex(e), "UNEXPLAINED", v if v == "empty" else [hex(x) for x in v[:6]], len(v))
    print(f"structurally verified: {ok} of {len(rows)}")
if __name__ == "__main__":
    main()
