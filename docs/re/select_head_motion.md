# The heads of the selection screen

Recovered from `0x0C0C437C` and what it calls; the readable code is
`src/native/retail/portrait.c`, and `src/host/native_port_select.c` draws it.

- **Place.** `0x0C10FFB0` has a row of 20 bytes for each fighter, and 13 rows
  more for the head on the right: x, y and z before the eye and the turns about
  x, z and y. The head turns about its own z by a push that starts at 0x7000,
  loses 7 in each field and counts in steps of 0x1000, so 6/65536 of a turn at
  first. Pai, Wolf and Sarah also lean by 1/65536 in each field. The right head
  turns the other way.
- **Light.** 45 degrees up, going around by 0x100 in each field from 0x2000 on
  the left and from 0xD000 on the right (`0x0C1101B8`).
- **Face.** Slot 2 and the eyelids 4 to 7 (`0x0C110438`). Between blinks it waits
  a random 32 to 127 fields. Once the fighter is taken a blink ends and the face
  becomes slot 8, except for Kage and Wolf (`0x0C1101EC`).
- **The rest.** Slot 3, or 17 for Aoi, and the strands and accessories of
  `fighter_hair.c`, which has the selection screen's own air.
  `retail_hair_test` compares them with the program, as heads and as fighters.
- The second player's head wears the other costume (`0x0C0C2F3C`).

Not recovered: how long the head takes to appear after the cursor moves. The
game waits for the disc; the port waits 21 fields on entry and 24 after a move.
