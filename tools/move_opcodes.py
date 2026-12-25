#!/usr/bin/env python3
"""Measure the command bytecode read by the interpreter at 0x8C0782E4.

Each opcode handler is executed on its own, many times, with random fighter,
frame and global state, by a small integer SH-4 emulator running the game
image's own code.  For every run we note how it ends: the next opcode address
(so the opcode's length, or an absolute jump taken from an operand), a saved
backtrack point, a move request, a failed test, or the end of the table.

    python tools/move_opcodes.py [--trials N] [--op 0x26]
"""
import argparse
import collections
import random
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
IMAGE = ROOT / "extract" / "exe" / "1ST_READ.unsc.bin"
BASE = 0x0C010000

FETCH = 0x0C078376
BACKTRACK = 0x0C07A6C4          # a test failed: resume the last saved point
END_NONE = 0x0C07A74E           # no command
END_NONE2 = 0x0C07A756
END_DONE = 0x0C07A75A           # a move was requested
END_DONE2 = 0x0C07A762
TABLE = 0x8C0783B0

FRAME = 0x0CF10000              # r15 inside the interpreter
CONTEXT = 0x0CF20000            # r12
ACTOR = 0x0C1FEFE4              # r14
OTHER = 0x0C20138C              # r13 (the opponent's record)
CODE = 0x0D000000               # synthetic bytecode
CHOICE = FRAME + 0x84C          # initial backtrack stack pointer
M32 = 0xFFFFFFFF


class Unsupported(Exception):
    pass


class Machine:
    def __init__(self, image, rng, style):
        self.image = image
        self.rng = rng
        self.style = style
        self.mem = {}
        self.r = [0] * 16
        self.t = 0
        self.pr = 0
        self.mach = 0
        self.macl = 0
        self.fr = [0] * 16
        self.fpul = 0
        self.writes = []

    def fill(self):
        s = self.style
        if s == 0:
            return 0
        if s == 1:
            return 0xFF
        if s == 2:
            return self.rng.randrange(256)
        return self.rng.choice((0, 0, 0, 1, 2, 3, 4, 8, 16, 0x20, 0x40, 0x80, 0xFF))

    def rd8(self, a):
        a &= 0x1FFFFFFF
        v = self.mem.get(a)
        if v is None:
            if BASE <= a < BASE + len(self.image):
                return self.image[a - BASE]
            v = self.mem[a] = self.fill()
        return v

    def rd(self, a, n):
        return sum(self.rd8(a + i) << (8 * i) for i in range(n))

    def wr(self, a, v, n, log=True):
        for i in range(n):
            self.mem[(a + i) & 0x1FFFFFFF] = (v >> (8 * i)) & 0xFF
        if log:
            self.writes.append((a & 0x1FFFFFFF, v & ((1 << (8 * n)) - 1), n))

    def run(self, pc, stops, budget=6000):
        """Execute from pc until a stop address is about to run."""
        first = True
        while budget:
            budget -= 1
            pc &= 0x1FFFFFFF
            if pc in stops and not first:
                return pc
            first = False
            pc = self.step(pc)
        raise Unsupported("budget")

    def step(self, pc, in_slot=False):
        op = self.rd(pc, 2)
        r = self.r
        n = (op >> 8) & 15
        m = (op >> 4) & 15
        hi = op >> 12
        lo = op & 15
        nxt = pc + 2

        def s8(x):
            return x - 0x100 if x & 0x80 else x

        def s16(x):
            return x - 0x10000 if x & 0x8000 else x

        def s32(x):
            return x - 0x100000000 if x & 0x80000000 else x

        def delayed(target):
            self.step(pc + 2, True)
            return target

        if hi == 0x0:
            if lo in (4, 5, 6):
                self.wr(r[0] + r[n], r[m], 1 << (lo - 4))
            elif lo in (12, 13, 14):
                size = 1 << (lo - 12)
                v = self.rd(r[0] + r[m], size)
                if size == 1:
                    v = s8(v)
                elif size == 2:
                    v = s16(v)
                r[n] = v & M32
            elif lo == 7:
                self.macl = (r[n] * r[m]) & M32
            elif op == 0x0009:
                pass
            elif op == 0x0008:
                self.t = 0
            elif op == 0x0018:
                self.t = 1
            elif op == 0x000B:
                return delayed(self.pr)
            elif op & 0xF0FF == 0x0029:
                r[n] = self.t
            elif op & 0xF0FF == 0x001A:
                r[n] = self.macl
            elif op & 0xF0FF == 0x000A:
                r[n] = self.mach
            elif op & 0xF0FF == 0x002A:
                r[n] = self.pr
            elif op & 0xF0FF == 0x005A:
                r[n] = self.fpul
            elif op & 0xF0FF == 0x006A:
                r[n] = 0x40001
            elif op & 0xF0FF == 0x0023:
                return delayed((pc + 4 + r[n]) & M32)
            elif op & 0xF0FF == 0x0003:
                self.pr = pc + 4
                return delayed((pc + 4 + r[n]) & M32)
            else:
                raise Unsupported("%04x at %08x" % (op, pc))
        elif hi == 0x1:
            self.wr(r[n] + lo * 4, r[m], 4)
        elif hi == 0x2:
            if lo in (0, 1, 2):
                self.wr(r[n], r[m], 1 << lo)
            elif lo in (4, 5, 6):
                size = 1 << (lo - 4)
                v = r[m]
                r[n] = (r[n] - size) & M32
                self.wr(r[n], v, size)
            elif lo == 8:
                self.t = int((r[n] & r[m]) == 0)
            elif lo == 9:
                r[n] &= r[m]
            elif lo == 10:
                r[n] ^= r[m]
            elif lo == 11:
                r[n] |= r[m]
            elif lo == 13:
                r[n] = ((r[m] << 16) | (r[n] >> 16)) & M32
            elif lo == 14:
                self.macl = (r[n] & 0xFFFF) * (r[m] & 0xFFFF)
            elif lo == 15:
                self.macl = (s16(r[n] & 0xFFFF) * s16(r[m] & 0xFFFF)) & M32
            else:
                raise Unsupported("%04x at %08x" % (op, pc))
        elif hi == 0x3:
            if lo == 0:
                self.t = int(r[n] == r[m])
            elif lo == 2:
                self.t = int(r[n] >= r[m])
            elif lo == 3:
                self.t = int(s32(r[n]) >= s32(r[m]))
            elif lo == 6:
                self.t = int(r[n] > r[m])
            elif lo == 7:
                self.t = int(s32(r[n]) > s32(r[m]))
            elif lo == 8:
                r[n] = (r[n] - r[m]) & M32
            elif lo == 12:
                r[n] = (r[n] + r[m]) & M32
            else:
                raise Unsupported("%04x at %08x" % (op, pc))
        elif hi == 0x4:
            sub = op & 0xFF
            if lo == 12:
                k = s32(r[m])
                if k >= 0:
                    r[n] = (r[n] << (k & 31)) & M32
                else:
                    r[n] = (s32(r[n]) >> min(31, (-k) & 31 or 32)) & M32
            elif lo == 13:
                k = s32(r[m])
                if k >= 0:
                    r[n] = (r[n] << (k & 31)) & M32
                else:
                    sh = (-k) & 31
                    r[n] = 0 if sh == 0 else r[n] >> sh
            elif sub in (0x00, 0x20):
                self.t = r[n] >> 31
                r[n] = (r[n] << 1) & M32
            elif sub == 0x01:
                self.t = r[n] & 1
                r[n] >>= 1
            elif sub == 0x21:
                self.t = r[n] & 1
                r[n] = (s32(r[n]) >> 1) & M32
            elif sub == 0x04:
                self.t = r[n] >> 31
                r[n] = ((r[n] << 1) | self.t) & M32
            elif sub == 0x05:
                self.t = r[n] & 1
                r[n] = (r[n] >> 1) | (self.t << 31)
            elif sub in (0x08, 0x18, 0x28):
                r[n] = (r[n] << {0x08: 2, 0x18: 8, 0x28: 16}[sub]) & M32
            elif sub in (0x09, 0x19, 0x29):
                r[n] >>= {0x09: 2, 0x19: 8, 0x29: 16}[sub]
            elif sub == 0x0B:
                target = r[n]
                self.pr = pc + 4
                return delayed(target)
            elif sub == 0x2B:
                return delayed(r[n])
            elif sub == 0x10:
                r[n] = (r[n] - 1) & M32
                self.t = int(r[n] == 0)
            elif sub == 0x11:
                self.t = int(s32(r[n]) >= 0)
            elif sub == 0x15:
                self.t = int(s32(r[n]) > 0)
            elif sub == 0x5A:
                self.fpul = r[n]
            elif sub == 0x6A:
                pass
            elif sub == 0x22:
                r[n] = (r[n] - 4) & M32
                self.wr(r[n], self.pr, 4)
            elif sub == 0x26:
                self.pr = self.rd(r[n], 4)
                r[n] = (r[n] + 4) & M32
            else:
                raise Unsupported("%04x at %08x" % (op, pc))
        elif hi == 0x5:
            r[n] = self.rd(r[m] + lo * 4, 4)
        elif hi == 0x6:
            if lo in (0, 1, 2, 4, 5, 6):
                size = 1 << (lo & 3)
                v = self.rd(r[m], size)
                if size == 1:
                    v = s8(v)
                elif size == 2:
                    v = s16(v)
                if lo >= 4:
                    r[m] = (r[m] + size) & M32
                r[n] = v & M32
            elif lo == 3:
                r[n] = r[m]
            elif lo == 7:
                r[n] = ~r[m] & M32
            elif lo == 8:
                v = r[m]
                r[n] = (v & 0xFFFF0000) | ((v & 0xFF) << 8) | ((v >> 8) & 0xFF)
            elif lo == 9:
                r[n] = ((r[m] << 16) | (r[m] >> 16)) & M32
            elif lo == 11:
                r[n] = -r[m] & M32
            elif lo == 12:
                r[n] = r[m] & 0xFF
            elif lo == 13:
                r[n] = r[m] & 0xFFFF
            elif lo == 14:
                r[n] = s8(r[m] & 0xFF) & M32
            elif lo == 15:
                r[n] = s16(r[m] & 0xFFFF) & M32
            else:
                raise Unsupported("%04x at %08x" % (op, pc))
        elif hi == 0x7:
            r[n] = (r[n] + s8(op & 0xFF)) & M32
        elif hi == 0x8:
            sub = n
            if sub == 0x0:
                self.wr(r[m] + lo, r[0], 1)
            elif sub == 0x1:
                self.wr(r[m] + lo * 2, r[0], 2)
            elif sub == 0x4:
                r[0] = s8(self.rd(r[m] + lo, 1)) & M32
            elif sub == 0x5:
                r[0] = s16(self.rd(r[m] + lo * 2, 2)) & M32
            elif sub == 0x8:
                self.t = int(r[0] == (s8(op & 0xFF) & M32))
            elif sub in (0x9, 0xB, 0xD, 0xF):
                take = self.t == (1 if sub in (0x9, 0xD) else 0)
                target = (pc + 4 + 2 * s8(op & 0xFF)) & M32
                if sub in (0x9, 0xB):
                    return target if take else nxt
                self.step(pc + 2, True)
                return target if take else pc + 4
            else:
                raise Unsupported("%04x at %08x" % (op, pc))
        elif hi == 0x9:
            r[n] = s16(self.rd(pc + 4 + (op & 0xFF) * 2, 2)) & M32
        elif hi in (0xA, 0xB):
            d = op & 0xFFF
            if d & 0x800:
                d -= 0x1000
            if hi == 0xB:
                self.pr = pc + 4
            return delayed((pc + 4 + 2 * d) & M32)
        elif hi == 0xC:
            sub = n
            imm = op & 0xFF
            if sub == 0x7:
                r[0] = ((pc & ~3) + 4 + imm * 4) & M32
            elif sub == 0x8:
                self.t = int((r[0] & imm) == 0)
            elif sub == 0x9:
                r[0] &= imm
            elif sub == 0xA:
                r[0] ^= imm
            elif sub == 0xB:
                r[0] |= imm
            else:
                raise Unsupported("%04x at %08x" % (op, pc))
        elif hi == 0xD:
            r[n] = self.rd((pc & ~3) + 4 + (op & 0xFF) * 4, 4)
        elif hi == 0xE:
            r[n] = s8(op & 0xFF) & M32
        else:
            self.fpu(op, n, m, pc)
        return nxt

    def fpu(self, op, n, m, pc):
        """Single-precision subset (the game runs with FPSCR.PR = SZ = 0)."""
        r = self.r
        fr = self.fr
        lo = op & 15

        def f(x):
            return struct.unpack("<f", struct.pack("<I", x))[0]

        def bits(v):
            try:
                return struct.unpack("<I", struct.pack("<f", v))[0]
            except OverflowError:
                return 0x7F800000 if v > 0 else 0xFF800000

        if lo == 0x6:
            fr[n] = self.rd(r[0] + r[m], 4)
        elif lo == 0x7:
            self.wr(r[0] + r[n], fr[m], 4)
        elif lo == 0x8:
            fr[n] = self.rd(r[m], 4)
        elif lo == 0x9:
            fr[n] = self.rd(r[m], 4)
            r[m] = (r[m] + 4) & M32
        elif lo == 0xA:
            self.wr(r[n], fr[m], 4)
        elif lo == 0xB:
            r[n] = (r[n] - 4) & M32
            self.wr(r[n], fr[m], 4)
        elif lo == 0xC:
            fr[n] = fr[m]
        elif lo == 0x4:
            self.t = int(f(fr[n]) == f(fr[m]))
        elif lo == 0x5:
            self.t = int(f(fr[n]) > f(fr[m]))
        elif lo == 0xE:
            fr[n] = bits(f(fr[n]) + f(fr[0]) * f(fr[m]))
        elif lo in (0x0, 0x1, 0x2, 0x3):
            a, b = f(fr[n]), f(fr[m])
            if lo == 0:
                v = a + b
            elif lo == 1:
                v = a - b
            elif lo == 2:
                v = a * b
            else:
                v = a / b if b else float("inf")
            fr[n] = bits(v)
        elif lo == 0xD and m == 0x0:
            fr[n] = self.fpul
        elif lo == 0xD and m == 0x1:
            self.fpul = fr[n]
        elif lo == 0xD and m == 0x2:
            v = self.fpul
            fr[n] = bits(float(v - 0x100000000 if v & 0x80000000 else v))
        elif lo == 0xD and m == 0x3:
            v = f(fr[n])
            v = 0 if v != v else max(-2147483648, min(2147483647, int(v) if abs(v) < 1e18 else 2147483647))
            self.fpul = v & M32
        elif lo == 0xD and m == 0x4:
            fr[n] ^= 0x80000000
        elif lo == 0xD and m == 0x5:
            fr[n] &= 0x7FFFFFFF
        elif lo == 0xD and m == 0x6:
            v = f(fr[n])
            fr[n] = bits(v ** 0.5 if v >= 0 else float("nan"))
        elif lo == 0xD and m == 0x7:
            v = f(fr[n])
            fr[n] = bits(v ** -0.5 if v > 0 else float("inf"))
        elif lo == 0xD and m == 0x8:
            fr[n] = 0
        elif lo == 0xD and m == 0x9:
            fr[n] = 0x3F800000
        else:
            raise Unsupported("fpu %04x at %08x" % (op, pc))


def trial(image, opcode, seed):
    rng = random.Random(seed)
    m = Machine(image, rng, seed % 4)
    operands = bytes(rng.randrange(1, 9) if seed % 8 >= 4 else rng.randrange(256)
                     for _ in range(40))
    code = bytes([opcode]) + operands
    for i, b in enumerate(code):
        m.mem[CODE + i] = b
    m.r[15] = FRAME
    m.r[14] = ACTOR
    m.r[13] = OTHER
    m.r[12] = CONTEXT
    m.wr(FRAME + 0x890, CODE, 4, False)
    m.wr(FRAME + 104, CHOICE, 4, False)
    m.wr(CONTEXT + 20, CHOICE, 4, False)
    stops = {FETCH, BACKTRACK, END_NONE, END_NONE2, END_DONE, END_DONE2}
    end = m.run(FETCH, stops)
    result = {"end": end}
    pushed = None
    top = m.rd(FRAME + 104, 4)
    if top == CHOICE - 32:
        pushed = m.rd(top + 24, 4)
    words = {m_off: struct.unpack_from("<I", code, m_off)[0] for m_off in range(1, 24)}
    if pushed is not None:
        hit = [off for off, v in words.items() if v == pushed]
        result["push"] = hit[0] if hit else "?"
    if end == FETCH:
        new = m.rd(FRAME + 0x890, 4)
        hit = [off for off, v in words.items() if v == new]
        if hit:
            result["jump"] = hit[0]
        elif 0 < new - CODE < 40:
            result["len"] = new - CODE
        else:
            result["odd"] = (new - CODE) if abs(new - CODE) < 0x10000 else "%08x" % new
    for addr, value, size in m.writes:
        if addr == (ACTOR + 0x30) & 0x1FFFFFFF and size == 4:
            hit = [off for off, v in words.items() if v & 0x0FFFFFFF == value & 0x0FFFFFFF]
            result["request"] = hit[0] if hit else "computed"
    return result


END_NAMES = {FETCH: "next", BACKTRACK: "fail", END_NONE: "stop", END_NONE2: "stop",
             END_DONE: "done", END_DONE2: "done"}


def measure(image, opcode, trials):
    seen = collections.Counter()
    errors = collections.Counter()
    for seed in range(trials):
        try:
            res = trial(image, opcode, seed * 7919 + opcode)
        except Unsupported as exc:
            errors[str(exc)] += 1
            continue
        key = [END_NAMES[res["end"]]]
        for name in ("len", "jump", "push", "request", "odd"):
            if name in res:
                key.append("%s=%s" % (name, res[name]))
        seen[" ".join(key)] += 1
    return seen, errors


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--trials", type=int, default=400)
    ap.add_argument("--op", type=lambda s: int(s, 0))
    args = ap.parse_args()
    image = IMAGE.read_bytes()
    for opcode in ([args.op] if args.op is not None else range(87)):
        seen, errors = measure(image, opcode, args.trials)
        text = "; ".join("%s (%d)" % kv for kv in seen.most_common(6))
        if errors:
            text += " | errors " + "; ".join("%s (%d)" % kv for kv in errors.most_common(2))
        print("%02x  %s" % (opcode, text))


if __name__ == "__main__":
    sys.exit(main())
