"""Read ordered ARM memory evidence. Callback time is coarse SH-4 time.

The trace contains all ARM stores and reads of the low protocol region. A
queue read is a consumption lead, not proof of its command's meaning.
"""
import argparse
from collections import Counter
import json
from pathlib import Path
import struct
from audio_determinism import sha


def records(path):
    with Path(path).open('rb') as f:
        if f.read(8)!=b'VF3ARM1\0': raise ValueError('unsupported ARM trace')
        previous=0
        while data:=f.read(40):
            if len(data)!=40: raise ValueError('truncated ARM record')
            seq,cycle,pc,op,addr,value,size,store=struct.unpack('<QQ6I',data)
            if seq!=previous+1 or size not in (1,2,4) or store not in (0,1):
                raise ValueError('invalid ARM record')
            previous=seq
            yield dict(sequence=seq,callback_cycle=cycle,pc=pc,opcode=op,
                       address=addr,value=value,size=size,store=bool(store))


def native_writes(path):
    with path.open('rb') as stream:
        while payload := stream.read(40):
            if len(payload) != 40:
                raise ValueError('truncated native ARM trace')
            sample, address, value, size, pc = struct.unpack('<5Q', payload)
            if address & 0x80000000:
                address = 0x800000 | (address & 0x7fff)
            yield sample, address, value, size, pc


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('trace',type=Path)
    ap.add_argument('--out',type=Path)
    ap.add_argument('--address', type=lambda value: int(value, 0), action='append',
                    help='show events at these bus addresses; repeatable')
    ap.add_argument('--pc', type=lambda value: int(value, 0), action='append',
                    help='show events from these ARM instruction addresses; repeatable')
    ap.add_argument('--cycle-range', nargs=2, type=lambda value: int(value, 0),
                    metavar=('START', 'END'),
                    help='show events in this half-open timestamp range')
    ap.add_argument('--stores-only', action='store_true', help='select stores in an address query')
    ap.add_argument('--native', action='store_true', help='query the native write trace, with timestamps in PCM frames')
    ap.add_argument('--limit', type=int, default=40, help='maximum rows in an address query')
    args=ap.parse_args()
    if args.limit < 1:
        ap.error('--limit must be positive')
    if args.cycle_range and args.cycle_range[1] <= args.cycle_range[0]:
        ap.error('--cycle-range END must be greater than START')
    if args.native and not (args.address or args.pc or args.cycle_range):
        ap.error('--native requires an address, PC or cycle-range query')
    if args.address or args.pc or args.cycle_range:
        seen = 0
        writes = ((row['callback_cycle'], row['address'], row['value'], row['size'], row['pc'], row['store'])
                  for row in records(args.trace))
        if args.native:
            writes = ((*row, True) for row in native_writes(args.trace))
        for clock, address, value, size, pc, store in writes:
            if args.cycle_range and not (args.cycle_range[0] <= clock < args.cycle_range[1]):
                continue
            if ((args.address and address not in args.address) or
                    (args.pc and pc not in args.pc) or (args.stores_only and not store)):
                continue
            kind = 'store' if store else 'read'
            print(f"{clock:12}  {pc:08x}  {kind:5}  {address:06x}/{size}  {value:08x}")
            seen += 1
            if seen == args.limit:
                break
        return
    if args.out is None:
        ap.error('provide --out for a report or --address/--pc for an event query')
    counts=Counter()
    queue=[]
    voice=[]
    total=0
    for row in records(args.trace):
        total+=1
        addr=row['address']
        counts[(row['store'],f'0x{row["pc"]:08x}')]+=1
        if addr<0x800000 and 0x400<=(addr&0x1fffff)<0x500: queue.append(row)
        if row['store'] and 0x800000<=addr<0x802000: voice.append(row)
    result=dict(coverage_credit=False,source=dict(path=str(args.trace),sha256=sha(args.trace)),
                event_count=total, complete_requires_log_footer=True,
                pc_counts=[dict(store=key[0],pc=key[1],count=count)
                           for key,count in sorted(counts.items())],
                queue_accesses=queue,voice_register_writes=voice)
    args.out.write_text(json.dumps(result,indent=2)+'\n')
    print(f'{total} records; {len(queue)} queue accesses; {len(voice)} voice register writes')


if __name__=='__main__': main()
