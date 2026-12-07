#!/usr/bin/env python3
"""intro_zero_adapter.py - readable vs generated coverage of the intro control path.

The intro's own control logic (the scene event callback 0x0c0a7f5a, its
scene-object children, and the leaf targets those children invoke) must run
on readable C, not on the generated adapters, for the intro to count as
ported.  This reports, for a list of entries on that path, whether each is
served by a hand-written module / the readable registry ("READABLE") or only
by a generated adapter ("ADAPTER").

The readable set is gathered the same way tools/handwritten_entries.py does
(`case 0x...` and `entry==0x...` in the non-generated modules) plus the
registry rows in src/fight/readable.c (`{ 0x0c..., "name", fn, mask }`), which
the simple scan misses (docs/re/AGENTS).  One extra flag flags an entry that
appears in no generated module at all.

    python tools/intro_zero_adapter.py [0x0c... ...]
"""
import re
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
FIGHT = REPO / 'src' / 'fight'

GENERATED = re.compile(r'(adapter|phase1|phase2|fifth|seventh|eighth|next|motion|'
                       r'sweep|ultimate|tickgap|device)')

# The intro callback's own child list and the leaves those children reach
# through literal-pool pointers (from scene_event_object_callback.c / 0x0c096864).
INTRO_PATH = [
    0x0c0a7f5a,  # the event callback itself
    0x0c035c60, 0x0c096864, 0x0c0355ca, 0x0c0357bc, 0x0c03550c, 0x0c0355a0,
    0x0c035ca4, 0x0c035a4e, 0x0c0371e6, 0x0c035bc6, 0x0c03571c,
]


def readable_set():
    served = set()
    for path in sorted(FIGHT.glob('*.c')):
        if GENERATED.search(path.name):
            continue
        text = path.read_text(errors='replace')
        for m in re.finditer(r'case\s+(0x[0-9a-fA-F]+)u?\s*:', text):
            served.add(int(m.group(1), 16))
        for m in re.finditer(r'entry\s*==\s*(0x[0-9a-fA-F]+)u?', text):
            served.add(int(m.group(1), 16))
        # the readable registry shape: { 0x0c..., "name", fn, mask }
        for m in re.finditer(r'\{[^}]*\b(0x0c[0-9a-fA-F]{5,7})u?[^}]*\}',
                             text):
            served.add(int(m.group(1), 16))
    return served


def generated_owned():
    owned = set()
    for path in sorted(FIGHT.glob('*_adapter*.c')):
        text = path.read_text(errors='replace')
        for m in re.finditer(r'case\s+0x0c([0-9a-fA-F]+)u?\s*:', text):
            owned.add(int('0c' + m.group(1), 16))
        for m in re.finditer(r'\b0x0c([0-9a-fA-F]{5,7})u?', text):
            owned.add(int('0c' + m.group(1), 16))
    return owned


def main():
    entries = [int(a, 16) for a in sys.argv[1:]] or INTRO_PATH
    served = readable_set()
    owned = generated_owned()
    print(f"{'entry':>11}  {'coverage':<9} module")
    adapter_only = 0
    for e in sorted(entries):
        if e in served:
            cov, mod = 'READABLE', ''
        elif e in owned:
            cov, mod = 'ADAPTER', ''
            adapter_only += 1
        else:
            cov, mod = 'ADAPTER?', '(no generated module)'
            adapter_only += 1
        print(f"0x{e:08x}  {cov:<9} {mod}")
    print(f"\n{len(entries)} entries: {len(entries)-adapter_only} readable, "
          f"{adapter_only} adapter-only")


if __name__ == '__main__':
    main()
