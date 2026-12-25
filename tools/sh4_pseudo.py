#!/usr/bin/env python3
"""Readable pseudo code for one SH-4 function of 1ST_READ.

Follows the control flow from the entry (so literal pools are not decoded as
instructions), folds constants and register copies, and prints one statement
per memory write, call and branch.  It is a reading aid for writing a port by
hand: the port still has to be proved against the translated code.

    python tools/sh4_pseudo.py 0x8c076bfa [--stop 0x8c077e4e]
        [--name r5=self --name r6=other] [--slot 0x50=value ...]

--name names an argument register on entry; copies keep the name, so an access
through the copy prints as `self[0x1b83]`.
--slot names a frame offset from the stack pointer after the prologue.
"""
import argparse
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sh4  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IMAGE = os.path.join(REPO, "extract", "exe", "1ST_READ.unsc.bin")
BASE = 0x8C010000
REGS = [f"r{i}" for i in range(16)]
SIZE = {"mov.b": "b", "mov.w": "w", "mov.l": "l"}
CONDITIONAL = {"bt", "bf", "bt/s", "bf/s"}
DELAYED = {"bra", "bsr", "jsr", "jmp", "rts", "bt/s", "bf/s", "braf", "bsrf"}
ENDS = CONDITIONAL | {"bra", "jmp", "rts", "braf"}


class Image:
    def __init__(self, path):
        with open(path, "rb") as f:
            self.data = f.read()

    def u16(self, address):
        return struct.unpack_from("<H", self.data, address - BASE)[0]

    def u32(self, address):
        return struct.unpack_from("<I", self.data, address - BASE)[0]

    def op(self, pc):
        name, text = sh4.decode(self.u16(pc), pc)
        return name, [a for a in split_operands(text)]


def split_operands(text):
    out, depth, cur = [], 0, ""
    for ch in text:
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
        if ch == "," and depth == 0:
            out.append(cur)
            cur = ""
        else:
            cur += ch
    if cur:
        out.append(cur)
    return out


class V:
    """A register value: a constant, a base plus offset, or plain text."""

    def __init__(self, const=None, base=None, off=0, text=None, reads=False):
        self.const, self.base, self.off = const, base, off
        self.text, self.reads = text, reads  # reads: depends on memory

    def __eq__(self, other):
        return (isinstance(other, V) and self.const == other.const
                and self.base == other.base and self.off == other.off
                and self.text == other.text)

    def stable(self):
        return self.const is not None or self.base is not None

    def show(self):
        if self.const is not None:
            c = self.const & 0xFFFFFFFF
            if c < 4096:
                return str(c)
            if c >= 0xFFFFF000:
                return str(c - 0x100000000)
            return f"0x{c:08x}" if c > 0xFFFF else f"0x{c:x}"
        if self.base is not None:
            return self.base if not self.off else f"{self.base}+0x{self.off:x}"
        return self.text


def paren(value):
    s = value.show()
    return f"({s})" if " " in s else s


def signed(v, bits):
    v &= (1 << bits) - 1
    return v - (1 << bits) if v >> (bits - 1) else v


class Function:
    def __init__(self, image, entry, stop, names, slots):
        self.image, self.entry, self.stop = image, entry, stop
        self.names, self.slots = names, slots
        self.base = 0     # stack pointer after the frame is allocated
        self.blocks = {}  # start -> list of (pc, name, operands)
        self.succ = {}

    # ---- control flow -------------------------------------------------
    def discover(self):
        starts, work = {self.entry}, [self.entry]
        seen = set()
        while work:
            pc = work.pop()
            while pc not in seen:
                if not (self.entry <= pc < self.stop):
                    break
                seen.add(pc)
                name, ops = self.image.op(pc)
                targets = []
                if name in CONDITIONAL:
                    targets = [int(ops[0], 16), pc + (4 if name in DELAYED else 2)]
                elif name == "bra":
                    targets = [int(ops[0], 16)]
                if name in DELAYED:
                    seen.add(pc + 2)
                for t in targets:
                    if self.entry <= t < self.stop:
                        starts.add(t)
                        work.append(t)
                if name in ENDS:
                    break
                pc += 4 if name in ("bsr", "jsr", "bsrf") else 2
        for start in sorted(starts):
            body, pc, succ = [], start, []
            while self.entry <= pc < self.stop:
                name, ops = self.image.op(pc)
                body.append((pc, name, ops))
                delay = None
                if name in DELAYED:
                    dn, do = self.image.op(pc + 2)
                    delay = (pc + 2, dn, do)
                    body.append(delay)
                if name in ENDS:
                    if name in CONDITIONAL:
                        succ = [int(ops[0], 16), pc + (4 if delay else 2)]
                    elif name == "bra":
                        succ = [int(ops[0], 16)]
                    break
                pc += 4 if delay else 2
                if pc in starts:
                    succ = [pc]
                    break
            self.blocks[start] = body
            self.succ[start] = [s for s in succ if self.entry <= s < self.stop]

    # ---- evaluation ---------------------------------------------------
    def evaluate(self, start, entry_regs, emit):
        r = {name: entry_regs.get(name, V(text=name)) for name in REGS}
        t = entry_regs.get("#t", V(text="T"))
        sp = entry_regs.get("#sp", 0)
        frame = dict(entry_regs.get("#frame", {}))
        pushed = []
        out = []
        changed = set()

        def put(reg, value):
            r[reg] = value
            changed.add(reg)

        def materialise():
            # A store or call may change memory that pending values read.
            for reg in REGS:
                if r[reg].reads:
                    out.append(f"{reg} = {r[reg].show()}")
                    r[reg] = V(text=reg)

        def reg_value(reg):
            if reg == "r15":
                return V(base="sp", off=sp)
            return r[reg]

        def address(expr):
            """Operand '@(..)' -> (text, V-of-address)."""
            body = expr[1:]
            if body.startswith("("):
                a, b = body[1:-1].split(",")
                if b == "pc":
                    return None
                if a.startswith("r"):
                    return add(reg_value(a), reg_value(b))
                return add(reg_value(b), V(const=int(a)))
            if body.startswith("-"):
                return reg_value(body[1:])
            if body.endswith("+"):
                return reg_value(body[:-1])
            return reg_value(body)

        def add(a, b):
            if a.const is not None and b.const is not None:
                return V(const=(a.const + b.const) & 0xFFFFFFFF)
            if a.base is not None and b.const is not None:
                return V(base=a.base, off=a.off + signed(b.const, 32))
            if b.base is not None and a.const is not None:
                return V(base=b.base, off=b.off + signed(a.const, 32))
            return V(text=f"{paren(a)} + {paren(b)}", reads=a.reads or b.reads)

        def place(a, size):
            if a.base == "sp":
                off = a.off - self.base
                name = self.slots.get(off)
                if name:
                    return name
                return f"sp[0x{off:x}]" if off >= 0 else f"sp[-0x{-off:x}]"
            prefix = "" if size == "l" else f"{'u8' if size == 'b' else 'u16'} "
            if a.base is not None:
                return f"{prefix}{a.base}[0x{a.off:x}]"
            if a.const is not None:
                return f"{prefix}mem[0x{a.const:08x}]"
            return f"{prefix}*({a.show()})"

        def binary(op, a, b, fold):
            if a.const is not None and b.const is not None:
                return V(const=fold(a.const, b.const) & 0xFFFFFFFF)
            return V(text=f"{paren(a)} {op} {paren(b)}", reads=a.reads or b.reads)

        def unary(fmt, a, fold):
            if a.const is not None and fold:
                return V(const=fold(a.const) & 0xFFFFFFFF)
            return V(text=fmt.format(paren(a)), reads=a.reads)

        def step(pc, name, ops):
            nonlocal t, sp
            src = ops[0] if ops else ""
            dst = ops[1] if len(ops) > 1 else ""
            if name in ("nop",):
                return
            if name in SIZE:
                size = SIZE[name]
                if src.startswith("@(") and src.endswith(",pc)"):
                    disp = int(src[2:-4])
                    if size == "w":
                        value = signed(self.image.u16(pc + 4 + disp), 16)
                    else:
                        value = self.image.u32(((pc + 4) & ~3) + disp)
                    put(dst, V(const=value & 0xFFFFFFFF))
                    return
                if src.startswith("@"):  # load
                    a = address(src)
                    if a.base == "sp" and size == "l" and a.off in frame:
                        put(dst, frame[a.off])
                    else:
                        wide = "" if size == "l" else ("s8 " if size == "b" else "s16 ")
                        text = place(a, size)
                        put(dst, V(text=text if size == "l" else wide + text.split(" ", 1)[-1],
                                   reads=True))
                    if src.endswith("+") and src[1:-1] == "r15":
                        sp += 4
                    elif src.endswith("+"):
                        put(src[1:-1], add(reg_value(src[1:-1]),
                                           V(const={"b": 1, "w": 2, "l": 4}[size])))
                    return
                value = reg_value(src)  # store
                if dst == "@-r15":
                    sp -= 4
                    if size == "l":
                        pushed.append(V(text=value.show(), const=value.const,
                                        base=value.base, off=value.off))
                    return
                a = address(dst)
                if dst.startswith("@-"):
                    base = dst[2:]
                    put(base, add(reg_value(base),
                                  V(const=-{"b": 1, "w": 2, "l": 4}[size] & 0xFFFFFFFF)))
                    a = reg_value(base)
                text = value.show()
                if a.base == "sp":
                    if size == "l" and value.stable():
                        frame[a.off] = value
                    else:
                        frame.pop(a.off, None)
                materialise()
                out.append(f"{place(a, size)} = {text}")
                return
            if name == "mova":
                disp = int(src[2:-4])
                put("r0", V(const=((pc + 4) & ~3) + disp))
                return
            if name == "mov":
                if src.startswith("#"):
                    put(dst, V(const=int(src[1:]) & 0xFFFFFFFF))
                elif dst == "r15":
                    sp = reg_value(src).off
                else:
                    put(dst, reg_value(src))
                return
            if name == "add":
                if dst == "r15":
                    if src.startswith("#"):
                        delta = int(src[1:])
                    else:
                        delta = signed(reg_value(src).const or 0, 32)
                    if delta > 0:
                        del pushed[max(0, len(pushed) - delta // 4):]
                    sp += delta
                    if not self.base and delta < 0 and start == self.entry:
                        self.base = sp
                    return
                b = V(const=int(src[1:]) & 0xFFFFFFFF) if src.startswith("#") else reg_value(src)
                put(dst, add(reg_value(dst), b))
                return
            if name in ("sub", "and", "or", "xor"):
                b = V(const=int(src[1:]) & 0xFFFFFFFF) if src.startswith("#") else reg_value(src)
                op = {"sub": "-", "and": "&", "or": "|", "xor": "^"}[name]
                fold = {"sub": lambda x, y: x - y, "and": lambda x, y: x & y,
                        "or": lambda x, y: x | y, "xor": lambda x, y: x ^ y}[name]
                if name == "xor" and src == dst:
                    put(dst, V(const=0))
                    return
                put(dst, binary(op, reg_value(dst), b, fold))
                return
            unaries = {
                "extu.b": ("(u8){}", lambda x: x & 0xFF),
                "extu.w": ("(u16){}", lambda x: x & 0xFFFF),
                "exts.b": ("(s8){}", lambda x: signed(x, 8)),
                "exts.w": ("(s16){}", lambda x: signed(x, 16)),
                "neg": ("-{}", lambda x: -x),
                "not": ("~{}", lambda x: ~x),
            }
            if name in unaries:
                fmt, fold = unaries[name]
                put(dst, unary(fmt, reg_value(src), fold))
                return
            shifts = {"shll": ("<<", 1), "shll2": ("<<", 2), "shll8": ("<<", 8),
                      "shll16": ("<<", 16), "shlr": (">>", 1), "shlr2": (">>", 2),
                      "shlr8": (">>", 8), "shlr16": (">>", 16), "shar": (">>s", 1)}
            if name in shifts:
                op, n = shifts[name]
                a = reg_value(src)
                if name == "shll":
                    t = V(text=f"{paren(a)} >> 31", reads=a.reads)
                if name in ("shlr", "shar"):
                    t = V(text=f"{paren(a)} & 1", reads=a.reads)
                fold = (lambda x, y: x << y) if op == "<<" else (lambda x, y: x >> y)
                put(src, binary(op, a, V(const=n), fold) if op != ">>s"
                    else V(text=f"(s){paren(a)} >> 1", reads=a.reads))
                return
            if name in ("shld", "shad"):
                a, b = reg_value(dst), reg_value(src)
                put(dst, V(text=f"{name}({a.show()}, {b.show()})", reads=a.reads or b.reads))
                return
            if name == "dec":
                a = reg_value(src)
                put(src, add(a, V(const=0xFFFFFFFF)))
                t = V(text=f"{r[src].show()} == 0", reads=a.reads)
                return
            if name == "tst":
                if src.startswith("#"):
                    t = V(text=f"({reg_value('r0').show()} & {int(src[1:])}) == 0",
                          reads=r["r0"].reads)
                else:
                    a, b = reg_value(dst), reg_value(src)
                    text = f"{paren(a)} == 0" if src == dst else f"({paren(a)} & {paren(b)}) == 0"
                    t = V(text=text, reads=a.reads or b.reads)
                return
            if name.startswith("cmp/"):
                kind = name[4:]
                if kind in ("pl", "pz"):
                    a = reg_value(src)
                    t = V(text=f"(s){paren(a)} {'>' if kind == 'pl' else '>='} 0", reads=a.reads)
                    return
                b = V(const=int(src[1:]) & 0xFFFFFFFF) if src.startswith("#") else reg_value(src)
                a = reg_value(dst)
                op = {"eq": "==", "hi": ">", "hs": ">=", "gt": ">s", "ge": ">=s"}[kind]
                t = V(text=f"{paren(a)} {op} {paren(b)}", reads=a.reads or b.reads)
                return
            if name in ("clrt", "sett"):
                t = V(text="0" if name == "clrt" else "1")
                return
            if name == "movt":
                put(src, V(text=f"({t.show()})", reads=t.reads))
                return
            if name in ("mul.l", "muls.w", "mulu.w"):
                a, b = reg_value(dst), reg_value(src)
                r["macl"] = V(text=f"{paren(a)} * {paren(b)}", reads=a.reads or b.reads)
                return
            if name in ("sts", "lds") and src == "macl":  # sh4.py names it lds
                put(dst, r.get("macl", V(text="macl")))
                return
            if name in ("sts.l", "lds.l"):
                if dst == "@-r15":
                    sp -= 4
                else:
                    sp += 4
                return
            out.append(f"?? {name} {','.join(ops)}")

        body = self.blocks[start]
        index = 0
        while index < len(body):
            pc, name, ops = body[index]
            if name in DELAYED:
                delay = body[index + 1]
                index += 2
                if name in ("bt/s", "bf/s"):
                    cond = t
                    step(*delay)
                    emit_branch(out, name, cond, int(ops[0], 16), r, materialise)
                elif name == "bra":
                    step(*delay)
                    materialise()
                    out.append(f"goto L{int(ops[0], 16) & 0xffffff:06x}")
                elif name in ("bsr", "jsr"):
                    target = ops[0]
                    if target.startswith("@"):
                        v = r[target[1:]]
                        target = f"0x{v.const:08x}" if v.const is not None else v.show()
                    else:
                        target = f"0x{int(target, 16):08x}"
                    step(*delay)
                    args = ", ".join(f"{k}={reg_value(k).show()}" for k in ("r4", "r5", "r6", "r7"))
                    stack = ", ".join(v.show() for v in reversed(pushed))
                    materialise()
                    out.append(f"call {target}({args}){' stack=[' + stack + ']' if stack else ''}")
                    for k in REGS[:8]:
                        r[k] = V(text="ret" if k == "r0" else k)
                        changed.discard(k)
                    changed.add("r0")
                elif name == "jmp":
                    v = r[ops[0][1:]]
                    step(*delay)
                    materialise()
                    out.append(f"jmp {v.show()}")
                elif name == "rts":
                    step(*delay)
                    materialise()
                    out.append(f"return r0={r['r0'].show()}")
                else:
                    out.append(f"?? {name} {','.join(ops)}")
                continue
            if name in ("bt", "bf"):
                emit_branch(out, name, t, int(ops[0], 16), r, materialise)
                index += 1
                continue
            step(pc, name, ops)
            index += 1
        r["#sp"] = sp
        r["#frame"] = frame
        r["#t"] = t
        return r, out, changed

    # ---- dataflow -----------------------------------------------------
    def run(self):
        self.discover()
        initial = {name: V(base=label) for name, label in self.names.items()}
        state = {self.entry: dict(initial, **{"#sp": 0, "#frame": {}})}
        work = [self.entry]
        for _ in range(20000):
            if not work:
                break
            start = work.pop()
            r, _, _ = self.evaluate(start, state[start], False)
            exit_state = {k: v for k, v in r.items()
                          if not k.startswith("#") and isinstance(v, V) and v.stable()}
            exit_state["#sp"] = r["#sp"]
            exit_state["#frame"] = r["#frame"]
            exit_state["#t"] = r["#t"]
            for s in self.succ[start]:
                if s not in state:
                    state[s] = dict(exit_state)
                    work.append(s)
                    continue
                old = state[s]
                merged = {k: v for k, v in old.items()
                          if k == "#sp" or (k in exit_state and exit_state[k] == v)}
                merged["#frame"] = {k: v for k, v in old.get("#frame", {}).items()
                                    if exit_state["#frame"].get(k) == v}
                if "#t" in old and old["#t"] == exit_state["#t"]:
                    merged["#t"] = old["#t"]
                if merged != old:
                    state[s] = merged
                    work.append(s)
        live = self.liveness()
        for start in sorted(self.blocks):
            entry = dict(state.get(start, {}))
            r, out, changed = self.evaluate(start, entry, True)
            tail = []
            for reg in REGS[:15]:
                if reg in changed and reg in live_out(live, self.succ[start]) and not r[reg].stable():
                    if r[reg].show() != reg:
                        tail.append(f"{reg} = {r[reg].show()}")
                elif reg in changed and reg in live_out(live, self.succ[start]):
                    succ_known = all(reg in state.get(s, {}) for s in self.succ[start])
                    if not succ_known:
                        tail.append(f"{reg} = {r[reg].show()}")
            if tail:
                cut = len(out)
                while cut and out[cut - 1].startswith(("if ", "goto ")):
                    cut -= 1
                out[cut:cut] = tail
            print(f"L{start & 0xffffff:06x}:")
            for line in out:
                print(f"    {line}")
            if self.succ[start] and not any(x.startswith(("goto", "jmp", "return")) for x in out[-1:]):
                print(f"    -> L{self.succ[start][-1] & 0xffffff:06x}")

    def liveness(self):
        use, define = {}, {}
        for start, body in self.blocks.items():
            u, d = set(), set()
            for pc, name, ops in body:
                reads, writes = access(name, ops)
                u |= reads - d
                d |= writes
            use[start], define[start] = u, d
        live = {s: set() for s in self.blocks}
        changed = True
        while changed:
            changed = False
            for s in self.blocks:
                out = set()
                for n in self.succ[s]:
                    out |= live.get(n, set())
                new = use[s] | (out - define[s])
                if new != live[s]:
                    live[s] = new
                    changed = True
        return live


def live_out(live, successors):
    out = set()
    for s in successors:
        out |= live.get(s, set())
    return out


def registers_in(operand):
    found = set()
    token = ""
    for ch in operand + " ":
        if ch.isalnum():
            token += ch
        else:
            if token in REGS:
                found.add(token)
            token = ""
    return found


def access(name, ops):
    src = ops[0] if ops else ""
    dst = ops[1] if len(ops) > 1 else ""
    if name in ("bsr", "jsr"):
        return registers_in(src) | {"r4", "r5", "r6", "r7"}, set(REGS[:8])
    if name in ("rts",):
        return {"r0"}, set()
    if name.startswith(("cmp/", "tst")) or name in ("mul.l",):
        reads = registers_in(src) | registers_in(dst)
        if src.startswith("#"):
            reads.add("r0") if name == "tst" or "r0" in dst else None
        return reads, set()
    if name in SIZE or name in ("mov", "extu.b", "extu.w", "exts.b", "exts.w", "neg", "not"):
        if dst.startswith("@"):
            return registers_in(src) | registers_in(dst), set()
        return registers_in(src), registers_in(dst)
    if name in ("add", "sub", "and", "or", "xor", "shld", "shad"):
        return registers_in(src) | registers_in(dst), registers_in(dst)
    if name in ("shll", "shll2", "shll8", "shll16", "shlr", "shlr2", "shlr8",
                "shlr16", "shar", "dec"):
        return registers_in(src), registers_in(src)
    if name in ("movt", "sts"):
        return set(), registers_in(dst or src)
    return registers_in(src) | registers_in(dst), set()


def emit_branch(out, name, cond, target, regs, materialise):
    taken_when_true = name in ("bt", "bt/s")
    text = cond.show()
    materialise()
    test = text if taken_when_true else f"!({text})"
    out.append(f"if ({test}) goto L{target & 0xffffff:06x}")


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("entry", type=lambda s: int(s, 0))
    ap.add_argument("--stop", type=lambda s: int(s, 0))
    ap.add_argument("--name", action="append", default=[],
                    help="name an argument register on entry, e.g. r5=self")
    ap.add_argument("--slot", action="append", default=[], help="offset=label")
    ap.add_argument("--image", default=IMAGE)
    args = ap.parse_args()
    names = dict(n.split("=", 1) for n in args.name)
    slots = {int(k, 0): v for k, v in (s.split("=", 1) for s in args.slot)}
    stop = args.stop or args.entry + 0x2000
    Function(Image(args.image), args.entry, stop, names, slots).run()


if __name__ == "__main__":
    main()
