#!/usr/bin/env python3
"""Audit retail ST0B support points against fighter pose attachments."""

from __future__ import annotations

import argparse
import json
import math
import mmap
from pathlib import Path

from stage_objects import checkpoint_field, training_platform_frames
from st0b_write_order import BEFORE_PLATFORM_UPDATE


SUPPORT_PAIRS = ((4, 5), (11, 12))
POSE_ROWS = (4, 9, 14, 17)


def vector(state, address):
    return tuple(checkpoint_field(state, address + axis * 4, "<f")[0]
                 for axis in range(3))


def matrix(state, address):
    return tuple(checkpoint_field(state, address + index * 4, "<f")[0]
                 for index in range(16))


def dist(left, right):
    return math.sqrt(sum((a - b) ** 2 for a, b in zip(left, right)))


def audit(capture: Path, samples: int, skip: int, verify_pair_centers: bool):
    paths = sorted(capture.glob("reference_state.bin.[0-9][0-9][0-9][0-9][0-9][0-9]"))
    selected = paths[skip:skip + samples]
    frames = list(training_platform_frames(
        capture, samples, checkpoint=BEFORE_PLATFORM_UPDATE, skip=skip))
    if len(selected) != samples:
        raise ValueError(f"expected {samples} full checkpoints, found {len(selected)}")

    frame_rows = []
    distances = {}
    point_offsets = {}
    center_offsets = {}
    for path, frame in zip(selected, frames, strict=True):
        with path.open("rb") as source, mmap.mmap(source.fileno(), 0, access=mmap.ACCESS_READ) as state:
            for actor_index, actor_info in enumerate(frame["actors"]):
                actor = frame["actor_y_addresses"][actor_index] - 0x14
                points_pointer = checkpoint_field(state, actor + 0x138C, "<I")[0]
                if points_pointer & 3:
                    raise ValueError(f"{path}: actor {actor_index} point table is unaligned")
                mask = checkpoint_field(state, actor + 0x14D8, "<I")[0]
                if mask & ~((1 << 28) - 1):
                    raise ValueError(f"{path}: actor {actor_index} mask exceeds 28 points: {mask:#x}")
                mass = checkpoint_field(state, actor + 0x141C, "<f")[0]
                pose_matrices = {
                    row: matrix(state, actor + 0x180 + row * 64)
                    for row in POSE_ROWS
                }
                pose = {row: tuple(pose_matrices[row][12:15]) for row in POSE_ROWS}
                contacts = {
                    point: vector(state, points_pointer + point * 12)
                    for point in range(28) if mask & (1 << point)
                }
                if len(contacts) != mask.bit_count():
                    raise ValueError(f"{path}: actor {actor_index} contact table is incomplete")

                centers = []
                pair_distances = {}
                for pair_index, pair in enumerate(SUPPORT_PAIRS):
                    if not all(point in contacts for point in pair):
                        continue
                    center = tuple(sum(contacts[point][axis] for point in pair) * 0.5
                                   for axis in range(3))
                    centers.append({"points": list(pair), "position": center})
                    row = 4 if pair_index == 0 else 9
                    delta = tuple(center[axis] - pose[row][axis] for axis in range(3))
                    local = tuple(sum(pose_matrices[row][column * 4 + axis] * delta[axis]
                                      for axis in range(3)) for column in range(3))
                    center_offsets.setdefault((actor_index, pair_index), []).append(local)
                    for row in POSE_ROWS:
                        distance = dist(center, pose[row])
                        pair_distances[f"pair{pair_index}_row{row}"] = distance
                        distances.setdefault((actor_index, pair_index, row), []).append(distance)

                for point, row in ((4, 4), (5, 4), (11, 9), (12, 9)):
                    if point not in contacts:
                        continue
                    delta = tuple(contacts[point][axis] - pose[row][axis] for axis in range(3))
                    # The matrices are column-major. Their rigid rotation maps
                    # local offsets to the captured support-point coordinates.
                    local = tuple(sum(pose_matrices[row][column * 4 + axis] * delta[axis]
                                      for axis in range(3)) for column in range(3))
                    point_offsets.setdefault((actor_index, point), []).append(local)

                frame_rows.append({
                    "game_frame": frame["game_frame"],
                    "phase": frame["phase"],
                    "actor": actor_index,
                    "fighter_kind": actor_info["identity"],
                    "point_table": f"0x{points_pointer:08x}",
                    "root": actor_info["position"],
                    "mass": mass,
                    "contact_mask": f"0x{mask:08x}",
                    "contacts": {str(point): position for point, position in contacts.items()},
                    "pair_centers": centers,
                    "pose_rows": {str(row): pose[row] for row in POSE_ROWS},
                    "pair_distances": pair_distances,
                })

    summaries = []
    for actor_index, actor_info in enumerate(frames[0]["actors"]):
        actor_summary = {"actor": actor_index, "fighter_kind": actor_info["identity"], "pairs": []}
        for pair_index, pair in enumerate(SUPPORT_PAIRS):
            rows = []
            for row in POSE_ROWS:
                values = distances.get((actor_index, pair_index, row), [])
                rows.append({
                    "pose_row": row,
                    "samples": len(values),
                    "mean_distance": sum(values) / len(values) if values else None,
                    "max_distance": max(values) if values else None,
                })
            actor_summary["pairs"].append({"points": list(pair), "pose_rows": rows})
        summaries.append(actor_summary)

    offset_summaries = []
    for actor_index, actor_info in enumerate(frames[0]["actors"]):
        for point, row in ((4, 4), (5, 4), (11, 9), (12, 9)):
            values = point_offsets.get((actor_index, point), [])
            if not values:
                continue
            mean = tuple(sum(value[axis] for value in values) / len(values)
                         for axis in range(3))
            offset_summaries.append({
                "actor": actor_index,
                "fighter_kind": actor_info["identity"],
                "point": point,
                "pose_row": row,
                "samples": len(values),
                "mean_local_offset": mean,
                "max_deviation": max(dist(value, mean) for value in values),
            })

    center_offset_summaries = []
    for actor_index, actor_info in enumerate(frames[0]["actors"]):
        for pair_index, pair in enumerate(SUPPORT_PAIRS):
            values = center_offsets.get((actor_index, pair_index), [])
            if not values:
                continue
            mean = tuple(sum(value[axis] for value in values) / len(values)
                         for axis in range(3))
            center_offset_summaries.append({
                "actor": actor_index,
                "fighter_kind": actor_info["identity"],
                "points": list(pair),
                "pose_row": 4 if pair_index == 0 else 9,
                "samples": len(values),
                "mean_local_offset": mean,
                "max_deviation": max(dist(value, mean) for value in values),
            })

    if verify_pair_centers:
        for actor_index in range(len(frames[0]["actors"])):
            for pair_index in range(len(SUPPORT_PAIRS)):
                matched_row = 4 if pair_index == 0 else 9
                matched = distances.get((actor_index, pair_index, matched_row), [])
                obsolete_row = 14 if pair_index == 0 else 17
                obsolete = distances.get((actor_index, pair_index, obsolete_row), [])
                if not matched or max(matched) > 0.1:
                    raise ValueError(
                        f"actor {actor_index} pair {pair_index}: attachment {matched_row} "
                        f"does not follow the contact center (max {max(matched, default=float('inf')):.6g})")
                if len(obsolete) != len(matched) or min(obsolete) < 0.8:
                    raise ValueError(
                        f"actor {actor_index} pair {pair_index}: old attachment {obsolete_row} "
                        "unexpectedly approaches the contact center or has incomplete samples")

    return {
        "capture": str(capture),
        "checkpoint_pc": f"0x{BEFORE_PLATFORM_UPDATE:08x}",
        "sample_count": samples,
        "frames": frame_rows,
        "summary": summaries,
        "support_point_offsets": offset_summaries,
        "support_center_offsets": center_offset_summaries,
        "verified_pair_center_rows": verify_pair_centers,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("--samples", type=int, default=28)
    parser.add_argument("--skip", type=int, default=0)
    parser.add_argument("--verify-pair-centers", action="store_true")
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    if args.samples <= 0 or args.skip < 0:
        parser.error("--samples must be positive and --skip nonnegative")
    try:
        report = audit(args.capture, args.samples, args.skip, args.verify_pair_centers)
        rendered = json.dumps(report, indent=2, allow_nan=False) + "\n"
        if args.out:
            args.out.write_text(rendered, encoding="utf-8")
        for actor in report["summary"]:
            for pair in actor["pairs"]:
                rows = {row["pose_row"]: row for row in pair["pose_rows"]}
                expected = 4 if pair["points"] == [4, 5] else 9
                old = 14 if pair["points"] == [4, 5] else 17
                print(f"actor {actor['actor']} kind {actor['fighter_kind']} points {pair['points']}: "
                      f"row {expected} n={rows[expected]['samples']} mean/max "
                      f"{rows[expected]['mean_distance']:.6f}/"
                      f"{rows[expected]['max_distance']:.6f}; "
                      f"row {old} n={rows[old]['samples']} mean/max "
                      f"{rows[old]['mean_distance']:.6f}/"
                      f"{rows[old]['max_distance']:.6f}")
        for point in report["support_point_offsets"]:
            offset = ", ".join(f"{value:.6f}" for value in point["mean_local_offset"])
            print(f"actor {point['actor']} kind {point['fighter_kind']} point {point['point']} "
                  f"vs row {point['pose_row']}: local offset ({offset}), "
                  f"n={point['samples']} max spread={point['max_deviation']:.6g}")
        for center in report["support_center_offsets"]:
            offset = ", ".join(f"{value:.6f}" for value in center["mean_local_offset"])
            print(f"actor {center['actor']} kind {center['fighter_kind']} pair {center['points']} "
                  f"vs row {center['pose_row']}: local offset ({offset}), "
                  f"n={center['samples']} max spread={center['max_deviation']:.6g}")
        if args.out:
            print(f"wrote {args.out}")
    except (OSError, ValueError, IndexError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
