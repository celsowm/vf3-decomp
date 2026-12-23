#!/usr/bin/env python3
"""Fit the select-screen head projection on every TA list of a range.

For each list, the slot-3 head vertices of MKAO_<code>.POL are matched to the
captured TA vertices by UV (as select_screen_data.py does) and one 3x4
projection is solved per list.  Printing how that matrix changes over the
lists shows whether the head moves rigidly and by how much.

  python tools/select_head_motion.py extract/analysis/native_select_roster_retail/reference_ta.bin AKI 262 330
  python tools/select_head_motion.py extract/analysis/native_select_roster_retail/reference_ta.bin --verify
"""
import argparse
import mmap
import re
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
import select_screen_data as ssd
from ta_split import BLOCK, MARKER


def frames(path, lo, hi):
    with path.open("rb") as source, mmap.mmap(source.fileno(), 0, access=mmap.ACCESS_READ) as data:
        marks = [(m.start(), struct.unpack_from("<I", data, m.start() + 4)[0])
                 for m in re.finditer(re.escape(MARKER), data) if m.start() % BLOCK == 0]
        for (start, _), (end, frame) in zip(marks, marks[1:]):
            if lo <= frame <= hi:
                yield frame, bytes(data[start + BLOCK:end])


def fit(data, points):
    meshes = ssd.defaultdict(lambda: ssd.defaultdict(set))
    for row in points.splitlines():
        slot, texture, uv, *p = row.split()
        if slot == "3":
            meshes[int(texture)][int(uv, 16)].add(tuple(map(float, p)))
    pairs = []
    for ta in ssd.ta_vertices(data).values():
        for pol in meshes.values():
            keys = [k for k in ta.keys() & pol.keys() if len(ta[k]) == len(pol[k]) == 1]
            pairs += [next(iter(pol[k])) + next(iter(ta[k])) for k in keys]
    if len(pairs) < 8:
        return None
    a = np.array(sorted(set(pairs)))
    xyz = np.c_[a[:, :3], np.ones(len(a))]
    tgt = np.c_[a[:, 6:8] / a[:, 8:9], 1 / a[:, 8:9]]
    m, *_ = np.linalg.lstsq(xyz, tgt, rcond=None)
    err = np.max(np.abs((xyz @ m)[:, :2] / (xyz @ m)[:, 2:] - a[:, 6:8]))
    return m.T, len(a), err


SPIN_UNITS = 6  # per TA list, about the model Z axis, negative
LIGHT_UNITS = 262  # per TA list, positive, in the head's own frame (256 + 6)


def verify(ta, models, exporter):
    """Predict every head list from its first one and report the worst error.

    The port turns the first list's projection by -SPIN_UNITS/65536 turn per
    list about model Z and its light by +LIGHT_UNITS/65536 turn per list; both
    are compared with what is solved from each captured list (screen px and
    light intensity)."""
    from scipy.optimize import least_squares
    for code, last in ssd.ROSTER:
        pts = subprocess.check_output([exporter, models / f"MKAO_{code}.POL"], text=True)
        caps = dict(frames(ta, last - ssd.SPIN_SEARCH, last))
        first = ssd.spin_start(caps, last)
        base = ssd.project(caps[first], pts)
        worst_px = worst_light = 0.0
        first_pairs = pair_points(caps[first], pts)
        lt0 = base[1]
        resid = np.abs(lt0[0] + np.maximum(0, first_pairs[:, 3:6] @ lt0[1:]) - first_pairs[:, 9]).max()
        run = [f for f in sorted(caps) if f >= first and ssd.head_visible(caps[f])]
        for f in run:
            pairs = pair_points(caps[f], pts)
            if pairs is None:
                continue
            th = -(f - first) * SPIN_UNITS * 2 * np.pi / 65536
            c, s_ = np.cos(th), np.sin(th)
            m = base[0].copy()
            m[:, 0], m[:, 1] = base[0][:, 0] * c + base[0][:, 1] * s_, \
                -base[0][:, 0] * s_ + base[0][:, 1] * c
            xyz = np.c_[pairs[:, :3], np.ones(len(pairs))]
            proj = xyz @ m.T
            px = np.abs(proj[:, :2] / proj[:, 2:] - pairs[:, 6:8]).max()
            psi = (f - first) * LIGHT_UNITS * 2 * np.pi / 65536
            lt = base[1].copy()
            lt[1] = np.cos(psi) * base[1][1] - np.sin(psi) * base[1][2]
            lt[2] = np.sin(psi) * base[1][1] + np.cos(psi) * base[1][2]
            inten = lt[0] + np.maximum(0, pairs[:, 3:6] @ lt[1:])
            worst_px = max(worst_px, px)
            worst_light = max(worst_light, np.abs(inten - pairs[:, 9]).max())
        rigid, sway = part_report(caps, first, run, pts, base)
        print(f"{code}: parts rigid {rigid} swaying {sway}")
        print(f"{code}: lists {first}..{run[-1]} ({len(run)}), worst projection error "
              f"{worst_px:.4f} px, worst light error {worst_light:.4f} "
              f"(fit residual on the first list {resid:.4f})")


def part_report(caps, first, run, pts, base):
    """Which rigid parts stay on the capture for the whole run (rigid) and
    which leave it (swaying: the port draws them in their first-list pose)."""
    rows = ssd.defaultdict(list)
    for r in pts.splitlines():
        slot, _, _, *p = r.split()
        rows[int(slot)].append(tuple(map(float, p[:3])))
    parts = ssd.find_parts(caps[first], pts, base[0])
    off = {}
    for f in run:
        th = -(f - first) * SPIN_UNITS * 2 * np.pi / 65536
        c, s_ = np.cos(th), np.sin(th)
        m = base[0].copy()
        m[:, 0], m[:, 1] = base[0][:, 0] * c + base[0][:, 1] * s_, \
            -base[0][:, 0] * s_ + base[0][:, 1] * c
        t = np.array([v[:3] for g in ssd.ta_vertices(caps[f]).values()
                      for vs in g.values() for v in vs])
        for i, (slot, a) in enumerate(parts):
            p = np.unique(np.array(rows[slot]), axis=0)
            h = np.c_[p @ a[:, :3].T + a[:, 3], np.ones(len(p))] @ m.T
            sc = np.c_[h[:, 0] / h[:, 2], h[:, 1] / h[:, 2], 1 / h[:, 2]]
            hit = np.mean([np.any((abs(t[:, 0] - x) < .05) & (abs(t[:, 1] - y) < .05) &
                                  (abs(t[:, 2] - z) < .003 * abs(z))) for x, y, z in sc])
            off[i] = max(off.get(i, 0.0), 1 - hit)
    rigid = [slot for i, (slot, _) in enumerate(parts) if off[i] < .01]
    sway = [slot for i, (slot, _) in enumerate(parts) if off[i] >= .01]
    return rigid, sway


def pair_points(data, points):
    meshes = ssd.defaultdict(lambda: ssd.defaultdict(set))
    for row in points.splitlines():
        slot, texture, uv, *p = row.split()
        if slot == "3":
            meshes[int(texture)][int(uv, 16)].add(tuple(map(float, p)))
    pairs = []
    for ta in ssd.ta_vertices(data).values():
        for pol in meshes.values():
            keys = [k for k in ta.keys() & pol.keys() if len(ta[k]) == len(pol[k]) == 1]
            group = sorted(next(iter(pol[k])) + next(iter(ta[k])) for k in keys)
            if len(group) < 8:
                continue
            a = np.array(group)
            xyz = np.c_[a[:, :3], np.ones(len(a))]
            targets = np.c_[a[:, 6:8] / a[:, 8:9], 1 / a[:, 8:9]]
            transform, *_ = np.linalg.lstsq(xyz, targets, rcond=None)
            if np.max(np.abs(xyz @ transform - targets)) < .0002:  # as ssd.project
                pairs += group
    return np.array(sorted(set(pairs))) if pairs else None


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("ta", type=Path)
    p.add_argument("code", nargs="?")
    p.add_argument("lo", type=int, nargs="?")
    p.add_argument("hi", type=int, nargs="?")
    p.add_argument("--verify", action="store_true",
                   help="check the port's spin model against every head list of the roster")
    p.add_argument("--models", type=Path, default=Path("extract/gamedata"))
    p.add_argument("--exporter", type=Path, default=Path("build/select_model_points.exe"))
    a = p.parse_args()
    if a.verify:
        return verify(a.ta, a.models, a.exporter)
    pts = subprocess.check_output([a.exporter, a.models / f"MKAO_{a.code}.POL"], text=True)
    prev = None
    for frame, data in frames(a.ta, a.lo, a.hi):
        r = fit(data, pts)
        if r is None:
            print(frame, "no fit")
            continue
        m, n, err = r
        d = 0.0 if prev is None else float(np.max(np.abs(m - prev)))
        print(f"{frame} n={n} err={err:.5f} dmax={d:.5f} row0={np.round(m[0], 3)}")
        prev = m


if __name__ == "__main__":
    main()
