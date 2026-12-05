#!/usr/bin/env python3
"""Convert invocation-addressed VF3CAP3/4/5/6/7 specimens into compatible .cases.

The fingerprint includes registers, XF, FPUL, initial RAM and device reads. Repeated inputs
with different exits are errors, never silently deduplicated. Invalid samples
are retained in the manifest but excluded from replay. All reads are bounded.
"""
import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
import struct

PAGE = 4096

def records(path):
    with Path(path).open("rb") as f:
        def take(n):
            data = f.read(n)
            if len(data) != n:
                raise ValueError(f"{path}: truncated record at {f.tell()}")
            return data
        magic=take(8)
        if magic not in (b"VF3CAP3\0",b"VF3CAP4\0",b"VF3CAP5\0",b"VF3CAP6\0",b"VF3CAP7\0"):
            raise ValueError(f"{path}: unsupported capsule format")
        seen = set()
        while True:
            raw = f.read(8)
            if not raw:
                break
            if len(raw) != 8:
                raise ValueError(f"{path}: truncated invocation ID")
            ident, = struct.unpack("<Q", raw)
            if ident in seen or not ident:
                raise ValueError(f"{path}: duplicate/zero invocation ID {ident}")
            seen.add(ident)
            entry, exitpc, flags, npage, nop, nstate = struct.unpack("<6I", take(24))
            ndev, = struct.unpack('<I',take(4)) if magic in (b"VF3CAP5\0",b"VF3CAP6\0",b"VF3CAP7\0") else (0,)
            expected_state = {b"VF3CAP3\0":54,b"VF3CAP4\0":55,b"VF3CAP5\0":55,b"VF3CAP6\0":63,b"VF3CAP7\0":63}[magic]
            maximum_ops = 500000 if magic == b"VF3CAP7\0" else 100000
            # The oracle records up to 1024 RAM pages per specimen (see
            # docs/re/oracle_device_reads.md); the parser has to admit every
            # page the oracle can legally hand us, or a wide probe is thrown
            # away as "invalid record sizes" after the capture already paid
            # for it.
            maximum_pages = 1024
            if npage > maximum_pages or nop > maximum_ops or ndev > 16384 or nstate != expected_state:
                raise ValueError(f"{path}: invalid record sizes")
            before, after = take(nstate*4), take(nstate*4)
            pages = []
            bases = set()
            for _ in range(npage):
                base, = struct.unpack("<I", take(4))
                if base in bases or base % PAGE or not 0x0C000000 <= base < 0x0D000000:
                    raise ValueError(f"{path}: invalid RAM page {base:08x}")
                bases.add(base)
                pages.append((base, take(PAGE), take(PAGE)))
            ops = list(struct.iter_unpack("<2I", take(nop * 8)))
            device = list(struct.iter_unpack('<4I', take(ndev * 16)))
            if not ops or (ops[0][0] & 0x1FFFFFFF) != (entry & 0x1FFFFFFF):
                raise ValueError(f"{path}: missing invocation entry instruction")
            yield dict(id=ident, entry=entry, exitpc=exitpc, flags=flags,
                       before=before, after=after, pages=sorted(pages), ops=ops,
                       device=device, nstate=nstate)

def gd_records(path):
    """The observer's drive-state log for one capsule (VF3_GDLOG).

    The REIOS GD-ROM service is not SH-4 RAM: its request counter and its
    status survive across calls and decide whether GDROM_REQ_CMD is accepted
    at all.  The observer writes one 'S' record (the state when the specimen
    started) and one 'E' record (the state when it ended) per invocation, so
    the corpus can carry the state the guest actually saw.

    The log is keyed by the invocation id, which the observer restarts at 1 for
    every run, so it only ever belongs to the capsule of that run.
    """
    log = Path(str(path) + ".gdlog")
    if not log.exists():
        return {}
    out = {}
    for line in log.read_text(encoding="ascii", errors="replace").splitlines():
        fields = line.split()
        if len(fields) != 19 or fields[0] not in ("S", "E"):
            continue
        try:
            out[(fields[0], int(fields[1]))] = [int(word, 16) for word in fields[3:]]
        except ValueError:
            continue
    return out


def convert(paths, out, entries=None, clean_only=False):
    out = Path(out)
    grouped, invalid, runs = defaultdict(dict), [], []
    nondeterministic = set()
    for path in paths:
        summary=Path(str(path)+'.summary.json')
        run=json.loads(summary.read_text()) if summary.exists() else {"summary_missing":True}
        count=0
        gd = gd_records(path)
        for r in records(path):
            count+=1
            r["gd"] = gd.get(("S", r["id"]))
            source = dict(source=str(path), invocation=r["id"], entry=f'0x{r["entry"]:08x}',
                          exit=f'0x{r["exitpc"]:08x}')
            if r["flags"]:
                invalid.append({**source, "flags": r["flags"]})
                continue
            if clean_only and r["device"]:
                # A specimen that touched the device bus recorded an access tape
                # outside every captured RAM window. It stays valid evidence of
                # what the guest did, but it is not a replayable case: exclude
                # it when the goal is a corpus a C port can be bound to.
                invalid.append({**source, "flags": 16,
                                "note": "device access outside captured windows"})
                continue
            if entries is not None and (r['entry']|0x80000000) not in entries:
                continue
            entry = r['entry'] | 0x80000000
            if entry in nondeterministic:
                continue
            input_device = b''.join(struct.pack('<4I',*event) for event in r['device'] if event[3]==0)
            all_device = b''.join(struct.pack('<4I',*event) for event in r['device'])
            executed_entry = struct.pack("<I", r["ops"][0][0])
            key = hashlib.sha256(executed_entry + r["before"] + b"".join(struct.pack("<I", b)+a for b,a,_ in r["pages"]) + input_device).hexdigest()
            signature = hashlib.sha256(r["after"] + struct.pack("<I",r["exitpc"])+b"".join(z for _,_,z in r["pages"]) + all_device).hexdigest()
            bucket = grouped[entry]
            if key in bucket:
                if bucket[key]["signature"] != signature:
                    # An unobserved device or transient input makes strict
                    # replay unsafe; quarantine the entire entry.
                    nondeterministic.add(entry)
                    del grouped[entry]
                    continue
                bucket[key]["sources"].append(source)
            else:
                bucket[key] = {**r, "signature":signature, "sources":[source]}
        if not run.get('summary_missing'):
            if run['completed']!=count or run['started']!=count+len(run['incomplete']):
                raise ValueError(f'{path}: invocation summary disagrees with records')
            if run.get('unaccounted'):
                # An armed invocation vanished without a record (a probe aborted
                # while the run was tearing down). Report it; do not silently
                # treat the corpus as complete.
                print(f"WARNING {path}: {run['unaccounted']} armed invocation(s) "
                      f"unaccounted at shutdown")
        runs.append({"source":str(path),**run})
    out.mkdir(parents=True, exist_ok=True)
    manifest = {"format":"VF3CAP6 (CAP3/4/5 compatible)", "inputs":[str(p) for p in paths], "runs":runs,
                "invalid":invalid, "nondeterministic_entries":[hex(e) for e in sorted(nondeterministic)], "entries":{},
                "gd_state_entries":[]}
    if entries is not None: manifest['selected_entries']=[hex(e) for e in sorted(entries)]
    for entry, bucket in sorted(grouped.items()):
        stem = f"f_{entry:08x}"
        lines, xfin, xfout, extras, gbrs, banks, devices, cases = [], bytearray(), bytearray(), bytearray(), bytearray(), bytearray(), bytearray(), []
        gds, entry_pcs = bytearray(), bytearray()
        gd_complete = True
        allops = {}
        for i, r in enumerate(bucket.values()):
            # Merge adjacent pages to fit older replay runners efficiently.
            wins = []
            for base,a,z in r["pages"]:
                if wins and wins[-1][0]+len(wins[-1][1]) == base:
                    wins[-1][1].extend(a); wins[-1][2].extend(z)
                else:
                    wins.append([base, bytearray(a), bytearray(z)])
            if not wins:
                # Register-only helpers still need a harmless RAM mapping.
                wins = [[0x0C000000, bytearray(4), bytearray(4)]]
            a, z = f"{stem}_{i}.in.bin", f"{stem}_{i}.out.bin"
            (out/a).write_bytes(b"".join(w[1] for w in wins))
            (out/z).write_bytes(b"".join(w[2] for w in wins))
            window = str(len(wins))+" "+" ".join(f"{b:08x} {len(v):x}" for b,v,_ in wins)
            before=struct.unpack(f'<{r["nstate"]}I',r["before"]); after=struct.unpack(f'<{r["nstate"]}I',r["after"])
            lines.append(" ".join(f"{v:08x}" for v in (*before[:37],*after[:37]))+f" {a} {window} {z} {window}")
            xfin.extend(r["before"][148:212]); xfout.extend(r["after"][148:212])
            extras.extend(struct.pack("<4I",before[53],after[53],r["entry"],r["exitpc"]))
            entry_pcs.extend(struct.pack("<I", r["ops"][0][0]))
            gbrs.extend(struct.pack("<3I",before[54] if r["nstate"]>=55 else 0,after[54] if r["nstate"]>=55 else 0,r["nstate"]>=55))
            banks.extend(struct.pack('<I',r['nstate']==63))
            banks.extend(r['before'][220:252] if r['nstate']==63 else bytes(32))
            banks.extend(r['after'][220:252] if r['nstate']==63 else bytes(32))
            if r.get("gd"):
                gds.extend(struct.pack("<16I", *r["gd"]))
            else:
                # A case without the drive state would leave a hole in the
                # sidecar; the whole entry keeps the narrow idle behaviour.
                gd_complete = False
            devices.extend(struct.pack('<I',len(r['device'])))
            devices.extend(b''.join(struct.pack('<4I',*event) for event in r['device']))
            cases.append({"sources":r["sources"], "instructions":len(r["ops"]), "pages":len(r["pages"]),
                          "device_accesses":len(r['device'])})
            for pc,op in r["ops"]:
                if pc in allops and allops[pc]!=op:
                    raise ValueError(f"Self-modifying code at {pc:08x}")
                allops[pc]=op
        (out/f"{stem}.cases").write_text("\n".join(lines)+"\n",encoding="ascii")
        (out/f"{stem}.xfin.bin").write_bytes(xfin); (out/f"{stem}.xfout.bin").write_bytes(xfout)
        (out/f"{stem}.extra.bin").write_bytes(extras)
        (out/f"{stem}.entrypc.bin").write_bytes(entry_pcs)
        (out/f"{stem}.gbr.bin").write_bytes(gbrs)
        (out/f"{stem}.bank.bin").write_bytes(banks)
        (out/f"{stem}.dev.bin").write_bytes(devices)
        if gd_complete and gds:
            (out/f"{stem}.gd.bin").write_bytes(gds)
            manifest["gd_state_entries"].append(f"0x{entry:08x}")
        (out/f"{stem}.ops.json").write_text(json.dumps({f"{pc:08x}":f"{op:04x}" for pc,op in sorted(allops.items())},indent=1))
        manifest["entries"][f"0x{entry:08x}"] = cases
        print(f"{stem}: {len(lines)} distinct complete cases, {len(allops)} executed PCs")
    (out/"capsule_manifest.json").write_text(json.dumps(manifest,indent=1),encoding="utf-8")
    print("Rejected specimens:",dict(Counter(r["flags"] for r in invalid)))
    print("Quarantined nondeterministic entries:",len(nondeterministic))
    return manifest

if __name__ == "__main__":
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("capsules", nargs="+")
    ap.add_argument("--out",required=True)
    ap.add_argument("--clean-only",action="store_true",
                    help="drop specimens whose device tape reaches outside the "
                         "captured RAM windows (not replayable by a C port)")
    a=ap.parse_args()
    convert(a.capsules,a.out,clean_only=a.clean_only)
