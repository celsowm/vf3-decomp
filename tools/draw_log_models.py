#!/usr/bin/env python3
"""Name the POL models behind a frame's submissions in reference_draws.txt.

The log (flycast_capture.py --reference-draw-tas) holds, per submission, the
TA frame, a sequence number, the model node address and the caller's PR.
For each POL file given, the load base is voted from node - model offset, and
the submissions are listed by (file, caller) with the model slots drawn.

    python tools/draw_log_models.py LOG 277 extract/gamedata/MKAO_AKI.POL
"""

import argparse
import collections
from pathlib import Path

from pol_model_inventory import tagged_spans


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("log", type=Path)
    parser.add_argument("frame", type=int)
    parser.add_argument("models", type=Path, nargs="*")
    args = parser.parse_args()
    with args.log.open() as stream:
        rows = [fields for fields in map(str.split, stream) if fields[0] == str(args.frame)]
    nodes = collections.Counter(int(row[2], 16) & 0x1fffffff for row in rows)
    owner = {}
    for path in args.models:
        _, _, starts = tagged_spans(path.read_bytes())
        votes = collections.Counter(node - start for node in nodes for start in starts)
        if not votes:
            continue
        base, hits = votes.most_common(1)[0]
        print(f"{path.name}: base 0x{base:x}, {hits} of {len(starts)} models submitted")
        for node in nodes:
            if node - base in starts:
                owner.setdefault(node, (path.stem, sorted(starts[node - base])[0]))
    seen = collections.defaultdict(list)
    for row in rows:
        name, slot = owner.get(int(row[2], 16) & 0x1fffffff, ("?", int(row[1])))
        seen[name, row[3]].append(slot)
    print(f"TA {args.frame}: {len(rows)} submissions")
    for (name, caller), slots in sorted(seen.items()):
        label = "slots" if name != "?" else "sequence"
        print(f"  {name} caller {caller}: {len(slots)} draws, {label} {sorted(set(slots))[:40]}")


if __name__ == "__main__":
    main()
