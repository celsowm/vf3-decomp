"""Add to a translator watch file every untranslated code pointer that the image
keeps in a table (a run of at least three code pointers), plus the untranslated
targets of the recovered switch tables.  Run from the repository root.

    python tools/gap_roots.py <watch-file>
"""
import csv
import glob
import re
import struct
import sys

BASE = 0x8c010000
rom = open('extract/exe/1ST_READ.unsc.bin', 'rb').read()


def u16(a):
    return struct.unpack_from('<H', rom, a - BASE)[0]


have = set()
for f in glob.glob('src/fight/*.c'):
    text = open(f, errors='ignore').read()
    have.update(int(x, 16) for x in re.findall(r'P_(0c[0-9a-f]{6})', text))
    have.update(int(x, 16) & 0x1fffffff for x in re.findall(r'case 0x(0c0[0-9a-f]{5}|8c0[0-9a-f]{5})u?\s*:', text))

# the program's code ends where the literal tables start; take the highest
# translated address as the bound
code_top = 0x0c0ccd13  # the string pool starts right after the last body


def is_code_pointer(v):
    return (v >> 24) in (0x0c, 0x8c) and 0x0c010000 <= (v & 0x1fffffff) <= code_top and not v & 1


def looks_like_entry(a):
    """A function entry or a case label: it follows an unconditional transfer
    and its delay slot, or it starts by saving a register."""
    if a < BASE + 4 or a - BASE >= len(rom) - 2:
        return False
    before = u16(a - 4)
    if before == 0x000b or before == 0x002b or before >> 12 == 0xa or before & 0xf0ff in (0x402b, 0x0023):
        return True
    first = u16(a)
    return first == 0x4f22 or first & 0xff0f == 0x2f06


runs, run = [], []
for off in range(0, len(rom) - 3, 4):
    v = struct.unpack_from('<I', rom, off)[0]
    if is_code_pointer(v):
        run.append(v)
    else:
        if len(run) >= 3:
            runs.append(run)
        run = []

roots = {line for line in open(sys.argv[1]).read().split('\n') if line}
before = len(roots)
skipped = 0
for r in runs:
    for v in r:
        t = v & 0x1fffffff
        if t not in have:
            if looks_like_entry(t | 0x80000000):
                roots.add('pc 0x%08x' % (t | 0x80000000))
            else:
                skipped += 1
for row in csv.DictReader(open('extract/analysis/braf_tables.csv')):
    for x in row['targets'].split(';'):
        if x and (int(x, 16) & 0x1fffffff) not in have and (int(x, 16) & 0x1fffffff) <= code_top:
            roots.add('pc 0x%08x' % (int(x, 16) | 0x80000000))
# Rows of short stubs entered by a computed address: "bra x; nop" (4 bytes) and
# "mov.l lit,rN; jmp @rN; nop" (6 bytes).  Three or more in a row.
def stub_at(a):
    w = u16(a)
    if w >> 12 == 0xa and u16(a + 2) == 0x0009:
        return 4
    if w >> 12 == 0xd and u16(a + 2) == 0x402b | (w & 0x0f00) and u16(a + 4) == 0x0009:
        return 6
    return 0


a = 0x8c010000
stubs = 0
while (a & 0x1fffffff) < code_top - 16:
    row = []
    b = a
    while (n := stub_at(b)):
        row.append(b)
        b += n
    if len(row) >= 3:
        for x in row:
            if (x & 0x1fffffff) not in have:
                roots.add('pc 0x%08x' % x)
                stubs += 1
        a = b
    else:
        a += 2
print('%d untranslated stubs in rows' % stubs)
open(sys.argv[1], 'w').write('\n'.join(sorted(roots)) + '\n')
print('%d pointer tables; roots %d -> %d; %d table words skipped as not looking like code'
      % (len(runs), before, len(roots), skipped))
