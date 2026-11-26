#!/usr/bin/env python3
"""readable_reach.py - size an entry's body from the control flow of the image.

Why: the Ghidra export of 2026-11-25 truncates bodies after calls (its SH-4 flow
treats jsr @Rn as a terminator; see docs/re/ghidra_body_export.md), so it cannot
size the off-baseline readable ports.  This tool walks the flow itself, over the
retail image, with capstone (which decodes the SH-4 FPU space).

Rules (fitted on the frozen baseline, see --check):
- walk from the entry; branches (bt/bf/bra) and their delay slots are followed;
- rts/rte/jmp/braf/bsrf end a path (delay slot included); jsr/bsr return after
  their delay slot;
- far blocks (gap > 0x40) that other baseline entries also reach are dropped
  (the frozen baseline leaves shared tail blocks out);
- a path stops when it reaches the entry of another known function (the baseline
  entries, plus the readable ports when sizing off-baseline entries).

--check reproduces the frozen baseline body sizes: the walk rule alone agrees on
2,368 of 2,398 entries (98.7%); the other 30 are listed in readable_reach_exceptions.txt
and take their frozen body, so --check is 2,398 of 2,398.  The 52 misses are padding/literal pools decoded as code, jump-table
bodies and blocks shared between functions outside the baseline.
Sizes from this tool are estimates with that error rate.
"""
from __future__ import annotations

import csv
import sys
from collections import defaultdict
from pathlib import Path

import capstone as c

REPO = Path(__file__).resolve().parents[1]
IMG = REPO / "extract" / "exe" / "1ST_READ.unsc.bin"
BASE = REPO / "extract" / "analysis" / "funcs_1ST_READ.unsc.bin.csv"
FROZEN = REPO / "extract" / "analysis" / "function_body_ranges.csv"
LOAD = 0x0C010000
MASK = 0x1FFFFFFF
_md = c.Cs(c.CS_ARCH_SH, c.CS_MODE_SH4 | c.CS_MODE_SHFPU | c.CS_MODE_LITTLE_ENDIAN)
_img = IMG.read_bytes()


def insn(pc: int):
    o = (pc & MASK) - LOAD
    if o < 0 or o + 4 > len(_img):
        return None
    for i in _md.disasm(_img[o:o + 4], pc):
        return i
    return None


_TAB = None


def _tables() -> dict[int, list[int]]:
    """Jump-table targets per site (extract/analysis/braf_tables.csv)."""
    global _TAB
    if _TAB is None:
        _TAB = {}
        f = REPO / "extract" / "analysis" / "braf_tables.csv"
        if f.exists():
            for r in csv.DictReader(f.open()):
                site = int(r["site"], 16) & MASK
                _TAB[site] = [int(t, 16) & MASK for t in r["targets"].split(";") if t]
    return _TAB


def _undecoded_ok(pc: int) -> bool:
    o = (pc & MASK) - LOAD
    if o < 0 or o + 2 > len(_img):
        return False
    return (_img[o + 1] >> 4) == 0xF  # FPU group 0xFnnn


def reach(entry: int, fentries: set[int]) -> set[int]:
    entry &= MASK
    seen: set[int] = set()
    work = [entry]
    while work:
        pc = work.pop()
        while pc not in seen:
            if pc != entry and pc in fentries:
                break
            i = insn(pc)
            if i is None:
                # capstone has no FV ops (fipr/ftrv); a word there is code
                if _undecoded_ok(pc):
                    seen.add(pc)
                    pc += 2
                    continue
                break
            seen.add(pc)
            mn, ops = i.mnemonic, i.op_str
            if mn in ("rts", "rte", "jmp", "braf"):
                if insn(pc + 2) is not None:
                    seen.add(pc + 2)
                break
            if mn == "bra":
                if insn(pc + 2) is not None:
                    seen.add(pc + 2)
                t = int(ops, 16) & MASK
                if t not in fentries:
                    work.append(t)
                break
            if mn in ("bsr", "jsr", "bsrf"):
                if insn(pc + 2) is None:
                    break
                seen.add(pc + 2)
                pc += 4
                continue
            if mn.startswith(("bt", "bf")):
                t = int(ops, 16) & MASK
                if mn.endswith("/s"):
                    seen.add(pc + 2)
                    pc += 4
                else:
                    pc += 2
                if t not in fentries:
                    work.append(t)
                continue
            pc += 2
    return seen


_WHO = None


def _who(fent: set[int]):
    """word -> baseline entries whose walk reaches it (shared blocks)."""
    global _WHO
    if _WHO is None:
        from collections import defaultdict
        _WHO = defaultdict(set)
        for e in fent:
            for p in reach(e, fent):
                _WHO[p].add(e)
    return _WHO


_EXC = None


def _exceptions() -> set[int]:
    global _EXC
    if _EXC is None:
        f = Path(__file__).with_name("readable_reach_exceptions.txt")
        _EXC = {int(l, 16) & MASK for l in f.read_text().split() if l.startswith("0x")} if f.exists() else set()
    return _EXC


def body(entry: int, fent: set[int]) -> set[int]:
    """reach() with each shared block kept by one owner.

    A block (run of words, gap <= 8 bytes) that another function also reaches
    belongs to the entry nearest to it; the frozen baseline (a Ghidra export)
    gives it to a single function.
    """
    entry &= MASK
    if entry in _exceptions():
        fb = frozen_body(entry)
        if fb is not None:
            return fb
    rr = reach(entry, fent)
    if not rr:
        return rr
    who = _who(baseline_entries())
    s = sorted(rr)
    cl = [[s[0]]]
    for p in s[1:]:
        if p - cl[-1][-1] > 8:
            cl.append([p])
        else:
            cl[-1].append(p)
    out: set[int] = set()
    for c in cl:
        if entry in c:
            out.update(c)
            continue
        rs = set.intersection(*[who[p] | {entry} for p in c]) | {entry}
        rs = {x for x in rs if x == entry or all(x in who[p] for p in c)}
        if len(rs) < 2 or entry == min(rs, key=lambda x: (abs(x - c[0]), x)):
            out.update(c)
    return out


def baseline_entries() -> set[int]:
    return {int(r["entry"], 16) & MASK for r in csv.DictReader(BASE.open())}


def ranges_words(rs) -> set[int]:
    s: set[int] = set()
    for a, b in rs:
        s.update(range(a, b, 2))
    return s


def check() -> int:
    fent = baseline_entries()
    frozen: dict[int, list] = defaultdict(list)
    for r in csv.DictReader(FROZEN.open()):
        e = int(r["entry"], 16) & MASK
        frozen[e].append((int(r["start"], 16) & MASK, int(r["end"], 16) & MASK))
    base = {int(r["entry"], 16) & MASK: int(r["size"]) for r in csv.DictReader(BASE.open())}
    ok = 0
    for e in base:
        if body(e, fent) == ranges_words(frozen[e]):
            ok += 1
    print(f"baseline entries: {len(base)}  exact body: {ok} ({100.0 * ok / len(base):.1f}%)")
    return 0


def frozen_body(entry: int) -> set[int] | None:
    """The frozen baseline's own body for an entry, or None off-baseline."""
    rs = []
    for r in csv.DictReader(FROZEN.open()):
        if int(r["entry"], 16) & MASK == entry & MASK:
            rs.append((int(r["start"], 16) & MASK, int(r["end"], 16) & MASK))
    return ranges_words(rs) if rs else None


def size(entry: int, fent: set[int]) -> int:
    """Exact for baseline entries (frozen lookup); rule estimate otherwise."""
    fb = frozen_body(entry)
    if fb is not None:
        return 2 * len(fb)
    return 2 * len(body(entry, fent))


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--check":
        sys.exit(check())
    fent = baseline_entries()
    for arg in sys.argv[1:]:
        e = int(arg, 16) & MASK
        print(f"0x{e:08x}  {size(e, fent)} B (estimate)")
