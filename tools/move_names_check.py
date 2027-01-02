#!/usr/bin/env python3
"""Match named moves (tools/fetch_move_names.py) with the motions of the disc.

Both sides are independent: the disc gives commands, frames and damage through
tools/move_list.py, the community list gives names with the same three.  A name
is tied to a motion by its command; frames and damage then confirm it.

    python tools/move_names_check.py                     # counts per fighter
    python tools/move_names_check.py --fighter Akira     # every entry
    python tools/move_names_check.py --fighter Akira --missing

    python tools/move_names_check.py --write src/native/retail/move_names.c

Verdicts
    sure      command, and execution + active frames, agree
    command   the command agrees, the frames do not (or one side has none)
    frames    no such command; one motion has the same frames and damage
    none      nothing on the disc fits: a gap in our reading, or the list errs
"""
import argparse
import collections
import json
import re
import sys
from pathlib import Path

import move_list

ROOT = Path(__file__).resolve().parent.parent
NAMES = ROOT / "extract" / "analysis" / "move_names"
VERDICTS = ("sure", "command", "frames", "none")
# Command 24 with operand 08.  The entries the list writes with a held down
# ("[2_][6][P]") are the disc's commands with this test, so it reads as "was
# crouching".
CROUCHING = ("op", 0x24, "08")
# Commands asked for at the end of another motion (contexts 1 to 4 of
# tools/move_list.py); in the list they are the attacks out of a hop or jump.
AIR = "air "
DIGIT = {"↙": "1", "↓": "2", "↘": "3", "←": "4", "→": "6", "↖": "7",
         "↑": "8", "↗": "9"}


def site_steps(text):
    """"[P][+][K][4][3][P]" -> (("", "P+K"), ("43", "P")).  The list does not
    separate a follow-up from a button held together with the next one; [+]
    does."""
    steps, way, held, joined = [], "", [], False
    for token in re.findall(r"\[([^\]]+)\]", text):
        if token == "+":
            joined = True
        elif token in "PKGE":
            if held and not joined:
                steps.append((way, held))
                way, held = "", []
            held = held + [token]
            joined = False
        elif token[0].isdigit():
            if held:
                steps.append((way, held))
                way, held = "", []
            way += token[0]
            joined = False
    if held:
        steps.append((way, held))
    return tuple((w, "+".join(b for b in "PKGE" if b in h)) for w, h in steps)


def disc_steps(steps):
    """A path of move_list.Moves in the same form, or None when the pad value
    is not known.  Neutral is dropped: the list does not write it."""
    out = []
    for value, tests in steps:
        if value is None or value >> 8 > 4:
            return None
        way = "".join(DIGIT.get(t[1], "") for t in reversed(tests)
                      if t[0] == "dir")
        if CROUCHING in tests and not way.startswith("2"):
            way = "2" + way
        if value >> 8:
            way = AIR + way
        out.append((way, move_list.buttons(value)))
    return tuple(out)


def wanted(text):
    """The forms under which the disc may hold a listed command."""
    steps = site_steps(text)
    forms = {steps}
    if steps and steps[0][0].startswith("28"):      # a hop or jump first
        forms.add(((AIR + steps[0][0][2:], steps[0][1]),) + steps[1:])
    return forms


def number(text):
    found = re.match(r"\d+", text)
    return int(found.group()) if found else None


def motions(image, data, fighter):
    """{motion: (commands, (execution, active) or None, damages, catches)}"""
    table = {}
    moves = move_list.Moves(image, fighter)
    for word, steps in moves.found:
        if word is None or not word & 0xFFFF:
            continue
        table.setdefault(word & 0xFFFF, set()).add(disc_steps(steps))
    out = {}
    for motion, commands in table.items():
        frames, hits, catch = data.get(motion)
        out[motion] = (commands - {None},
                       (frames[0], frames[1] - frames[0]) if frames else None,
                       {h[0] for h in hits}, catch is not None)
    return out


def damage_fits(text, damages):
    low_high = [int(n) for n in re.findall(r"\d+", text)]
    return bool(low_high) and any(min(low_high) <= d <= max(low_high)
                                  for d in damages)


def by_command(row, disc):
    """(verdict, motion) for the best motion with this command, or None."""
    commands = wanted(row["command"])
    timing = (number(row["exe"]), number(row["active"]))
    hurts = bool(number(row["damage"]))
    same = [m for m, (known, _, damages, catches) in disc.items()
            if commands & known and (damages or catches or not hurts)]

    def score(motion):
        _, frames, damages, _ = disc[motion]
        return (frames == timing, damage_fits(row["damage"], damages),
                bool(frames and frames[0] == timing[0]), -motion)
    if not same:
        return None
    best = max(same, key=score)
    return ("sure" if disc[best][1] == timing else "command"), best


def by_frames(row, disc, taken):
    """The only motion left with these frames and damage, or none."""
    timing = (number(row["exe"]), number(row["active"]))
    alike = [m for m, (_, frames, damages, _) in disc.items()
             if m not in taken and frames == timing
             and damage_fits(row["damage"], damages)]
    return ("frames", alike[0]) if len(alike) == 1 else ("none", None)


def match_all(rows, disc):
    """[(row, verdict, motion or None)]"""
    first = [by_command(row, disc) for row in rows]
    taken = {found[1] for found in first if found}
    return [(row,) + (found or by_frames(row, disc, taken))
            for row, found in zip(rows, first)]


HEADER = """/* English names of the moves, by the motion they start.
 *
 * The disc has no move names.  These are the community's, from the command
 * lists of virtuafighter.com; tools/move_names_check.py tied each one to the
 * motion with the same command and wrote this file.  Where the motion's frames
 * also agree the name is sure; the others are marked. */
#include "move_list.h"

typedef struct {
    uint16_t motion;
    const char *name;
} named;

/* The command agrees, the frames do not. */
#define UNSURE(name) name

"""

LOOKUP = """
const char *vf3_move_name(unsigned fighter, uint16_t motion)
{
    if (fighter >= sizeof fighters / sizeof fighters[0]) return NULL;
    size_t low = 0, high = fighters[fighter].count;
    const named *moves = fighters[fighter].moves;
    while (low < high) {
        const size_t middle = (low + high) / 2u;
        if (moves[middle].motion == motion) return moves[middle].name;
        if (moves[middle].motion < motion) low = middle + 1u;
        else high = middle;
    }
    return NULL;
}
"""


# The same attack begun with the other foot forward has a motion of its own.
OTHER_FOOT = {"Akira": {0x62F: 0x62E}}


def write_names(path, found):
    """found: {fighter: [(row, verdict, motion)]}"""
    out, table = [HEADER], []
    for fighter, rows in sorted(found.items()):
        best = {}
        for row, verdict, motion in rows:
            if verdict not in ("sure", "command"):
                continue
            # One motion can have several entries: the plainest command wins.
            rank = (verdict != "sure", len(row["command"]), int(row["id"]))
            if motion not in best or rank < best[motion][0]:
                # "(near)" and "(far)" only differ in the damage.
                text = re.sub(r" *\((near|far)\)", "", row["name"])
                best[motion] = rank, verdict, text
        for motion, same in OTHER_FOOT.get(move_list.NAMES[fighter], {}).items():
            if same in best:
                best.setdefault(motion, best[same])
        name = move_list.NAMES[fighter].lower().replace("-", "_")
        out.append("static const named %s[] = {\n" % name)
        for motion, (_, verdict, text) in sorted(best.items()):
            text = json.dumps(" ".join(text.split()), ensure_ascii=True)
            out.append("    {0x%03X, %s},\n" %
                       (motion, text if verdict == "sure" else
                        "UNSURE(%s)" % text))
        out.append("};\n\n")
        table.append("    [%d] = {%s, sizeof %s / sizeof %s[0]},\n" %
                     (fighter, name, name, name))
    out.append("static const struct {\n    const named *moves;\n"
               "    size_t count;\n} fighters[] = {\n" + "".join(table) +
               "};\n" + LOOKUP)
    path.write_text("".join(out), encoding="utf-8", newline="\n")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--fighter")
    ap.add_argument("--missing", action="store_true",
                    help="only what did not match, on both sides")
    ap.add_argument("--names", type=Path, default=NAMES)
    ap.add_argument("--write", type=Path,
                    help="save the C table of names (all fighters)")
    args = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    lower = [n.strip("?").lower() for n in move_list.NAMES]
    if args.fighter and args.fighter.lower() not in lower:
        ap.error("unknown fighter " + args.fighter)
    image, data = move_list.Image(), move_list.MoveData()
    total, read, everything = collections.Counter(), 0, {}
    for fighter, name in enumerate(lower):
        path = args.names / (name + ".json")
        if args.fighter and args.fighter.lower() != name:
            continue
        if not path.exists():
            print("%-12s no list saved (tools/fetch_move_names.py)" % name)
            continue
        read += 1
        rows = json.loads(path.read_text(encoding="utf-8"))["moves"]
        disc = motions(image, data, fighter)
        found = match_all(rows, disc)
        everything[fighter] = found
        count = collections.Counter(verdict for _, verdict, _ in found)
        total += count
        named = {m for _, _, m in found if m is not None}
        attacks = {m for m, entry in disc.items() if entry[2]}
        print("%-12s %3d entries: %s; %d of %d attacks named" % (
            name, len(rows), ", ".join("%d %s" % (count[v], v)
                                       for v in VERDICTS),
            len(attacks & named), len(attacks)))
        if not args.fighter:
            continue
        for row, verdict, motion in found:
            if args.missing and verdict in ("sure", "command"):
                continue
            frames = disc[motion][1] if motion is not None else None
            print("  %-8s %-5s %-46s %-34s %s/%s disc %s dmg %s" % (
                verdict, "%x" % motion if motion is not None else "-",
                row["name"], row["command"], row["exe"] or "-",
                row["active"] or "-", "%d/%d" % frames if frames else "-",
                row["damage"] or "-"))
        if args.missing:
            for motion in sorted(attacks - named):
                commands, frames, damages, _ = disc[motion]
                text = min((" > ".join((w + " " + b).strip() for w, b in c)
                            for c in commands), key=len, default="(context)")
                print("  unnamed  %-5x %-46s %s dmg %s" % (
                    motion, text, "%d/%d" % frames if frames else "-",
                    "+".join(map(str, sorted(damages)))))
    if read > 1:
        print("%-12s %s" % ("total", ", ".join("%d %s" % (total[v], v)
                                               for v in VERDICTS)))
    if args.write and read:
        write_names(args.write, everything)
    return 0 if read else 1


if __name__ == "__main__":
    sys.exit(main())
