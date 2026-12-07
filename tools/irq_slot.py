#!/usr/bin/env python3
"""Inspect the SH-4 external-interrupt route in a RAM image.

The boot installs VBR = 0x8C00F400 (1ST_READ's `ldc r0,vbr`), so an external
interrupt enters the executable trampoline at VBR + 0x600 = 0x8C00FA00.  That
trampoline reads CCN INTEVT (0xFF000028), stores it at [0x8C00FA18] and jumps
to the SDK entry 0x8C004C66, which saves the registers and dispatches on the
SDK *event table*: event E is handled by the word at

    table_base + (E >> 3)

(the dispatcher at 0x0C004058 shifts INTEVT right by three and ADDS it to the
base - it does NOT scale by four).  Event 0x320 (the channel-2 DMA end) is
therefore slot table_base + 0x64.  The default, unregistered slot holds the
stub 0xAC004054 (`rts; mov #1,r0` -> "no handler"); the running game overwrites
the slots it cares about (the reference boots with the ASIC handler 0x0C06423A
in slot 0x320 and 0x0C0460E8 in slot 0x380).

This tool reads that route out of a flat 16 MiB RAM image (guest base
0x0C000000; a port `--dump-ram` image or a `flycast_ram.py --dump` of a
reference savestate) and, given a second image, diffs the two.

Usage:
    python tools/irq_slot.py IMAGE [--vbr ADDR] [--table ADDR] [--events 0x320,0x8,...]
                              [--ref IMAGE] [--bytes 24]

A handler word ending in _000000/_004054-ish is flagged; everything else is
printed as a candidate handler.  The 0xAC... / 0x8C... / 0x0C... prefixes are
kept as stored (the SDK stores uncached 0xAC mirrors).
"""
import argparse
import sys

GUEST_BASE = 0x0C000000
SIZE = 0x01000000


def load(path):
    with open(path, "rb") as f:
        b = f.read(SIZE)
    if len(b) != SIZE:
        raise SystemExit(f"{path}: expected {SIZE} bytes, got {len(b)}")
    return b


def r8(b, a):
    o = (a & 0x0FFFFFFF) - GUEST_BASE
    if o < 0 or o + 1 > SIZE:
        return 0
    return b[o]


def r32(b, a):
    o = (a & 0x0FFFFFFF) - GUEST_BASE
    if o < 0 or o + 4 > SIZE:
        return 0
    return int.from_bytes(b[o:o + 4], "little")


def is_stub(v):
    return v in (0xAC004054, 0xAC004056, 0)


def describe(v, what):
    if is_stub(v):
        return f"{what}: DEFAULT STUB (no handler registered)"
    return f"{what}: {v:08X}"


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("image")
    ap.add_argument("--vbr", type=lambda s: int(s, 0), default=0x8C00F400)
    ap.add_argument("--table", type=lambda s: int(s, 0), default=0x8C00F5C0)
    ap.add_argument("--events", default="0x320,0x8,0x4,0x380,0x160,0x1c0")
    ap.add_argument("--ref", default=None)
    ap.add_argument("--bytes", type=int, default=24)
    args = ap.parse_args()

    b = load(args.image)
    ref = load(args.ref) if args.ref else None

    print("# IRQ route inspection")
    print(f"image      {args.image}")
    if args.ref:
        print(f"reference  {args.ref}")

    vec = args.vbr + 0x600
    print(f"\nvector     VBR+0x600 = {vec:08X} (first {args.bytes} bytes)")
    vbytes = bytes(r8(b, vec + i) for i in range(args.bytes))
    print("  " + vbytes.hex())
    if ref:
        rbytes = bytes(r8(ref, vec + i) for i in range(args.bytes))
        print("  ref:      " + rbytes.hex())
        print("  trampoline identical: " + str(vbytes == rbytes))

    print(f"\nentry glue  [vec]:     {vec:08X}")
    # The glue the SDK reads: INTEVT register, its RAM copy, the interrupt stack.
    intevt_reg = 0xFF000028
    print(f"  INTEVT reg {intevt_reg:08X}: {r32(b, intevt_reg):08X}"
          + (f"   ref {r32(ref, intevt_reg):08X}" if ref else ""))
    for a, name in ((0x8C00FA18, "INTEVT copy"),
                    (0x8C00FA1C, "interrupt stack ptr"),
                    (0x8C00F520, "SDK irq-stack init")):
        print(f"  [{a:08X}] {name}: {r32(b, a):08X}"
              + (f"   ref {r32(ref, a):08X}" if ref else ""))

    print(f"\nevent table {args.table:08X}, slot = base + (event>>3)")
    for es in args.events.split(","):
        e = int(es, 0)
        slot = args.table + (e >> 3)
        if slot & 3:
            print(f"  event {e:04X} slot {slot:08X}  (slot not 4-aligned; skip)")
            continue
        v = r32(b, slot)
        line = f"  event {e:04X} slot {slot:08X} = {v:08X}"
        if not is_stub(v):
            line += "  <-- registered handler"
        elif ref:
            rv = r32(ref, slot)
            if not is_stub(rv):
                line += f"; ref has {rv:08X}"
        else:
            line += "  (default stub)"
        print(line)

    # All non-stub slots, to see what the game registered.
    print("\nregistered (non-stub) slots:")
    n = 0
    for i in range(0, 0x200, 4):
        a = args.table + i
        v = r32(b, a)
        if not is_stub(v):
            ev = (i << 3)
            print(f"  slot+{i:04X} event~{ev:04X} = {v:08X}")
            n += 1
    if n == 0:
        print("  (none)")
    if ref:
        differ = [f"{args.table + i + 0:04X}" for i in range(0, 0x200, 4)
                  if r32(b, args.table + i) != r32(ref, args.table + i)]
        print(f"\nslots that differ port vs ref ({len(differ)}): {', '.join(differ[:40])}")


if __name__ == "__main__":
    sys.exit(main())
