#!/usr/bin/env python3
"""Recover Normal Mode profile strips and local-to-screen head projections."""
import argparse
from collections import defaultdict
from io import StringIO
import mmap
from pathlib import Path
import re
import struct
import subprocess

import numpy as np
from scipy.optimize import least_squares

from ta_split import BLOCK, MARKER
from title_sprites import rectangle


# Ending TA markers for settled lists in the grid's row-major order.
ROSTER = (
    ("AKI", 316), ("PAI", 394), ("LAU", 448), ("WOL", 503),
    ("JEF", 560), ("KAG", 617), ("SAR", 936), ("JAC", 872),
    ("SUI", 818), ("TOU", 780), ("AIK", 722), ("RIK", 685),
)
ATLAS = 0x4C800
EYE_COSTUME = {"AKI": 0, "JAC": 1, "SAR": 2, "KAG": 3, "LAU": 4, "JEF": 5,
               "PAI": 6, "WOL": 7, "SUI": 8, "TOU": 10, "AIK": 11, "RIK": 12}


# A head is drawn from the list it appears on until the cursor moves; the
# search for that list never goes further back than this many lists.
SPIN_SEARCH = 130
HEAD_VERTICES = 600


def capture_frames(path):
    numbers = {frame - back for _, frame in ROSTER for back in range(SPIN_SEARCH + 1)}
    with path.open("rb") as source, mmap.mmap(source.fileno(), 0, access=mmap.ACCESS_READ) as data:
        marks = [(match.start(), struct.unpack_from("<I", data, match.start() + 4)[0])
                 for match in re.finditer(re.escape(MARKER), data) if match.start() % BLOCK == 0]
        return {frame: data[start + BLOCK:end]
                for (start, _), (end, frame) in zip(marks, marks[1:]) if frame in numbers}


def head_visible(data):
    return sum(len(s) for g in ta_vertices(data).values() for s in g.values()) > HEAD_VERTICES


def spin_start(captures, last):
    """First list of the unbroken run of head lists that ends at `last`."""
    first = last
    while first - 1 in captures and head_visible(captures[first - 1]):
        first -= 1
    return first


def profile(data):
    strips = []
    for i in range(0, len(data) - 2 * BLOCK, BLOCK):
        pcw, _, _, tcw = struct.unpack_from("<4I", data, i)
        if pcw != 0xA2000009 or tcw != ATLAS:
            continue
        x, y, x1, y1, u, v, u1, v1 = rectangle(data, i)
        if x < 350 or not 57 <= y <= 270:
            continue
        col, row = round(x / 10.32), round((y - 58) / 30)
        box = tuple(round(value * 512) for value in (u, v, u1, v1))
        if abs(x1 - x - 1.29 * (box[2] - box[0])) > .01 or \
                abs(y1 - y - 1.25 * (box[1] - box[3] - 1)) > .01:
            raise ValueError("unexpected profile sprite bounds")
        strips.append((col, row, *box))
    if len(strips) != 17:
        raise ValueError(f"expected 17 profile strips, found {len(strips)}")
    return sorted(strips, key=lambda item: (item[1], item[0]))


def ta_vertices(data):
    groups = defaultdict(lambda: defaultdict(set))
    pcw = tcw = 0
    for i in range(0, len(data), BLOCK):
        word, _, _, texture = struct.unpack_from("<4I", data, i)
        if word >> 29 == 4:
            pcw, tcw = word, texture
        if word >> 29 != 7 or not pcw & 8 or pcw & 1:
            continue
        x, y, z, _, _, intensity = struct.unpack_from("<6f", data, i + 4)
        if not (0 < x < 340 and 0 < y < 400 and .1 < z < 5):
            continue
        u, v = struct.unpack_from("<2I", data, i + 16)
        groups[tcw][(u & 0xFFFF0000) | (v >> 16)].add((x, y, z, intensity))
    return groups


def project(data, model_points):
    meshes = defaultdict(lambda: defaultdict(set))
    for row in model_points.splitlines():
        slot, texture, uv, *point = row.split()
        if slot == "3":
            meshes[int(texture)][int(uv, 16)].add(tuple(map(float, point)))
    candidates = []
    for ta in ta_vertices(data).values():
        for pol in meshes.values():
            pairs = sorted(next(iter(pol[k])) + next(iter(ta[k]))
                           for k in ta.keys() & pol.keys() if len(ta[k]) == len(pol[k]) == 1)
            if len(pairs) < 8:
                continue
            a = np.array(pairs)
            xyz = np.c_[a[:, :3], np.ones(len(a))]
            targets = np.c_[a[:, 6:8] / a[:, 8:9], 1 / a[:, 8:9]]
            transform, *_ = np.linalg.lstsq(xyz, targets, rcond=None)
            if np.max(np.abs(xyz @ transform - targets)) < .0002:
                candidates.extend(pairs)
    if not candidates:
        return None
    a = np.array(sorted(set(candidates)))
    xyz = np.c_[a[:, :3], np.ones(len(a))]
    targets = np.c_[a[:, 6:8] / a[:, 8:9], 1 / a[:, 8:9]]
    transform, *_ = np.linalg.lstsq(xyz, targets, rcond=None)
    fitted = xyz @ transform
    error = np.max(np.abs(fitted[:, :2] / fitted[:, 2:] - a[:, 6:8]))
    if error > .001:
        raise ValueError(f"inconsistent projection, max error {error:.6f} px")
    normals, intensities = a[:, 3:6], a[:, 9]
    light = least_squares(lambda value: value[0] + np.maximum(0, normals @ value[1:]) -
                          intensities, [.65, .5, .4, .3]).x
    return transform.T, light, len(a), error


HEAD_SLOTS = (0, 1, 3, 14, 16)  # face, head, eye meshes: drawn by the port's own paths
PART_ERROR = 1e-5   # head units; fits are exact (about 1e-7) or not rigid at all
PART_MIN_POINTS = 6
PART_INSTANCES = 4
PART_TABLE = 32


def _kabsch(a, b):
    ca, cb = a.mean(0), b.mean(0)
    u, _, vt = np.linalg.svd((a - ca).T @ (b - cb))
    d = np.diag([1, 1, np.sign(np.linalg.det(vt.T @ u.T))])
    r = vt.T @ d @ u.T
    return r, cb - r @ ca


def _icp(by_key, targets):
    """Rigid local->head map taking the slot's vertices onto lifted TA points,
    pairing them by UV key (several model vertices can share a key).

    Other slots reuse a slot's UV keys, so some targets belong to another part:
    each pass keeps only the closest half of the pairs (trimmed ICP).  Returns
    (inlier count, r, t) with inliers counted within PART_ERROR."""
    every = np.array([p for v in by_key.values() for p in v])
    goal = np.array([q for _, q in targets])
    best = None
    for i, j in ((1, 2), (0, 2), (0, 1)):
        for degrees in range(0, 360, 30):
            c, s = np.cos(np.radians(degrees)), np.sin(np.radians(degrees))
            r = np.eye(3)
            r[i, i] = r[j, j] = c
            r[i, j], r[j, i] = -s, s
            t = goal.mean(0) - r @ every.mean(0)
            for step in range(40):
                a, b = [], []
                for key, q in targets:
                    cand = np.array(by_key[key])
                    a.append(cand[np.linalg.norm(cand @ r.T + t - q, axis=1).argmin()])
                    b.append(q)
                a, b = np.array(a), np.array(b)
                dist = np.linalg.norm(a @ r.T + t - b, axis=1)
                keep = dist <= np.sort(dist)[max(PART_MIN_POINTS, len(dist) // 2) - 1]
                if keep.sum() < PART_MIN_POINTS:
                    break
                r, t = _kabsch(a[keep], b[keep])
            dist = np.linalg.norm(a @ r.T + t - b, axis=1)
            inliers = int((dist < PART_ERROR).sum())
            if best is None or inliers > best[0]:
                best = (inliers, r, t)
    return best


def find_parts(data, points, head):
    """Rigid parts (slot, 3x4 local->head) that explain TA vertices the face
    and head do not.  `head` is the 3x4 projection solved from the head."""
    rows = defaultdict(list)
    for row in points.splitlines():
        slot, _, uv, *p = row.split()
        rows[int(slot)].append((int(uv, 16), tuple(map(float, p[:3]))))

    def screen(p):
        h = np.c_[p, np.ones(len(p))] @ head.T
        return np.c_[h[:, 0] / h[:, 2], h[:, 1] / h[:, 2], 1 / h[:, 2]]

    known = screen(np.unique(np.array([p for s in (1, 3) for _, p in rows[s]]), axis=0))
    left = []
    for tcw, group in ta_vertices(data).items():
        for key, verts in group.items():
            for x, y, z, _ in verts:
                near = (abs(known[:, 0] - x) < .05) & (abs(known[:, 1] - y) < .05) & \
                       (abs(known[:, 2] - z) < .003 * abs(z))
                if not near.any():
                    w = 1 / z
                    left.append((tcw, key, np.linalg.solve(
                        head[:, :3], np.array([x * w, y * w, w]) - head[:, 3])))
    by_slot = {}
    for slot in rows:
        if slot in HEAD_SLOTS:
            continue
        by_key = defaultdict(list)
        for key, p in rows[slot]:
            if p not in by_key[key]:
                by_key[key].append(p)
        by_slot[slot] = by_key
    parts = []
    # A slot can match in several passes (other parts first explain the shared
    # vertices), so keep going until a whole pass finds nothing new.
    progress = True
    while progress:
        progress = False
        for slot in sorted(by_slot):
            by_key = by_slot[slot]
            for tcw in sorted({item[0] for item in left}):
                pool = [(k, q) for t, k, q in left if t == tcw and k in by_key]
                if len(pool) < PART_MIN_POINTS:
                    continue
                inliers, r, t = _icp(by_key, pool)
                if inliers < PART_MIN_POINTS:
                    continue
                a = np.c_[r, t]
                if any(slot == other and np.abs(a - m).max() < PART_ERROR for other, m in parts):
                    continue
                model = np.array([p for v in by_key.values() for p in v]) @ r.T + t
                before = len(left)
                left = [(tc, k, q) for tc, k, q in left
                        if not (tc == tcw and k in by_key and
                                np.linalg.norm(model - q, axis=1).min() < PART_ERROR)]
                if len(left) < before:
                    parts.append((slot, a))
                    progress = True
    return parts


def write_data(stream, captures, models, exporter):
    strips = [profile(captures[frame]) for _, frame in ROSTER]
    labels = [strip for strip in strips[0] if strip[0] == 34]
    if len(labels) != 8 or any([s for s in row if s[0] == 34] != labels for row in strips):
        raise ValueError("profile labels differ")
    stream.write("/* Generated by tools/select_screen_data.py from the Normal Mode capture. */\n")
    stream.write("static const profile_strip profile_labels[] = {\n")
    for strip in labels:
        stream.write("    {" + ", ".join(map(str, strip)) + "},\n")
    stream.write("};\n\nstatic const profile_strip profile_values[][9] = {\n")
    for (code, _), row in zip(ROSTER, strips):
        fields = ["{" + ", ".join(map(str, s)) + "}" for s in row if s[0] != 34]
        stream.write("    { /* " + code + " */\n")
        for i in range(0, len(fields), 3):
            stream.write("        " + ", ".join(fields[i:i + 3]) + ",\n")
        stream.write("    },\n")
    stream.write("};\n\nstatic const select_part head_parts[][32] = {\n")
    head_part_counts = {}
    for code, last in ROSTER:
        points = subprocess.check_output([exporter, models / f"MKAO_{code}.POL"], text=True)
        frame = spin_start(captures, last)
        transform = project(captures[frame], points)[0]
        parts = find_parts(captures[frame], points, transform)
        if len(parts) > PART_TABLE:
            raise ValueError(f"{code}: {len(parts)} rigid parts, the table holds {PART_TABLE}")
        head_part_counts[code] = len(parts)
        print(f"{code}: rigid parts (slot x{len(parts)}): " +
              " ".join(str(slot) for slot, _ in parts))
        stream.write("    { /* " + code + " */\n")
        for slot, a in parts:
            stream.write(f"        {{{slot}, {{" + ", ".join(
                "{" + ", ".join(f"{v:.8f}f" for v in row) + "}" for row in a) + "}},\n")
        stream.write("    },\n")
    stream.write("};\n\nstatic const unsigned head_part_counts[] = {" +
                 ", ".join(str(head_part_counts[code]) for code, _ in ROSTER) + "};\n")
    stream.write("\nstatic const select_head head_views[] = {\n")
    for code, last in ROSTER:
        points = subprocess.check_output([exporter, models / f"MKAO_{code}.POL"], text=True)
        frame = spin_start(captures, last)
        result = project(captures[frame], points)
        if result is None:
            raise ValueError(f"no projection for {code} at TA {frame}")
        transform, light, count, error = result
        print(f"{code}: spin starts at TA {frame}, {count} vertices, maximum error {error:.6f} px")
        stream.write(f'    {{ "{code}", {EYE_COSTUME[code]}, {{ /* TA {frame}, first list of the head */\n')
        for row in transform:
            stream.write("        {" + ", ".join(f"{v:.8f}f" for v in row) + "},\n")
        stream.write("    }, {" + ", ".join(f"{v:.8f}f" for v in light) + "} },\n")
    stream.write("};\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ta", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--models", type=Path, default=Path("extract/gamedata"))
    parser.add_argument("--exporter", type=Path, default=Path("build/select_model_points.exe"))
    args = parser.parse_args()
    captures = capture_frames(args.ta)
    stream = StringIO()
    write_data(stream, captures, args.models, args.exporter)
    args.output.write_text(stream.getvalue(), encoding="ascii", newline="\n")


if __name__ == "__main__":
    main()
