#!/usr/bin/env python3
"""Inspect instruction, register, and memory events in a mixed Flycast trace."""

import argparse
import struct
from collections import Counter, deque
from pathlib import Path

import sh4
from golden_extract import NVALS, read_ram_group, read_records

ADDRESS_MASK = 0x1fffffff


def events(path):
    if path.stat().st_size % 8:
        raise ValueError("partial trace word")
    words = read_records(path)
    i = 0
    groups = {0xfa20: (4, None), 0xfa30: (NVALS + 2, 0xfa31),
              0xfa32: (NVALS + 2, 0xfa33)}
    while i < len(words):
        word = words[i]
        tag, pc = word & 0xffff, (word >> 16) & 0xffffffff
        if tag in (0xfa50, 0xfa60) and i + 1 < len(words):
            try:
                _, windows, ram, end = read_ram_group(words, i)
            except IndexError:
                windows = []
            if windows and end <= len(words) and words[end - 1] == ((pc << 16) | (tag + 1)):
                yield tag, pc, (windows, ram)
                i = end
                continue
        size, end = groups.get(tag, (0, 0))
        if end:
            matches = i + size <= len(words) and words[i + size - 1] == ((pc << 16) | end)
        else:
            # An instruction can share the tag's low 16 bits. A memory record
            # also carries an access width and a 32-bit address and value.
            matches = size and i + size <= len(words) and (
                words[i + 1] >> 48 in (1, 2, 4, 8) and words[i + 2] >> 32 == 0)
        if matches:
            yield tag, pc, words[i + 1:i + size - bool(end)]
            i += size
        else:
            if word >> 48:
                raise ValueError(f"unknown record at word {i}")
            yield 0, pc, (tag,)
            i += 1


def address(text):
    return int(text, 0) & ADDRESS_MASK


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    parser.add_argument("--pc", type=address, action="append", default=[])
    parser.add_argument("--write", type=address, action="append", default=[])
    parser.add_argument("--instruction", type=address, action="append", default=[])
    parser.add_argument("--value", type=lambda text: int(text, 0))
    parser.add_argument("--float-registers", action="store_true",
                        help="show the captured SH-4 FR register bank")
    parser.add_argument("--exits", action="store_true", help="also show captured return registers")
    parser.add_argument("--before", type=int, default=0, help="preceding instructions")
    parser.add_argument("--after", type=int, default=0, help="following instructions")
    parser.add_argument("--limit", type=int, default=20, help="events to show, 0 for all")
    args = parser.parse_args()
    if min(args.before, args.after, args.limit) < 0:
        parser.error("limits must be nonnegative")
    history = deque(maxlen=args.before)
    callers = Counter()
    shown = 0
    remaining = 0
    for tag, pc, data in events(args.trace):
        if not tag:
            if remaining:
                print_instruction(pc, data[0])
                remaining -= 1
            if pc & ADDRESS_MASK not in args.instruction:
                history.append((pc, data[0]))
                continue
            line = f"instruction {pc:08x}"
        elif (tag == 0xfa30 or (tag == 0xfa32 and args.exits)) and (
                not args.pc or pc & ADDRESS_MASK in args.pc):
            pr = data[16]
            event = "entry" if tag == 0xfa30 else "exit"
            if tag == 0xfa30:
                callers[pc & ADDRESS_MASK, pr & ADDRESS_MASK] += 1
            line = f"{event} {pc:08x} return {pr:08x} " + " ".join(
                f"r{i}={data[i]:08x}" for i in range(4, 9))
            if args.float_registers:
                values = struct.unpack("<16f", struct.pack("<16I", *data[21:37]))
                line += "\n  " + " ".join(f"fr{i}={value:.9g}" for i, value in enumerate(values))
        elif (tag == 0xfa20 and data[0] >> 47 & 1 and
              data[1] & ADDRESS_MASK in args.write and
              (args.value is None or data[2] == args.value)):
            line = f"store {pc:08x} [{data[1]:08x}] = {data[2]:08x}"
        else:
            continue
        if not args.limit or shown < args.limit:
            print(line)
            for address_, opcode in history:
                print_instruction(address_, opcode)
            remaining = args.after
            shown += 1
        if not tag:
            history.append((pc, data[0]))
    for (pc, pr), count in callers.most_common():
        print(f"{pc:08x} from {pr:08x}: {count}")


def print_instruction(pc, opcode):
    insn = sh4.decode(opcode, pc)
    print(f"  {pc:08x} {opcode:04x} {' '.join(insn or ())}")


if __name__ == "__main__":
    main()
