#!/usr/bin/env python3
"""Extract one opaque material from a reference_draws.txt.ta frame.

The log contains TA blocks and their source PCs. This produces a raw TA list
containing all polygon headers with the requested exact TCW and their vertex
blocks; it is suitable for offline rendering by vf3pvr. Other scene geometry
is deliberately omitted, so this is not a complete frame.
"""
import argparse
from pathlib import Path
import struct


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('frame', type=int)
    parser.add_argument('tcw', type=lambda value: int(value, 0))
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    selected = False
    header_tail = False
    headers = vertices = 0
    output = bytearray()
    for line in args.log.open():
        fields = line.split()
        if len(fields) < 11 or int(fields[0]) != args.frame:
            continue
        words = [int(word, 16) for word in fields[3:11]]
        if header_tail:
            if selected:
                output.extend(struct.pack('<8I', *words))
            header_tail = False
            continue
        pcw = words[0]
        kind = pcw >> 29
        if kind == 4:
            selected = words[3] == args.tcw
            header_tail = bool(pcw & 8) and ((pcw >> 4) & 3) == 2 and bool(pcw & 4)
            if selected:
                headers += 1
                output.extend(struct.pack('<8I', *words))
        elif kind == 7 and selected:
            vertices += 1
            output.extend(struct.pack('<8I', *words))
    if not headers or not vertices:
        raise SystemExit('no matching material')
    output.extend(bytes(32))
    args.output.write_bytes(output)
    print(f'{headers} headers, {vertices} vertex blocks, {len(output)} bytes -> {args.output}')


if __name__ == '__main__':
    main()
