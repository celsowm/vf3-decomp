# Where the moves are

Retail `1ST_READ.BIN` (loaded at 0x8C010000) holds the commands;
`MOTHEAD.BIN` holds the data of each motion.

```
python tools/move_list.py --moves [--fighter Pai] [--per-motion 0] [--raw]
python tools/move_list.py --check
```

The opcode lengths it relies on were measured by running each handler of the
interpreter on random state (`tools/move_opcodes.py`).

## Commands: bytecode scripts in 1ST_READ.BIN

- Interpreter: 0x8C0782E4, opcodes 0x00..0x56 (fetch 0x8C078376, `braf` at
  0x8C078396, table 0x8C0783B0, fail/backtrack 0x8C07A6C4).  A failed
  condition goes back to the last alternative.
- Root script of each fighter: pointer vector at 0x0C0F3A88, indexed by the
  identity byte (actor+97): 0 Akira, 1 Jacky, 2 Sarah, 3 Kage, 4 Lau,
  5 Jeffry, 6 Pai, 7 Wolf, 8 Shun, 9 Dural (inferred), 10 Taka-Arashi,
  11 Aoi, 12 Lion.
- A script asks for a motion (32-bit word: motion id in the low half, a
  request kind above it) and can install follow-up scripts for the next press
  of a string.
- Directions: 0x100 forward, 0x200 back, 0x10 down, 0x20 up.  Buttons: 1 P,
  2 K, 4 G, 8 E.

## Motion data: MOTHEAD.BIN

u32 offset table (entry `motion - 1`).  A record is a 12-byte header and a
list of commands (sizes: table 0x0C10F658; handlers: 0x8C10F3A0).

- 02: three u16, end of startup, end of active, total frames.
- 04 (attack): argument byte 1 = attack class, byte 2 = damage before bonuses.
- 05 (catch): the first u16 looks like the motion the victim is put into
  (9c1 -> 00a, as seen in a capture).

## Checked

- `--check`: 13 fighters, no bad opcode, no overlapping instruction.
- Damage against a recorded fight: 9 hits match (90d, 90e, 9fa, 966, 968,
  969, 676, 679, fe).  1b3 took 30 for a listed 25 and 5ce took 20 for a
  listed 35; neither is explained.
- Known commands come out right: Akira back, forward, forward + P+K (motion
  43, damage 80); Pai P, P, P, back + K (676).

## Not decoded

The conditions shown as `*` (`--raw` prints opcode and operands), the request
kind, the contexts "estado 5-7", throw damage, and move names.

## Port bug still to fix

`bind_recorded_combo` in `src/host/native_port_sdl3.c` binds Pai's 676 to
forward + K; the script says back + K.  Before changing it, confirm which pad
bit the CPU presses there (`retail_cpu.c`: 0x40 forward, 0x80 back), or the
CPU's string may stop working.
