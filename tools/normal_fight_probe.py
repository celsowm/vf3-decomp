#!/usr/bin/env python3
"""Capture a single controller input in a cold Dreamcast Normal Mode match."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
from itertools import combinations_with_replacement
import json
from pathlib import Path
import struct
import subprocess
import sys

from flycast_capture import ROOT
from mtmap import SLOT_BYTES, SLOT_COUNT
from native_port_audit import AuditError, vfa_index


CAPTURE = Path(__file__).with_name("flycast_capture.py")
SELECTION = Path(__file__).with_name("vf3_select_roster_polls.txt")
REFERENCE = ROOT / "tools" / "emu" / "flycast-ref-build" / "flycast.exe"
# Order reached by the retained retail selection trace. Use the executable's
# fighter codes for the additional slots rather than costume names.
ROSTER = (
    ("akira", 0), ("pai", 6), ("lau", 4), ("wolf", 7), ("jef", 5), ("kag", 3),
    ("rik", 12), ("aik", 11), ("tou", 10), ("sui", 8), ("jac", 1), ("sar", 2),
)
ROUTES = {name: (kind, None, 825) for name, kind in ROSTER}
ROUTES.update(akira=(0, 1900, 825), wolf=(7, 2020, 875))
MASKS = {"neutral": 0, "punch": 0x400, "kick": 0x200, "throw": 0x404, "guard": 4}
STATE = ("game_frame", "stage", "identity", "motion", "motion_frame", "health", "x_bits", "y_bits", "z_bits")
MODEL_CODES = dict(akira="AKI", wolf="WOL", pai="PAI", lau="LAU")


def model_code(fighter):
    return MODEL_CODES.get(fighter, fighter.upper())


def motion_packages(path, index):
    """Validate one filename and offset table per unordered roster pairing."""
    codes = sorted([model_code(name) for name, _ in ROSTER] + ["DUR"])
    tables, problems = {}, []
    with path.open("rb") as archive:
        for left, right in combinations_with_replacement(codes, 2):
            pair = (left, right)
            forward, reverse = f"MT{left}{right}.BIN", f"MT{right}{left}.BIN"
            names = [name for name in dict.fromkeys((forward, reverse)) if name in index]
            if len(names) != 1:
                problems.append(dict(pair=pair, error="ambiguous package" if names else "missing package"))
                continue
            name = names[0]
            offset, size = index[name]
            archive.seek(offset)
            table = archive.read(min(size, SLOT_BYTES))
            if len(table) != SLOT_BYTES:
                problems.append(dict(pair=pair, package=name, error="short slot table"))
                continue
            slots = struct.unpack(f"<{SLOT_COUNT}I", table)
            populated = [slot for slot in slots if slot]
            if not populated or any(slot < SLOT_BYTES or slot >= size for slot in populated):
                problems.append(dict(pair=pair, package=name, error="invalid slot offsets"))
                continue
            tables[pair] = (name, slots)
    return tables, problems


def audit_startup_motion(row, tables):
    match = row.get("match")
    if not match:
        return
    costumes = {19: "PAI", 17: "LAU"}
    opponent = costumes.get(match["opponent"])
    if not opponent:
        row["motion_package_error"] = f"unmapped opponent costume {match['opponent']}"
        return
    pair = tuple(sorted((row["model"], opponent)))
    if pair not in tables:
        row["motion_package_error"] = f"no valid package for {' / '.join(pair)}"
        return
    name, slots = tables[pair]
    ids = [match["player_motion"], match["opponent_motion"]]
    response = match.get("move_probe", {}).get("response")
    if response:
        ids.append(response["motion"])
    missing = []
    for motion_id in sorted(set(ids)):
        first = (motion_id - 1) * 3
        if first < 0 or first + 3 > len(slots) or not all(slots[first:first + 3]):
            missing.append(motion_id)
    row["motion_package"] = dict(candidate=name, motion_ids=ids, missing_motion_rows=missing)


def selection_moves(fighter):
    index = next(i for i, (name, _) in enumerate(ROSTER) if name == fighter)
    moves = [tuple(int(value, base) for value, base in zip(line.split(), (10, 10, 16), strict=True))
             for line in SELECTION.read_text(encoding="ascii").splitlines() if line.strip()]
    menu = [move for move in moves if move[0] < 920]
    route = [move for move in moves if move[0] >= 920][:index]
    confirm = route[-1][0] + 68 if route else 985
    return menu + route + [(confirm, confirm + (5 if route else 10), 4)]


def live_match(path, kind):
    rows = samples(path, 1, sys.maxsize)
    poll = min((poll for poll, actor in rows if actor == 0 and (poll, 1) in rows), default=None)
    if poll is None:
        raise ValueError(f"{path}: capture did not reach an active match with both actors")
    player, opponent = (rows[poll, actor] for actor in (0, 1))
    if int(player["identity"]) != kind:
        raise ValueError(f"{path}: expected player identity {kind}, got {player['identity']}")
    if int(opponent["identity"]) < 0 or opponent["stage"] != player["stage"]:
        raise ValueError(f"{path}: missing opponent in the player's stage at poll {poll}")
    return dict(first_poll=poll, stage=int(player["stage"]), player=int(player["identity"]),
                opponent=int(opponent["identity"]), player_motion=int(player["motion"]),
                opponent_motion=int(opponent["motion"]))


def samples(path, first, last):
    with (path / "arcade_polls.csv").open(newline="") as source:
        return {
            (int(row["poll"]), int(row["actor"])): row
            for row in csv.DictReader(source)
            if row["scene"] == "7" and row["substate"] == "9"
            and first <= int(row["poll"]) < last
        }


def matched_samples(path, neutral, kind, press):
    rows, baseline = (samples(p, press - 12, press + 150) for p in (path, neutral))
    before = {(poll, actor) for poll, actor in rows if poll < press}
    if (not before or before != {key for key in baseline if key[0] < press}
            or any(any(rows[key][k] != baseline[key][k] for k in STATE) for key in before)):
        raise ValueError("the input and neutral runs diverged before the pulse")
    if any(int(capture[press, 0]["identity"]) != kind for capture in (rows, baseline)):
        raise ValueError("the capture selected a different fighter")
    return rows, baseline


def compare(path, neutral, kind, press, mask):
    rows, baseline = matched_samples(path, neutral, kind, press)
    if int(rows[press, 0]["dc_pressed"]) != mask or int(baseline[press, 0]["dc_pressed"]):
        raise ValueError(f"{path}: unexpected delivered mask at poll {press}")
    previous = {}
    for (poll, actor), row in rows.items():
        motion, health = int(row["motion"]), int(row["health"])
        if (motion, health) == previous.get(actor):
            continue
        previous[actor] = motion, health
        print(f"poll {poll}, game frame {row['game_frame']}, actor {actor}, "
              f"motion 0x{motion:03x} frame {row['motion_frame']}, life {health}")
    changed = next((row for key, row in sorted(rows.items()) if key[0] >= press and key[1] == 0
                    and key in baseline and row["motion"] != baseline[key]["motion"]), None)
    response = (dict(poll=int(changed["poll"]), game_frame=int(changed["game_frame"]),
                     motion=int(changed["motion"]), motion_frame=int(changed["motion_frame"]))
                if changed is not None else None)
    print(f"{path.name}: first player motion different from neutral: {response}")
    return dict(input_poll=press, input_mask=mask, response=response)


def probe(args, fighter, out):
    kind, press, frame = ROUTES[fighter]
    route = selection_moves(fighter)
    if args.poll is not None:
        press = args.poll
    neutral = args.compare / fighter if args.fighter == "all" and args.compare else args.compare
    if press is None and neutral:
        press = live_match(neutral, kind)["first_poll"] + 24
    if args.button != "neutral" and (press is None or press < route[-1][1]):
        raise ValueError("provide --poll after selection or --compare with a neutral match for this fighter")
    if not args.reuse:
        if out.exists():
            raise ValueError(f"{out}: existing capture directory, use --reuse")
        if press is not None:
            route.append((press, press + args.hold, MASKS[args.button]))
        pad = out.with_suffix(".pad")
        pad.parent.mkdir(parents=True, exist_ok=True)
        pad.write_text("".join(f"{start} {end} {mask:x}\n" for start, end, mask in route), encoding="ascii")
        subprocess.run([sys.executable, str(CAPTURE), "--emulator", str(args.emulator),
                       "--hle-bios", "--arcade-trace", "--arcade-pad", str(pad),
                       "--reference-title", "--reference-ta-word", "0xdeadbeef",
                       "--reference-frame", str(frame), "--timeout", str(args.timeout), "--out", str(out)],
                       check=True)
    match = live_match(out, kind)
    print(f"{fighter}: {match}", flush=True)
    if neutral and press is not None:
        match["move_probe"] = compare(out, neutral, kind, press, MASKS[args.button])
    return match


def probe_roster(args):
    assets = vfa_index(args.assets)
    args.out.mkdir(parents=True, exist_ok=True)

    def capture(entry):
        fighter, kind = entry
        model = model_code(fighter)
        expected = [f"{part}_{model}.{suffix}" for part in ("ROB", "MKAO") for suffix in ("POL", "TEX")]
        path = args.out / fighter
        row = dict(fighter=fighter, identity=kind, model=model, capture=str(path),
                   missing_models=sorted(set(expected) - assets.keys()))
        try:
            row["match"] = probe(args, fighter, path)
        except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
            row["error"] = str(error)
            print(f"{fighter}: {error}", file=sys.stderr, flush=True)
        return row

    with ThreadPoolExecutor(max_workers=args.jobs) as executor:
        rows = list(executor.map(capture, ROSTER))
    captured = sum("match" in row for row in rows)
    tables, problems = motion_packages(args.assets, assets)
    for row in rows:
        audit_startup_motion(row, tables)
    package_audit = dict(valid=len(tables), problems=problems)
    report = args.out / "report.json"
    report.write_text(json.dumps(dict(button=args.button, asset_archive=str(args.assets), fighters=rows,
                                      motion_packages=package_audit), indent=2) + "\n",
                      encoding="utf-8")
    print(f"{captured}/{len(rows)} fighters reached an active match: {report}")
    if args.compare:
        responses = sum(bool(row.get("match", {}).get("move_probe", {}).get("response")) for row in rows)
        print(f"{responses}/{len(rows)} had a player motion different from the neutral capture")
    matched = sum("motion_package" in row and not row["motion_package"]["missing_motion_rows"] for row in rows)
    print(f"{len(tables)} valid pair-package tables, {len(problems)} problems. "
          f"{matched}/{len(rows)} captured fights have all checked motion rows in the candidate package.")
    complete = captured == len(rows) and not any(row["missing_models"] for row in rows)
    if args.require_motion_packages:
        complete = (complete and not problems and matched == len(rows)
                    and (not args.compare or responses == len(rows)))
    return 0 if complete else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fighter", choices=(*ROUTES, "all"))
    parser.add_argument("button", choices=MASKS)
    parser.add_argument("out", type=Path, help="capture directory")
    parser.add_argument("--emulator", type=Path, default=REFERENCE)
    parser.add_argument("--poll", type=int, help="override the first poll of the pulse")
    parser.add_argument("--hold", type=int, default=5, help="pulse length in port A polls")
    parser.add_argument("--timeout", type=int, default=40)
    parser.add_argument("--compare", type=Path, help="neutral capture for the same fighter")
    parser.add_argument("--reuse", action="store_true", help="read the existing capture")
    parser.add_argument("--jobs", type=int, default=1, help="simultaneous Flycast runs with 'all'")
    parser.add_argument("--assets", type=Path, default=ROOT / "build/vf3_assets.vfa",
                        help="local VFA archive to audit with 'all'")
    parser.add_argument("--require-motion-packages", action="store_true",
                        help="with 'all', require every pair table and the captured motion rows")
    args = parser.parse_args()
    if args.hold < 1 or args.jobs < 1:
        parser.error("--hold and --jobs must be positive")
    if args.fighter == "all" and args.poll is not None:
        parser.error("use a fighter name to supply a fixed --poll")
    if args.fighter == "all" and args.button != "neutral" and not args.compare:
        parser.error("provide --compare with the output directory of 'all neutral'")
    if args.require_motion_packages and args.fighter != "all":
        parser.error("--require-motion-packages requires 'all'")
    try:
        if args.fighter == "all":
            return probe_roster(args)
        probe(args, args.fighter, args.out)
        return 0
    except (AuditError, OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        parser.exit(2, f"normal_fight_probe: {error}\n")


if __name__ == "__main__":
    sys.exit(main())
