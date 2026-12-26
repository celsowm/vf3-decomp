# The sound of an engine match

`vf3port` plays the matches the original engine runs with the game's own sound
program (`src/host/native_port_sound.c`): `SNDDRV.BIN` on the ARM7 model, the
match's DTPK banks, and the requests the retail tick itself makes.  The port's
synthesized cues and preview voices are off during these matches.  Its own
fight and its menus are unchanged.

## Requests

The tick writes 32-bit words into a 64-slot ring at sound RAM `0x400`; main RAM
`0x0C19E218` holds the address of the next slot (`0xA0800400..0xA08004FF`).
The writer (`0x8C040F1E`) refuses a slot the driver has not cleared yet.  The
low byte is the class: `a0` control, `a8` music, `a9` effects, `aa` stage,
`ab` voice.  The snapshot restored at each round start holds an old ring
address, so the engine keeps the live one across restarts.

## Handing the driver its banks

1. Sound RAM cleared, the driver at 0, the ARM7 released.
2. The banks one after another from `0x10000` (4-byte aligned).  The id of each,
   byte 4 of its `DTPK` header, goes into the list at `0x60`, ended by
   `0xFFFFFFFF`.
3. Request `0x000018A0`.  The driver sets the word at `0xB4` to 1.
4. The host writes 1 at `0xB0`.  The driver builds its package table itself.
5. The music request.

The model's own registration of packages (`aica_register_kit`) is off then.

## Which banks and which music

All tables are in `1ST_READ.BIN` (loaded at `0x8C010000`); the stage is the byte
at `0x0C29B880`.

| What | Table | Rule |
|---|---|---|
| File names | `0x8C1068AC` | by file number |
| Music | `0x8C10BCBC`, 8 bytes per stage | a sound number; the Dural fight takes 33 |
| Its request | `0x8C1025F0` | by sound number |
| Its bank | `0x8C1106A8` | pairs of file and sound number |
| Stage effects | `0x8C1105A8`, 8 bytes per stage | first word, a file number |
| Voices | `0x8C1107B0`, by fighter | stages with `stage & 15` in 2, 4, 7, 8, 14 take the `VOF*FX` set, 13 words on |

`COIN`, `ANAUNCE` and `PLAYER` always load.

## Checked

- All 156 match snapshots open the sound.
- Over 1500 fields of one fight the game's memory is the same with and without
  the driver, the ring address aside.
- Each request the tick made in twelve fights (one per fighter), played alone,
  is audible: effects, stage sounds and voices.
- A field costs about 2.4 ms more; a match loads 0.13 s later.

## Not checked, or preview

- Not compared with the emulator's audio, and not judged by ear.
- A stage with no effects bank in the table gets `ST_ETC.BIN`.
- Requests made outside the fight tick (round flow, menus) are not made: the
  port's round handling is its own.
- The mix level is the driver's output as it is.
