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
  5 Jeffry, 6 Pai, 7 Wolf, 8 Shun, 9 Dural (inferred), 10 Lion,
  11 Aoi, 12 Taka-Arashi.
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

- Against a community command list (2027-01-01), twelve fighters without Dural:
  981 of 1,716 entries agree in command, execution and active frames, 145 in
  the command only and 70 in frames and damage only.  Of the 520 that match
  nothing, 447 are rising attacks, whose contexts are not decoded.

## Names

The disc has no move names: text in every file and the 2D sheets that could be
drawn were searched.  The names come from virtuafighter.com:

```
python tools/fetch_move_names.py                    # macOS, through Safari
python tools/move_names_check.py --fighter Akira    # names against the disc
```

The saved lists are local evidence.  The comparison also explained command 24
with operand 08: the entries written with a held down are the ones with that
test, so it reads as "was crouching".

## Following the data

```
python tools/record_field.py --from 0x8c0ad9d8 0x8c0ada66
```

lists the code that uses what the attack command (04) stores in the fighter.
The blocks between 0x8C074800 and 0x8C076400 are the first candidates for the
hit resolution; they have not been read yet.

## Readable C

`src/native/move_script.c` is the interpreter and its wrappers;
`src/native/move_task.c` is 0x8C076BFA: which script runs, the 64-entry input
history, and the walk, crouch or stand asked for when nothing matches.  The
port's fight does not use them yet.

Checked on 2026-12-25 against the translation, which has since been removed
with these tests:

- `vf3movescript`: 400,000 random cases, no difference; 11/11 mutations caught.
- `vf3movetask`: 400,000 random cases, no difference; 29/29 mutations caught.
- `vf3engineai`: RAM equal on every frame of a fight, 7,200 frames with Akira
  and 2,400 with each of the other eleven.

## Not decoded

The conditions shown as `*` (`--raw` prints opcode and operands), the request
kind, the contexts "estado 5-7", throw damage, and move names.

## Pai's 676 in the port

`bind_recorded_combo` in `src/host/native_port_sdl3.c` bound it to forward + K
until 2026-12-25; it is back + K now, as the script says.  The retail capture
agrees: the CPU pressed right + kick while mirrored (facing left).  Headless,
playing Pai: P, P, P, back+K starts 966, 968, 969, 676 on frames 0, 9, 17 and
34, and P, P, P, forward+K does not start 676.

The AI's button tables (0x0C0F829C) hold several P, P, P + kick sequences
(moves 37 forward+K, 38 back+K, 39/40 back+up+K, 41/42 down+K); only move 38
is Pai's 676.  As a Pai CPU against an idle player, over three matches and
part of a fourth, the port drew back+K twice: 676 came out once, and the other
time the third punch had already won the round.  The port has only the 676
string, so after the other sequences nothing follows the third punch.

## Requests the game never grants

Two kinds of request are in the scripts but never start their motion, so the
list leaves them out (`too_early` and `cannot_fail` in `move_list.c`):

- `0FC`, in ten scripts, is asked with instruction `33`, which wants the
  fighter off the ground, for a high jump (codes `1xx`), which is asked while it
  still crouches for the jump. The attack of that command is `144` (`024` for
  Akira), with the same start-up.
- `2E9` of Aoi is the alternative of a way that waits for a frame (`0F`) and then
  requests `A50`. Waiting cannot fail, so the alternative is never taken.
