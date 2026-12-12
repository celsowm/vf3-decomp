# MOTHEAD.BIN structural inspection

`MOTHEAD.BIN` is 168,391 bytes. `tools/mothead_inspect.py` is a read-only
diagnostic for its candidate leading table of little-endian u32 offsets and
the bounded byte spans those offsets select. It does not assign action,
character, or motion meanings to rows or record fields.

For the extracted file, the current structural scan finds a 2,959-row prefix
(`0x2e3c` bytes), no zero rows, and 2,644 unique in-file offsets. The first
nonzero word outside the file occurs at row 2,959, which is used as the
candidate table boundary. This is an observed heuristic, not a proven format
marker. Duplicate table rows can point to the same offset; each displayed
record span ends at the next unique offset, or at EOF for the last span.

Use the default short listing to inspect the table and first 24 records, or
request a specific record by its file offset:

```powershell
python tools/mothead_inspect.py extract/gamedata/MOTHEAD.BIN
python tools/mothead_inspect.py extract/gamedata/MOTHEAD.BIN --record 0x5b38
```

`--limit 0 --json` emits table statistics without record bodies. `--all` emits
every unique record, which can produce a large report. Search for candidate
little-endian u16 values with repeatable `--find-u16`; each result includes its
record offset, relative offset, table rows, and surrounding bytes:

```powershell
python tools/mothead_inspect.py extract/gamedata/MOTHEAD.BIN --limit 0 --find-u16 0x41a --find-u16 0x956
```

The aligned u16 search finds six `0x41A` byte-pattern matches and no `0x956`
matches. The action names for these IDs remain unresolved.

The opening's hand event checkpoints establish a direct lookup for two
motion IDs. The active motion `0x503` reads hand events from table row
1282, and `0x00d` reads them from row 12. Both rows use `motion ID - 1`.
At file offsets `0x610e`, `0x6115`, `0x5ffc`, and `0x6003`, the live
event bytes match the original `MOTHEAD.BIN`. The seven-byte command
`0x13` carries a hand selector at `+3`, pose selector at `+4`, and a
little-endian duration at `+5`. The actor's hand-swap flag reverses the
selected hand. See [SDL opening evidence](boot_sdl_intro.md#hand-pose-interpolation-during-the-opening).

## Opening event clock

The motion installer at `0x0c0ad390` selects the `motion ID - 1` row and
passes record byte 12 to the initialization command reader at `0x0c0ad578`.
The `0x08` initialization marker advances by one byte to the first timed
command. In the opening capture, that puts the two Akira streams at `0x610e`
and `0x5ffc`. The Wolf streams start at `0xeb4c` and `0x6044`. Several
motion IDs alias the record containing `0xeb4c`, including `0x9c`.

`0x0c0ae23c` passes the actor's whole motion frame (`+0x3e`) to the timed
dispatcher. Each command starts with its opcode and absolute little-endian
target frame. A frame below that target leaves the cursor at the same
command. A due command advances by its record length. Equal-time commands
are visited in file order. Opcode zero ends the stream.

The C reader can locate the four observed streams in the asset archive and
report due commands or the next pending command. It stops with an explicit
status when a due opcode has an unresolved layout. The current reader
covers the initialization and timed record layouts seen in this capture.
Execution of movement, sound and other event effects still depends on
their native handlers.

The SDL opening feeds timed hand events through the recovered blend and
finger matrices using the active clip's whole-frame clock. Initialization
opcode `0x01` writes the successor to actor `+0x1a02` at `0x0c0ad7d4`
and advances three bytes. The reader now reaches the timed stream after that
opcode. Akira's `0x41a` record begins timed playback at file offset `0x7bb3`
and Wolf's `0x5c8` at `0x7c59`. Both issue two hand events at frame 1.
For successor `0x7fff`, `0x0c0ae0ec` resets the motion frame to 1 and
restores the timed cursor from actor `+0x1a34`. Direct successor IDs install
the next motion. For `0x7ffe`, the selector at `0x0c0aa610` indexes eight
halfwords at `0x0c102d6c` using actor slot, opponent motion and scene word
`0x0c29bcd8`. Shun's `0x177` is one such record. The SDL opening updates the
two actors together in the order observed in the motion timer capture. It
uses zero for the scene word, as observed in save slots 5, 10, 12, 15, 18 and
22. The value between those checkpoints has not been verified.
Same-costume placements retain the hand blend. A costume change seeds it
from the new fighter's first endpoint.

The timing comparison pairs register snapshots immediately after the cursor
load (`0x0c0ae29e`) and at the whole-frame comparison (`0x0c0ae2c6`). The
native result agrees on 112 decisions across four streams, including 13
dispatches and 99 waits. The four captured hand commands dispatch at motion
frame 1. Later commands in the same records wait for their authored frames.

```powershell
cmake --build build --target vf3nativeviewtest vf3port
python tools/mothead_inspect.py extract/gamedata/MOTHEAD.BIN `
    --motion-id 0x41a --motion-id 0x5c8 --motion-id 0x177
python tools/sh4dump.py 8c0aa610 17
python tools/sh4dump.py 8c102d6c 8
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --state extract/analysis/st01_oracle_view_v1/data/vf3_5.state --reference-frame 42 `
    --reference-state-ta 13 --reference-state-pc-series 0x0c0ae29e:1:0:1 `
    --reference-state-pc-series 0x0c0ae2c6:1:0:1 --timeout 4 `
    --out extract/analysis/intro_motion_timer
python tools/mothead_inspect.py extract/gamedata/MOTHEAD.BIN `
    --clock-capture extract/analysis/intro_motion_timer --ram-base 0x0c5ca800 `
    --motion-id 0x503 --motion-id 0x0d --motion-id 0x9c --motion-id 0x0e
```
