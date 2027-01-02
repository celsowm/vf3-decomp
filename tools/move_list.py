#!/usr/bin/env python3
"""List the moves every fighter can ask for, from the command scripts in
1ST_READ.BIN.

Each fighter has a root script (pointer vector at 0x0C0F3A88, indexed by the
fighter's identity) in the bytecode read by the interpreter at 0x8C0782E4.
The script tests the pad, the situation and the current motion, and ends by
asking for a motion.  This tool follows every branch of those scripts.

    python tools/move_list.py --moves --fighter Pai   # the readable move list
    python tools/move_list.py                 # counts per fighter
    python tools/move_list.py --fighter Pai   # every request with its tests
    python tools/move_list.py --check         # decode consistency only

Opcode lengths were measured by tools/move_opcodes.py.
"""
import argparse
import collections
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
IMAGE = ROOT / "extract" / "gamedata" / "1ST_READ.BIN"
BASE = 0x0C010000
TABLES = 0x0C0F3A88
NAMES = ["Akira", "Jacky", "Sarah", "Kage", "Lau", "Jeffry", "Pai", "Wolf",
         "Shun", "Dural?", "Lion", "Aoi", "Taka-Arashi"]
# Shun Di's two other roots, picked by the caller while drunk.
EXTRA_ROOTS = {8: (0x0C03340D, 0x0C0334A9)}

END = "end"          # no further bytes
SEQ = "seq"          # test or assignment, then the next instruction
PUSH = "push"        # save another branch to try if a later test fails
SCRIPT = "script"    # install a follow-up script for the coming frames
BRANCH = "branch"    # conditional jump, else the next instruction
JUMP = "jump"        # always jumps
REQUEST = "request"  # asks for a motion and stops
MAYBE = "maybe"      # asks for a motion if a condition holds, else goes on

# opcode: (kind, length, operand offsets of addresses or of the request)
OPS = {0x00: (END, 1, ()), 0x01: (END, 1, ()),
       0x02: (REQUEST, 5, (1,)), 0x03: (REQUEST, 5, (1,)),
       0x0B: (PUSH, 5, (1,)), 0x0D: (PUSH, 5, (1,)),
       0x0E: (SCRIPT, 5, (1,)), 0x10: (JUMP, 9, (5,)), 0x14: (JUMP, 5, (1,)),
       0x16: (BRANCH, 7, (3,)), 0x21: (JUMP, 13, (1, 5, 9)),
       0x33: (REQUEST, 5, (1,)), 0x38: (REQUEST, 1, ()),
       0x3A: (BRANCH, 6, (2,)), 0x3B: (BRANCH, 6, (2,)),
       0x3C: (BRANCH, 9, (5,)), 0x3D: (BRANCH, 9, (5,)),
       0x4E: (MAYBE, 9, (5,)), 0x53: (MAYBE, 9, (5,))}
_SEQ_LENGTHS = {
    1: (0x0C, 0x11, 0x12, 0x13, 0x34, 0x37, 0x44, 0x50, 0x55),
    2: (0x06, 0x07, 0x09, 0x0A, 0x22, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29,
        0x2A, 0x2B, 0x2C, 0x2E, 0x32, 0x35, 0x36, 0x39, 0x3E, 0x3F, 0x45,
        0x46, 0x48, 0x49, 0x4A, 0x4B, 0x51),
    3: (0x04, 0x08, 0x15, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E,
        0x1F, 0x20, 0x2D, 0x47, 0x4F, 0x54, 0x56),
    4: (0x05, 0x2F),
    5: (0x0F, 0x30, 0x31, 0x4C, 0x52),
    6: (0x4D,),
    7: (0x40, 0x41, 0x42, 0x43),
    9: (0x23,),
}
for _length, _ops in _SEQ_LENGTHS.items():
    for _op in _ops:
        OPS[_op] = (SEQ, _length, ())
assert sorted(OPS) == list(range(0x57))


class Image:
    def __init__(self, path=IMAGE):
        self.data = path.read_bytes()

    def has(self, a, n=1):
        return BASE <= a and a + n <= BASE + len(self.data)

    def u8(self, a):
        return self.data[a - BASE]

    def u16(self, a):
        return struct.unpack_from("<H", self.data, a - BASE)[0]

    def u32(self, a):
        return struct.unpack_from("<I", self.data, a - BASE)[0]


def roots(image, fighter):
    first = image.u32(TABLES + 4 * fighter)
    return (first,) + EXTRA_ROOTS.get(fighter, ())


class Walk:
    """Every instruction reachable from one fighter's roots."""

    def __init__(self, image, fighter):
        self.image = image
        self.fighter = fighter
        self.ops = {}                 # address -> (opcode, length, path)
        self.requests = []            # (address, motion word, path)
        self.scripts = set()
        self.bad = []
        todo = [(r, ()) for r in reversed(roots(image, fighter))]
        while todo:
            self.visit(todo, *todo.pop())

    def visit(self, todo, pc, path):
        image = self.image
        if pc in self.ops:
            return
        if not image.has(pc, 1):
            self.bad.append((pc, "outside the image", path))
            return
        opcode = image.u8(pc)
        if opcode not in OPS:
            self.bad.append((pc, "opcode %02x" % opcode, path))
            return
        kind, length, offsets = OPS[opcode]
        self.ops[pc] = (opcode, length, path)
        body = bytes(image.u8(pc + i) for i in range(1, length))
        here = path + ((opcode, body),)
        targets = [image.u32(pc + off) for off in offsets]
        later = []                    # pushed last = followed first
        if kind == REQUEST or kind == MAYBE:
            motion = targets[0] if targets else None
            self.requests.append((pc, motion, here))
            if kind == MAYBE:
                later.append((pc + length, here))
        elif kind == SEQ:
            later.append((pc + length, here))
        elif kind == PUSH:
            later.append((targets[0], path))
            later.append((pc + length, here))
        elif kind == SCRIPT:
            self.scripts.add(targets[0])
            later.append((targets[0], here))
            later.append((pc + length, here))
        elif kind == BRANCH:
            later.append((pc + length, path + ((opcode | 0x100, body),)))
            later.append((targets[0], here))
        elif kind == JUMP:
            later.extend((t, here) for t in reversed(targets))
        todo.extend(later)

    def overlaps(self):
        """Instructions that start inside another one (a wrong length)."""
        out = []
        end, owner = 0, 0
        for pc in sorted(self.ops):
            if pc < end:
                out.append((owner, pc))
            if pc + self.ops[pc][1] > end:
                end, owner = pc + self.ops[pc][1], pc
        return out

    def motions(self):
        return sorted({m & 0xFFFF for _, m, _ in self.requests
                       if m is not None})


# Readable listing.  A command is a chain of steps (one per follow-up script);
# a step is the buttons the script accepts plus the tests made on the way.
#
# The "code" a script tests is the buttons pressed (low byte: P 1, K 2, G 4,
# E 8) plus, in the high byte, how the caller got there (0x8C0779E0..0x8C077C18):
CONTEXT = {0: "", 1: "no fim de um golpe", 2: "no fim de um golpe (b)",
           3: "no fim de um golpe (c)", 4: "no fim de um golpe (d)",
           5: "estado 5", 6: "estado 6", 7: "estado 7"}
BUTTONS = ((1, "P"), (2, "K"), (4, "G"), (8, "E"))
DOWN, UP, FORWARD, BACK = 0x10, 0x20, 0x100, 0x200
ARROWS = {0: "n", DOWN: "↓", UP: "↑", FORWARD: "→", BACK: "←",
          DOWN | FORWARD: "↘", DOWN | BACK: "↙",
          UP | FORWARD: "↗", UP | BACK: "↖"}
# operand of 06/07/09: a direction
HELD_BIT = {4: DOWN, 5: UP, 22: BACK, 23: FORWARD}
# opcode 26 (set) / 27 (clear): bit 31-n of the situation word, actor +0x50,
# computed by 0x8C0B08A4 (src/native/pair_flags.c)
SITUATION = {0: "de frente p/ ele", 1: "ele de frente p/ mim",
             8: "perto, frente a frente", 9: "média distância", 10: "longe",
             12: "±30°", 18: "os dois de frente", 19: "pelo lado A",
             20: "pelo lado B"}
# Instructions whose handler cannot backtrack (stores, loads, settings), plus
# 05 and 2f, which only say when inside a move the command is read.
QUIET = {0x05, 0x0A, 0x0C, 0x0F, 0x11, 0x12, 0x13, 0x1C, 0x1D, 0x1E, 0x22,
         0x23, 0x2F, 0x32, 0x37, 0x46, 0x47, 0x4D, 0x55}

# Move data: MOTHEAD.BIN holds, for each motion, a 12-byte header and a list of
# commands whose sizes come from the table at 0x0C10F658.
MOTHEAD = ROOT / "extract" / "gamedata" / "MOTHEAD.BIN"
DATA_SIZES = [0, 3, 7, 22, 15, 8, 9, 3, 0, 12, 6, 11, 4, 3, 15, 3, 2, 7, 5,
              3, 11, 13, 2]


class MoveData:
    """Frames (command 02), damage (command 04, byte 2) and catch (command
    05, whose first u16 looks like the motion the victim is put into)."""

    def __init__(self, path=MOTHEAD):
        self.data = path.read_bytes() if path.exists() else b""
        self.count = 0                # the offset table ends at the first record
        first = len(self.data)
        while 4 * self.count < first:
            offset = struct.unpack_from("<I", self.data, 4 * self.count)[0]
            first = min(first, offset or first)
            self.count += 1

    def get(self, motion):
        frames, hits, catch = None, [], None
        data = self.data
        if not motion or motion > self.count:
            return frames, hits, catch
        at = struct.unpack_from("<I", data, 4 * (motion - 1))[0] + 12
        while at < len(data):
            op = data[at]
            if op in (0, 8) or op >= len(DATA_SIZES) or not DATA_SIZES[op]:
                break
            if op == 2 and frames is None:
                frames = struct.unpack_from("<3H", data, at + 1)
            elif op == 4:
                hits.append((data[at + 3], data[at + 2]))   # damage, class
            elif op == 5 and catch is None:
                catch = struct.unpack_from("<H", data, at + 1)[0]
            at += DATA_SIZES[op]
        return frames, hits, catch


def arrow(mask):
    return ARROWS.get(mask, "dir%x" % mask)


def bit_arrow(n):
    return arrow(HELD_BIT[n]) if n in HELD_BIT else "bit%d" % n


def buttons(value):
    low = value & 0xFF
    if not low:
        return ""
    if low & ~0x0F:
        return "cod%02x" % low
    return "+".join(name for bit, name in BUTTONS if low & bit)


class Code:
    """What is known about the tested value along one path.

    It starts as the button code.  19/1a/1b/1f/20 replace it, after which
    `pad` keeps what was learned about the buttons."""

    def __init__(self, value=None, excluded=frozenset(), replaced=False,
                 pad=None):
        self.value, self.excluded, self.replaced = value, excluded, replaced
        self.pad = value if pad is None and not replaced else pad

    def key(self):
        return (self.value, self.excluded, self.replaced, self.pad)

    def replace(self, value=None):
        return Code(value, frozenset(), True, self.pad)

    def equals(self, v):
        if (self.value is not None and self.value != v) or v in self.excluded:
            return None
        if self.value == v:
            return self
        if self.replaced:
            return Code(v, frozenset(), True, self.pad)
        return Code(v)

    def differs(self, v):
        if self.value == v:
            return None
        if self.value is not None:
            return self
        return Code(None, self.excluded | {v}, self.replaced, self.pad)


class Moves:
    """Every path from a fighter's roots to a request, with its tests."""

    MAX_STEPS = 8
    MAX_STATES = 400000

    def __init__(self, image, fighter):
        self.image = image
        self.found = []           # (motion, ((code value, tests), ...))
        self.states = 0
        self.truncated = False
        seen = set()
        todo = [(r, Code(), (), ()) for r in reversed(roots(image, fighter))]
        while todo:
            state = todo.pop()
            key = (state[0], state[1].key(), state[2], state[3])
            if key in seen:
                continue
            seen.add(key)
            self.states += 1
            if self.states > self.MAX_STATES:
                self.truncated = True
                break
            self.step(todo, *state)

    def step(self, todo, pc, code, tests, before):
        image = self.image
        op = image.u8(pc)
        kind, length, offsets = OPS[op]
        after = pc + length
        steps = before + ((code.pad, tests),)
        if kind == END:
            return
        if op == 0x16:
            v = image.u16(pc + 1)
            for target, narrowed in ((after, code.differs(v)),
                                     (image.u32(pc + 3), code.equals(v))):
                if narrowed is not None:
                    todo.append((target, narrowed, tests, before))
            return
        if op == 0x15:
            code = code.equals(image.u16(pc + 1))
            if code is not None:
                todo.append((after, code, tests, before))
            return
        if op in (0x19, 0x1A, 0x1B):              # the value is a variable now
            todo.append((after, code.replace(), tests, before))
            return
        if op == 0x1F:                            # value = operand
            todo.append((after, code.replace(image.u16(pc + 1)), tests,
                         before))
            return
        if op == 0x20:                            # value += operand
            total = None if code.value is None else \
                code.value + image.u16(pc + 1)
            todo.append((after, code.replace(total), tests, before))
            return
        if kind == REQUEST or kind == MAYBE:
            motion = image.u32(pc + offsets[0]) if offsets else None
            # 33 wants the fighter off the ground; about a high jump (0x1xx)
            # the scripts are asked while it still crouches for it.
            if op == 0x33 and code.pad is not None and code.pad >> 8 == 1:
                return
            extra = ()
            if op in (0x4E, 0x53):
                mask = image.u32(pc + 1)
                extra = (("who", "ele" if op == 0x4E else "eu", mask),)
            self.found.append((motion, steps[:-1] + ((code.pad,
                                                      tests + extra),)))
            if kind == MAYBE:
                todo.append((after, code, tests, before))
            return
        if kind == PUSH:
            # Waiting for a frame (0f) and then requesting cannot fail: the
            # alternative is never taken.
            if (image.u8(after), image.u8(after + 5)) != (0x0F, 0x02):
                todo.append((image.u32(pc + 1), code, tests, before))
            todo.append((after, code, tests, before))
            return
        if kind == SCRIPT:
            if len(steps) < self.MAX_STEPS:
                todo.append((image.u32(pc + 1), Code(), (), steps))
            todo.append((after, code, tests, before))
            return
        if kind == JUMP:
            for off in offsets:
                todo.append((image.u32(pc + off), code, tests, before))
            return
        operands = bytes(image.u8(pc + i) for i in range(1, length))
        if kind == BRANCH:
            keep = operands[:offsets[0] - 1]
            todo.append((after, code,
                         tests + (("op", op, keep.hex() + "-não"),), before))
            todo.append((image.u32(pc + offsets[0]), code,
                         tests + (("op", op, keep.hex() + "-sim"),), before))
            return
        token = None
        if op in (0x04, 0x08):
            token = ("dir", arrow(image.u16(pc + 1)))
        elif op in (0x06, 0x09):
            token = ("dir", bit_arrow(image.u8(pc + 1)))
        elif op == 0x07:
            token = ("not", bit_arrow(image.u8(pc + 1)))
        elif op in (0x26, 0x27):
            token = ("sit", image.u8(pc + 1), op == 0x26)
        elif op in (0x30, 0x31):
            f = struct.unpack("<f", image.data[pc + 1 - BASE:pc + 5 - BASE])[0]
            token = ("dist", "≥" if op == 0x30 else "≤", round(f, 3))
        elif op not in QUIET:
            token = ("op", op, operands.hex())
        todo.append((after, code, tests + ((token,) if token else ()), before))


def render_step(value, tests, raw):
    history = [t[1] for t in tests if t[0] == "dir"]
    text = []
    if history:                       # tests run newest first
        text.append(" ".join(reversed(history)))
    text.append(("?" if value is None else buttons(value)))
    notes = []
    for t in tests:
        if t[0] == "not":
            notes.append("sem " + t[1])
        elif t[0] == "sit" and t[1] != 0:
            name = SITUATION.get(t[1], "sit%d" % t[1])
            notes.append(name if t[2] else "não " + name)
        elif t[0] == "sit" and not t[2]:
            notes.append("de costas")
        elif t[0] == "dist":
            notes.append("dist%s%s" % (t[1], t[2]))
        elif t[0] == "who":
            names = [n for i, n in enumerate(NAMES) if t[2] & (0x80000000 >> i)]
            notes.append("se %s for %s" % (t[1], "/".join(names)))
    unknown = dict.fromkeys("%02x:%s" % t[1:] if t[2] else "%02x" % t[1]
                            for t in tests if t[0] == "op")
    out = " ".join(p for p in text if p)
    if notes:
        out += " (" + ", ".join(dict.fromkeys(notes)) + ")"
    if unknown:                       # a condition not decoded yet
        out += " {%s}" % " ".join(sorted(unknown)) if raw else " *"
    return out or "-"


def render(steps, raw=False):
    first = steps[0][0]
    context = CONTEXT.get(first >> 8, "ctx%d" % (first >> 8)) \
        if first is not None else ""
    chain = " > ".join(render_step(v, t, raw) for v, t in steps)
    return ("[%s] " % context if context else "") + chain


def listing(image, fighter, raw=False):
    """{motion word: [command text, ...]}, shortest commands first."""
    moves = Moves(image, fighter)
    table = {}
    for motion, steps in moves.found:
        table.setdefault(motion, set()).add(render(steps, raw))
    return moves, {m: sorted(t, key=plainness) for m, t in table.items()}


def plainness(text):
    """Sort key: the simplest way to do a move comes first."""
    return (text.startswith("["), text.count(">"), text.count("*"),
            sum(text.count(a) for a in ARROWS.values() if a != "n"),
            text.count("+"), len(text), text)


def describe(path):
    parts = []
    for opcode, body in path:
        negated = bool(opcode & 0x100)
        opcode &= 0xFF
        kind, _, offsets = OPS[opcode]
        if kind in (PUSH, JUMP):
            continue
        skip = {off - 1 + i for off in offsets for i in range(4)}
        args = bytes(b for i, b in enumerate(body) if i not in skip)
        parts.append("%s%02x%s%s" % ("!" if negated else "", opcode,
                                     ":" if args else "", args.hex()))
    return " ".join(parts)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--fighter", help="name or identity number")
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--moves", action="store_true",
                    help="readable command list for --fighter")
    ap.add_argument("--per-motion", type=int, default=3,
                    help="commands shown for each motion (0 = all)")
    ap.add_argument("--raw", action="store_true",
                    help="show undecoded conditions as opcode:operands")
    ap.add_argument("--usage", action="store_true",
                    help="how often each opcode appears")
    args = ap.parse_args()
    image = Image()
    lower = [n.lower() for n in NAMES]
    if args.fighter is None:
        chosen = range(len(NAMES))
    elif args.fighter.isdigit():
        chosen = [int(args.fighter)]
    else:
        chosen = [lower.index(args.fighter.lower())]
    if args.moves:
        sys.stdout.reconfigure(encoding="utf-8")
        data = MoveData()
        print("golpe = número da animação (/xxxx: tipo do pedido); quadros = "
              "fim do preparo/fim do ativo/total;\n* = tem condição ainda "
              "não decifrada (--raw mostra); dano antes de bônus")
        for fighter in chosen:
            moves, table = listing(image, fighter, args.raw)
            print("## %s (%d requests%s)" %
                  (NAMES[fighter], len(table),
                   ", TRUNCATED" if moves.truncated else ""))
            for word, texts in sorted(
                    table.items(), key=lambda kv: (-1, 0) if kv[0] is None
                    else (kv[0] & 0xFFFF, kv[0] >> 16)):
                if word is None:
                    name, frames, hits, catch = "computed", None, [], None
                else:
                    name = "%x" % (word & 0xFFFF)
                    if word >> 16:
                        name += "/%04x" % (word >> 16)
                    frames, hits, catch = data.get(word & 0xFFFF)
                timing = "%d/%d/%d" % frames if frames else "-"
                damage = "+".join(str(h[0]) for h in hits) or (
                    "-" if catch is None else "agarrão")
                shown = texts[:args.per_motion] if args.per_motion else texts
                for i, text in enumerate(shown):
                    head = (name, timing, damage) if not i else ("", "", "")
                    print("%-9s %-12s %-7s %s" % (head + (text,)))
                if len(texts) > len(shown):
                    print("%31s(+%d)" % ("", len(texts) - len(shown)))
        return 0
    usage = collections.Counter()
    for fighter in chosen:
        walk = Walk(image, fighter)
        usage.update(op for op, _, _ in walk.ops.values())
        lo, hi = min(walk.ops), max(a + n for a, (_, n, _) in walk.ops.items())
        covered = sum(n for _, n, _ in walk.ops.values())
        print("%-12s root %08x  %5d instructions %08x..%08x (%3.0f%%)  "
              "%4d requests  %4d motions  %3d follow-ups  %d bad  %d overlaps"
              % (NAMES[fighter], roots(image, fighter)[0], len(walk.ops), lo,
                 hi, 100.0 * covered / (hi - lo), len(walk.requests),
                 len(walk.motions()), len(walk.scripts), len(walk.bad),
                 len(walk.overlaps())))
        if args.check:
            for pc, why, path in walk.bad[:5]:
                print("    bad %08x %s after %s" % (pc, why,
                                                   describe(path[-6:])))
            for a, b in walk.overlaps()[:5]:
                print("    overlap %08x (op %02x) with %08x" %
                      (a, walk.ops[a][0], b))
        elif args.fighter is not None:
            for pc, motion, path in sorted(walk.requests):
                word = "computed" if motion is None else "%08x" % motion
                print("  %08x  %s  %s" % (pc, word, describe(path)))
    if args.usage:
        print(" ".join("%02x:%d" % kv for kv in sorted(usage.items())))


if __name__ == "__main__":
    sys.exit(main())
